#ifndef VKA_TESS_H
#define VKA_TESS_H
#include <stdint.h>
#include <string.h>

// The value zero preserves NVN1's execution modes from the shader library.
enum { VKA_TESS_NV2 = 0x40, VKA_TESS_POINT = 0x20, VKA_TESS_CW = 0x08 };
enum { VKA_TESS_PRIMITIVE = 0x03, VKA_TESS_SPACING = 0x14 };
enum { VKA_TESS_QUADS = 1 };

// Elden Ring 1.0.1: the soft particle hulls write four outer and two inner
// levels. The cached evaluation modules declare triangles, cutting off the
// other half of the sprite as it rotates. Match both stages of each pair.
static inline int vka_er_soft_quad(uint64_t hull, uint64_t domain) {
    switch (domain) {
    case UINT64_C(0x477f1f80d4fe1459): return hull == UINT64_C(0xacae3f667193f6d1); // SoftMultiTexture_quad
    case UINT64_C(0xd82a5fa29c084adf): return hull == UINT64_C(0x6f3aed12098ea642); // SoftMultiTexture_octed
    case UINT64_C(0x56e1e96dc0258dcc): return hull == UINT64_C(0x1f0c4102bf1a10d7); // SoftBumpTexture_octed
    case UINT64_C(0x2a7143cff2fea0f9): return hull == UINT64_C(0xe134e935876e0171); // SoftTexture_quincunx
    default: return 0;
    }
}

// The other sprite and trail hulls of gxffxshader (one and two control points), by name of the same kind as the pairs above: quads, for a pair whose own declaration is
// not there. Drawn as the cached modules' triangles, half of every sprite is missing along its diagonal
static inline int vka_er_quad_hull(uint64_t hull, unsigned patch) {
    switch (hull) {
    case UINT64_C(0xacae3f667193f6d1): // BumpMultiTexture_quad
    case UINT64_C(0x6f3aed12098ea642): // BumpMultiTexture_octed
    case UINT64_C(0x1f0c4102bf1a10d7): // BumpTexture_octed
    case UINT64_C(0x01ae66614dc3fe07): // BumpTexture_quad
    case UINT64_C(0xe134e935876e0171): // SoftTexture_quincunx
    case UINT64_C(0x3db3e3e984495d3e): // PointSprite
        return patch == 1;
    case UINT64_C(0x27118db06d5185c0): // SoftTracerTexture
    case UINT64_C(0x7ff8277720ae5314): // TracerBumpTexture
        return patch == 2;
    default: return 0;
    }
}

// The low byte has the stage's values; the high byte marks the fields it declares. The values are OpenGL's enumerants: a section whose marked fields hold anything else is
// not laid out as this reads it, and declares nothing.
static inline uint16_t vka_tess_decl(const uint8_t *ctl) {
    if (!ctl) return 0;
    uint32_t record[8];
    memcpy(record, ctl + 0x58, sizeof record);
    if ((record[4] && record[0] != 0x0004 && record[0] != 0x0007 && record[0] != 0x8e7a) ||   // triangles, quads, isolines
        (record[5] && record[1] != 0x0202 && record[1] != 0x8e7b && record[1] != 0x8e7c) ||   // equal, fractional odd, fractional even
        (record[7] && record[3] != 0x0900 && record[3] != 0x0901)) return VKA_TESS_NV2;       // clockwise, counter-clockwise
    unsigned mask = (record[4] ? VKA_TESS_PRIMITIVE : 0) | (record[5] ? VKA_TESS_SPACING : 0) |
                    (record[6] ? VKA_TESS_POINT : 0) | (record[7] ? VKA_TESS_CW : 0);
    unsigned primitive = record[0] == 0x0007 ? 1 : record[0] == 0x8e7a ? 2 : 0;
    unsigned spacing = record[1] == 0x8e7c ? 4 : record[1] == 0x8e7b ? 16 : 0;
    unsigned mode = primitive | spacing | (record[2] ? VKA_TESS_POINT : 0) | (record[3] == 0x0900 ? VKA_TESS_CW : 0);
    return (uint16_t)((mask << 8) | VKA_TESS_NV2 | (mode & mask));
}

static inline unsigned vka_tess_mode(uint16_t domain, uint16_t hull) {
    if (!(domain & VKA_TESS_NV2)) return 0;
    const unsigned fields = VKA_TESS_PRIMITIVE | VKA_TESS_SPACING | VKA_TESS_POINT | VKA_TESS_CW;
    unsigned dm = (domain >> 8) & fields, hm = (hull >> 8) & fields;
    return VKA_TESS_NV2 | (domain & dm) | (hull & hm & ~dm);
}

// The mode a tessellated draw takes from the two declarations (domain, hull): quads and isolines as declared. 0 (the cached module's own modes, triangles) for a pair that
// declares triangles or says nothing about its primitive. *declared: the primitive is declared
static inline unsigned vka_tess_pick(uint16_t domain, uint16_t hull, int *declared) {
    const unsigned mode = vka_tess_mode(domain, hull);
    *declared = mode && ((domain | hull) >> 8 & VKA_TESS_PRIMITIVE) != 0;
    return *declared && (mode & VKA_TESS_PRIMITIVE) ? mode : 0;
}

static inline int vka_tess_mode_valid(unsigned mode) {
    return !mode || (mode >= VKA_TESS_NV2 && mode < 0x80 &&
        (mode & VKA_TESS_PRIMITIVE) <= 2 && (mode & VKA_TESS_SPACING) != VKA_TESS_SPACING);
}
#endif
