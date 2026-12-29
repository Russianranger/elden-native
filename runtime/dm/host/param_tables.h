// The game's rule tables ("params": spells, effects, spirits, shops, characters) where they lie in its memory after it has unpacked them itself: found by their own header, read and
// changed by row and field, made longer by copies of rows that are there. No file of the game is opened and none of its data is kept: what a rule changes is named by table, row and field.
// A table is one block: a header of 0x40 bytes, an entry of 0x18 bytes for each row (its ID, where its data starts), the rows' data back to back, then the table's type name. The game keeps
// a note of 16 bytes before it (the block's length, the number of rows) and a list behind it (pairs of a row's ID and its place, sorted by ID) that its own look-ups search. The layout is
// the one the modding community documents for the PC version; every part of it is checked before anything is written. Pure logic, no system calls: tests/t_param_tables.c
#pragma once
#include <stdint.h>
#include <string.h>

enum { PT_HEAD = 0x40, PT_ENTRY = 0x18, PT_NOTE = 0x10, PT_TYPE = 48, PT_MAX = 64 << 20, PT_ROW_MAX = 0x2000 };
typedef struct { int (*read)(void *ctx, uint64_t addr, void *out, size_t n); void *ctx; } pt_mem;   // 0: every byte was read
typedef struct {
    uint64_t at;               // address of the table's first byte
    uint64_t data, name;       // offsets of the first row's data and of the type name
    uint32_t rows, row_size;   // bytes from one row's data to the next; the space up to the name when there is one row only
    uint32_t bytes;            // the block's length by the game's note, 0: no note that fits this table
    uint64_t list;             // address of the game's sorted list, 0: there is none
    int32_t first, last;       // the IDs of the first and the last row
    uint8_t form[4];           // the header's byte order (0 little-endian), two format bytes and the definition's version
    char type[PT_TYPE];
} pt_table;

static inline uint16_t pt_u16(const uint8_t *p) { uint16_t v; memcpy(&v, p, 2); return v; }
static inline uint32_t pt_u32(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }
static inline uint64_t pt_u64(const uint8_t *p) { uint64_t v; memcpy(&v, p, 8); return v; }
static inline void pt_w16(uint8_t *p, uint16_t v) { memcpy(p, &v, 2); }
static inline void pt_w32(uint8_t *p, uint32_t v) { memcpy(p, &v, 4); }
static inline void pt_w64(uint8_t *p, uint64_t v) { memcpy(p, &v, 8); }

// Could a table start here? The first test (the name lies inside the block) already fails for nearly all memory, so a gigabyte takes a fraction of a second
static inline int pt_maybe(const uint8_t *h) {
    uint64_t name = pt_u64(h + 0x10); if (name - (PT_HEAD + PT_ENTRY) >= PT_MAX) return 0;
    uint64_t data = pt_u64(h + 0x30); uint32_t rows = pt_u16(h + 0xa);
    return rows && data >= PT_HEAD + (uint64_t)rows * PT_ENTRY && data < name && !pt_u16(h + 4) && !pt_u32(h + 0xc) && !pt_u64(h + 0x18) && !pt_u64(h + 0x20) && !pt_u32(h + 0x28) && !h[0x2c] && !pt_u64(h + 0x38);
}
static int pt_rd(const pt_mem *m, uint64_t a, void *out, size_t n) { return m->read(m->ctx, a, out, n); }

// The table at an address: 1 with everything about it, 0 when there is none
static int pt_look(const pt_mem *m, uint64_t at, pt_table *t) {
    uint8_t h[PT_HEAD + 2 * PT_ENTRY] = {0}, e[PT_ENTRY], b[PT_NOTE];
    if (pt_rd(m, at, h, PT_HEAD + PT_ENTRY) || !pt_maybe(h)) return 0;
    memset(t, 0, sizeof *t);
    t->at = at; t->rows = pt_u16(h + 0xa); t->name = pt_u64(h + 0x10); t->data = pt_u64(h + 0x30); memcpy(t->form, h + 0x2c, 4);
    if (t->rows > 1 && pt_rd(m, at + PT_HEAD + PT_ENTRY, h + PT_HEAD + PT_ENTRY, PT_ENTRY)) return 0;
    uint64_t end = at + PT_HEAD + (uint64_t)(t->rows - 1) * PT_ENTRY, step = t->rows > 1 ? pt_u64(h + PT_HEAD + PT_ENTRY + 8) - t->data : t->name - t->data;
    if (pt_u64(h + PT_HEAD + 8) != t->data || !step || step > PT_ROW_MAX || pt_rd(m, end, e, PT_ENTRY) || pt_u64(e + 8) != t->data + (t->rows - 1) * step || pt_u64(e + 8) + step > t->name) return 0;
    t->row_size = (uint32_t)step; t->first = (int32_t)pt_u32(h + PT_HEAD); t->last = (int32_t)pt_u32(e);
    if (t->last < t->first || pt_rd(m, at + t->name, t->type, 4)) return 0;
    for (int i = 0; i < PT_TYPE; i++) {   // capitals, digits and underscores up to a zero byte
        if (i >= 4 && pt_rd(m, at + t->name + (uint64_t)i, t->type + i, 1)) return 0;
        char c = t->type[i];
        if (!c && i >= 4) break;
        if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_') || i == PT_TYPE - 1) return 0;
    }
    if (at >= PT_NOTE && !pt_rd(m, at - PT_NOTE, b, PT_NOTE)) {
        uint32_t bytes = pt_u32(b), rows = pt_u32(b + 4); uint64_t list = (at + bytes + 15) & ~15ull; uint8_t one[8], two[8];
        if (rows == t->rows && bytes > t->name && bytes < PT_MAX) {
            t->bytes = bytes;
            if (!pt_rd(m, list, one, 8) && !pt_rd(m, list + (uint64_t)(rows - 1) * 8, two, 8) && (int32_t)pt_u32(one) == t->first && (int32_t)pt_u32(two) == t->last && pt_u32(one + 4) < rows && pt_u32(two + 4) < rows) t->list = list;
        }
    }
    return 1;
}
// Every table that starts in [lo, hi) (lo a multiple of 16), read piece by piece into buf: n bytes, a multiple of 16 and more than a header. Returns the pieces that could not be read
static int pt_scan(const pt_mem *m, uint64_t lo, uint64_t hi, uint8_t *buf, size_t n, void (*found)(void *ctx, const pt_table *t), void *ctx) {
    int bad = 0; pt_table t;
    for (uint64_t a = lo; a + PT_HEAD <= hi; a += n - (PT_HEAD - 16)) {
        size_t k = hi - a < n ? (size_t)(hi - a) : n;
        if (pt_rd(m, a, buf, k)) { bad++; continue; }
        for (size_t i = 0; i + PT_HEAD <= k; i += 16) if (pt_maybe(buf + i) && pt_look(m, a + i, &t)) found(ctx, &t);
    }
    return bad;
}
// Where a row's place in the table is, by the game's own list (the way its look-ups go) or without one by the entries. -1: no such row
static int64_t pt_place(const pt_mem *m, const pt_table *t, int32_t id) {
    uint32_t lo = 0, hi = t->rows; uint8_t b[8]; uint64_t base = t->list ? t->list : t->at + PT_HEAD, step = t->list ? 8 : PT_ENTRY;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2; if (pt_rd(m, base + mid * step, b, 8)) return -1;
        int32_t v = (int32_t)pt_u32(b); if (v == id) { uint32_t k = t->list ? pt_u32(b + 4) : mid; return k < t->rows ? (int64_t)k : -1; }
        if (v < id) lo = mid + 1; else hi = mid;
    }
    return -1;
}
static uint64_t pt_row(const pt_mem *m, const pt_table *t, int32_t id) { int64_t k = pt_place(m, t, id); return k < 0 ? 0 : t->at + t->data + (uint64_t)k * t->row_size; }   // address of a row's data, 0: no such row
static int32_t pt_id(const pt_mem *m, const pt_table *t, uint32_t place) { uint8_t b[4] = {0}; (void)pt_rd(m, t->at + PT_HEAD + (uint64_t)place * PT_ENTRY, b, 4); return (int32_t)pt_u32(b); }
// The whole of a table agrees with itself: IDs rising, data back to back, and its list, where it has one, names rows that are there. Asked before the first change. b: 24 KiB of room
static int pt_sound(const pt_mem *m, const pt_table *t, uint8_t *b) {
    enum { AT_ONCE = 1024 };
    for (uint32_t i = 0; i < t->rows; i += AT_ONCE) {
        uint32_t k = t->rows - i < AT_ONCE ? t->rows - i : AT_ONCE; if (pt_rd(m, t->at + PT_HEAD + (uint64_t)i * PT_ENTRY, b, k * PT_ENTRY)) return 0;
        for (uint32_t j = 0; j < k; j++) {
            if (pt_u64(b + j * PT_ENTRY + 8) != t->data + (uint64_t)(i + j) * t->row_size) return 0;
            if (j && (int32_t)pt_u32(b + j * PT_ENTRY) < (int32_t)pt_u32(b + (j - 1) * PT_ENTRY)) return 0;
        }
        if (!t->list) continue;
        if (pt_rd(m, t->list + (uint64_t)i * 8, b, k * 8)) return 0;
        for (uint32_t j = 0; j < k; j++) if (pt_u32(b + j * 8 + 4) >= t->rows || (j && (int32_t)pt_u32(b + j * 8) < (int32_t)pt_u32(b + (j - 1) * 8))) return 0;
    }
    return 1;
}

// ---------- Values ----------
enum { PT_S8, PT_U8, PT_S16, PT_U16, PT_S32, PT_U32, PT_F32, PT_BIT };   // PT_BIT: one bit of a byte
typedef struct { const char *table, *name; uint16_t at; uint8_t kind, bit; uint16_t row_size; } pt_field;   // row_size: what a row of this table must measure for the place to be right
static inline int pt_width(int kind) { return kind == PT_S16 || kind == PT_U16 ? 2 : kind == PT_S32 || kind == PT_U32 || kind == PT_F32 ? 4 : 1; }
static double pt_get(const pt_field *f, const uint8_t *b) {
    float x; switch (f->kind) {
    case PT_S8: return (int8_t)b[0]; case PT_U8: return b[0]; case PT_S16: return (int16_t)pt_u16(b); case PT_U16: return pt_u16(b);
    case PT_S32: return (int32_t)pt_u32(b); case PT_U32: return pt_u32(b); case PT_F32: memcpy(&x, b, 4); return x; default: return b[0] >> f->bit & 1;
    }
}
static int pt_put(const pt_field *f, uint8_t *b, double v) {   // over the bytes that are there; 0: the value does not fit the field and nothing changes
    static const double lo[] = {-128, 0, -32768, 0, -2147483648.0, 0, 0, 0}, hi[] = {127, 255, 32767, 65535, 2147483647.0, 4294967295.0, 0, 1}; float x = (float)v;
    if (f->kind == PT_F32) { if (!(v > -3e38 && v < 3e38)) return 0; memcpy(b, &x, 4); return 1; }
    if (!(v >= lo[f->kind] && v <= hi[f->kind]) || v != (double)(int64_t)v) return 0;
    int64_t k = (int64_t)v;
    if (f->kind == PT_BIT) b[0] = (uint8_t)((b[0] & ~(1u << f->bit)) | (uint32_t)k << f->bit); else if (pt_width(f->kind) == 1) b[0] = (uint8_t)k; else if (pt_width(f->kind) == 2) pt_w16(b, (uint16_t)k); else pt_w32(b, (uint32_t)k);
    return 1;
}

// ---------- More rows ----------
// A longer copy of a table with new rows, each a copy of one that is there, everything in the order of the IDs, the note before it and the list behind it made for it. old: the table's bytes
// (t->bytes of them); add: {new ID, the ID it copies}, rising by new ID. Returns the bytes used of out, where the note is first and the table PT_NOTE bytes in; 0: an ID that is taken or
// not there, the numbers out of order, or no room. The game reads the copy once the pointer it keeps to the table names it
static size_t pt_grow(const pt_table *t, const uint8_t *old, const int32_t (*add)[2], uint32_t n, uint8_t *out, size_t cap) {
    uint32_t rows = t->rows + n; uint64_t data = (PT_HEAD + (uint64_t)rows * PT_ENTRY + 15) & ~15ull, tail = t->bytes - t->name, name = data + (uint64_t)rows * t->row_size + (t->name - t->data - (uint64_t)t->rows * t->row_size);
    uint64_t bytes = name + tail, list = (bytes + 15) & ~15ull; if (!t->bytes || rows > 65535 || bytes >= PT_MAX || PT_NOTE + list + (uint64_t)rows * 8 > cap) return 0;
    uint8_t *f = out + PT_NOTE; memset(out, 0, PT_NOTE + list); pt_w32(out, (uint32_t)bytes); pt_w32(out + 4, rows);
    memcpy(f, old, PT_HEAD); pt_w16(f + 0xa, (uint16_t)rows); pt_w64(f + 0x10, name); pt_w64(f + 0x30, data); pt_w32(f, (uint32_t)(pt_u32(old) + name - t->name));
    memcpy(f + name, old + t->name, tail);
    for (uint32_t i = 0, a = 0, k = 0; k < rows; k++) {   // merges the two; a tie is an ID that is taken
        int32_t have = i < t->rows ? (int32_t)pt_u32(old + PT_HEAD + i * PT_ENTRY) : 0; int fresh = a < n && (i == t->rows || add[a][0] < have); uint32_t from = i;
        if (a && a < n && add[a][0] <= add[a - 1][0]) return 0;
        if (a < n && i < t->rows && add[a][0] == have) return 0;
        if (fresh) { for (from = 0; from < t->rows && (int32_t)pt_u32(old + PT_HEAD + from * PT_ENTRY) != add[a][1]; ) from++; if (from == t->rows) return 0; }
        const uint8_t *e = old + PT_HEAD + (uint64_t)from * PT_ENTRY; uint8_t *w = f + PT_HEAD + (uint64_t)k * PT_ENTRY; uint64_t label = pt_u64(e + 16);
        memcpy(w, e, PT_ENTRY); pt_w64(w + 8, data + (uint64_t)k * t->row_size); if (label >= t->name) pt_w64(w + 16, label + name - t->name);
        memcpy(f + data + (uint64_t)k * t->row_size, old + pt_u64(e + 8), t->row_size);
        if (fresh) pt_w32(w, (uint32_t)add[a++][0]); else i++;
        pt_w32(f + list + (uint64_t)k * 8, pt_u32(w)); pt_w32(f + list + (uint64_t)k * 8 + 4, k);
    }
    return PT_NOTE + (size_t)list + (size_t)rows * 8;
}
