// vka_tess.h: the execution modes of Elden Ring's tessellated draws, from what the game's own shaders declare and from the pairs and hulls known by their keys
#include "../../gfx/vk_android/vka_tess.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

// An NVN2 control section with the tessellation record at +0x58: four values, then which of them the stage declares
static const uint8_t *ctl(uint32_t primitive, uint32_t spacing, uint32_t point, uint32_t order, int p, int s, int pt, int o) {
    static uint8_t c[8][0xd8]; static int n; uint8_t *b = c[n++ & 7]; memset(b, 0, 0xd8);
    const uint32_t r[8] = {primitive, spacing, point, order, (uint32_t)p, (uint32_t)s, (uint32_t)pt, (uint32_t)o}; memcpy(b + 0x58, r, sizeof r); return b;
}
enum { TRI = 0x0004, QUADS = 0x0007, LINES = 0x8e7a, EQUAL = 0x0202, ODD = 0x8e7b, EVEN = 0x8e7c, CW = 0x0900, CCW = 0x0901 };

int main(void) {
    int d;
    // HLSL's way: the hull declares everything, the domain its primitive
    uint16_t dom = vka_tess_decl(ctl(QUADS, 0, 0, 0, 1, 0, 0, 0)), hull = vka_tess_decl(ctl(QUADS, EQUAL, 0, CW, 1, 1, 0, 1));
    assert(vka_tess_pick(dom, hull, &d) == (VKA_TESS_NV2 | VKA_TESS_QUADS | VKA_TESS_CW) && d);
    assert(vka_tess_pick(vka_tess_decl(ctl(QUADS, EVEN, 0, CCW, 1, 1, 0, 1)), 0, &d) == (VKA_TESS_NV2 | VKA_TESS_QUADS | 4) && d);
    assert(vka_tess_pick(vka_tess_decl(ctl(LINES, ODD, 0, 0, 1, 1, 0, 0)), hull, &d) == (VKA_TESS_NV2 | 2 | 16 | VKA_TESS_CW) && d);   // the domain's word first
    // Only the hull names the primitive
    assert(vka_tess_pick(vka_tess_decl(ctl(0, 0, 0, 0, 0, 0, 0, 0)), hull, &d) == (VKA_TESS_NV2 | VKA_TESS_QUADS | VKA_TESS_CW) && d);
    // Triangles: the cached module's own modes, as before, but known to be declared
    assert(vka_tess_pick(vka_tess_decl(ctl(TRI, ODD, 0, CW, 1, 1, 0, 1)), 0, &d) == 0 && d);
    // Nothing said, or no section kept (the draw path asked by the stage's number in place of the program's slot and always got this)
    assert(vka_tess_pick(vka_tess_decl(ctl(0, 0, 0, 0, 0, 0, 0, 0)), VKA_TESS_NV2, &d) == 0 && !d);
    assert(vka_tess_pick(vka_tess_decl(NULL), vka_tess_decl(NULL), &d) == 0 && !d);
    // Marked fields that hold no such enumerant: another layout, nothing taken from it
    assert(vka_tess_decl(ctl(0x1234, EQUAL, 0, CW, 1, 1, 0, 1)) == VKA_TESS_NV2 && vka_tess_decl(ctl(QUADS, 7, 0, CW, 1, 1, 0, 1)) == VKA_TESS_NV2 && vka_tess_decl(ctl(QUADS, EQUAL, 0, 3, 1, 1, 0, 1)) == VKA_TESS_NV2);
    assert(vka_tess_decl(ctl(0x1234, 9, 0, 9, 0, 0, 0, 0)) == VKA_TESS_NV2);   // unmarked fields may hold anything
    // Every mode this gives is one the module rewrite and the prewarm list take
    for (int p = 0; p < 3; p++) for (int s = 0; s < 3; s++) for (int o = 0; o < 2; o++) for (int pt = 0; pt < 2; pt++) {
        const uint16_t a = vka_tess_decl(ctl((const uint32_t[]){TRI, QUADS, LINES}[p], (const uint32_t[]){EQUAL, ODD, EVEN}[s], (uint32_t)pt, o ? CW : CCW, 1, 1, 1, 1));
        const unsigned m = vka_tess_pick(a, a, &d); assert(d && vka_tess_mode_valid(m) && (p ? (m & VKA_TESS_PRIMITIVE) == (unsigned)p : !m)); }

    // The sprites of a Thor's log: BumpTexture_quad and PointSprite, drawn as triangles in 0.30.1, one control point each; a trail has two. The soft pairs stay
    assert(!vka_er_soft_quad(UINT64_C(0x01ae66614dc3fe07), UINT64_C(0x3b574c887c1d1339)) && vka_er_quad_hull(UINT64_C(0x01ae66614dc3fe07), 1) && !vka_er_quad_hull(UINT64_C(0x01ae66614dc3fe07), 3));
    assert(!vka_er_soft_quad(UINT64_C(0x3db3e3e984495d3e), UINT64_C(0x8f2b689d218ddd75)) && vka_er_quad_hull(UINT64_C(0x3db3e3e984495d3e), 1));
    assert(vka_er_quad_hull(UINT64_C(0x7ff8277720ae5314), 2) && !vka_er_quad_hull(UINT64_C(0x7ff8277720ae5314), 1) && vka_er_soft_quad(UINT64_C(0xacae3f667193f6d1), UINT64_C(0x477f1f80d4fe1459)));
    assert(!vka_er_quad_hull(UINT64_C(0xc1fec39d8ea72dee), 3) && !vka_er_quad_hull(UINT64_C(0x81eeb9cf20ad0c7b), 3) && !vka_er_quad_hull(UINT64_C(0xfa57785638ff31c7), 1));   // the sea, the fog volume, the lines: not by name
    puts("t_android_er_tess: ok");
    return 0;
}
