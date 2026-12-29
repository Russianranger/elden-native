// romfs_facts.h: what the log says about a game's files and about mods laid over them, on a small image made here
#include "../romfs_facts.h"
#include <assert.h>
static char names[4096]; static size_t nn; static img_ent ent[64]; static uint8_t body[64][RF_HEAD]; static int nent = 1; static char said[200][1000]; static int nsaid;
static int add(const char *name, int file, uint64_t size) {
    img_ent *x = &ent[nent]; x->name = (uint32_t)nn; x->nlen = (uint16_t)strlen(name); x->type = (uint8_t)file; x->b = size; memcpy(names + nn, name, x->nlen); nn += x->nlen; return nent++;
}
static int rd(void *ctx, int64_t k, uint8_t *b, size_t n) { (void)ctx; if (ent[k].flags & 4) return -1; memcpy(b, body[k], n); return (int)n; }
static int unz(void *ctx, const uint8_t *in, size_t n, uint8_t *out, size_t m) { (void)ctx; if (n < 4 || memcmp(in, "\x28\xb5\x2f\xfd", 4)) return -1; memset(out, 0, m); memcpy(out, "BND4", 4); memcpy(out + 0x18, "07D7R6", 6); return (int)m; }
static void line(void *ctx, const char *l) { (void)ctx; assert(nsaid < 200); snprintf(said[nsaid++], sizeof said[0], "%s", l); }
static int has(const char *w) { for (int i = 0; i < nsaid; i++) if (strstr(said[i], w)) return 1; printf("missing: %s\n", w); return 0; }
static void dcx(uint8_t *h, const char *how, uint32_t unpacked) {
    memcpy(h, "DCX\0\0\x01\x10\0", 8); memcpy(h + 0x18, "DCS\0", 4); h[0x1c] = (uint8_t)(unpacked >> 24); h[0x1d] = (uint8_t)(unpacked >> 16); h[0x1e] = (uint8_t)(unpacked >> 8); h[0x1f] = (uint8_t)unpacked;
    memcpy(h + 0x24, "DCP\0", 4); memcpy(h + 0x28, how, 4); h[0x30] = 6; memcpy(h + 0x44, "DCA\0\0\0\0\x08", 8); memcpy(h + 0x4c, "\x28\xb5\x2f\xfd", 4);
}
static void noise(uint8_t *h) { uint32_t r = 7; for (int i = 0; i < RF_HEAD; i++) { r ^= r << 13; r ^= r >> 17; r ^= r << 5; h[i] = (uint8_t)(r >> 11); } }
static int64_t find(const romfs_img *m, const char *path) {   // (hle_fs.c's is a binary search; the names here are few)
    int64_t k = 0; char b[300]; snprintf(b, sizeof b, "%s", path);
    for (char *s = NULL, *p = strtok_r(b, "/", &s); p; p = strtok_r(NULL, "/", &s)) {
        int64_t to = -1; if (m->e[k].type) return -1;
        for (uint64_t j = 0; j < m->e[k].b; j++) { const img_ent *x = &m->e[m->e[k].a + j]; if (x->nlen == strlen(p) && !memcmp(m->names + x->name, p, x->nlen)) to = (int64_t)(m->e[k].a + j); }
        if ((k = to) < 0) return -1;
    }
    return k;
}
static void put(const char *root, const char *rel, const uint8_t *b, size_t n) {
    char p[600]; snprintf(p, sizeof p, "%s/%s", root, rel); for (char *c = p + strlen(root) + 1; (c = strchr(c, '/')); c++) { *c = 0; mkdir(p, 0755); *c = '/'; }
    int fd = open(p, O_CREAT | O_WRONLY | O_TRUNC, 0644); assert(fd >= 0 && write(fd, b, n) == (ssize_t)n); close(fd);
}
int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    int chr = add("chr", 0, 0), msg = add("msg", 0, 0), reg = add("regulation.bin", 1, 2 << 20), ver = add("version", 1, 5); ent[0].a = 1; ent[0].b = 4;
    int c1 = add("c0000.anibnd.dcx", 1, 5000), c2 = add("c0000.chrbnd.dcx", 1, 9000), c3 = add("c1000.chrbnd.dcx", 1, 9000); ent[chr].a = (uint64_t)c1; ent[chr].b = 3;
    int en = add("engus", 0, 0), fr = add("frafr", 0, 0); ent[msg].a = (uint64_t)en; ent[msg].b = 2;
    int i1 = add("item.msgbnd.dcx", 1, 300000), i2 = add("menu.msgbnd.dcx", 1, 200000); ent[en].a = (uint64_t)i1; ent[en].b = 2;
    int f1 = add("item.msgbnd.dcx", 1, 310000); ent[fr].a = (uint64_t)f1; ent[fr].b = 1;
    noise(body[reg]); memcpy(body[ver], "1.0.1", 5); dcx(body[c1], "KRAK", 70000); dcx(body[c2], "KRAK", 80000); dcx(body[i1], "ZSTD", 1 << 20); dcx(body[i2], "ZSTD", 1 << 20); ent[c3].flags = 4;
    romfs_img m = {.fd = -1, .n = (uint64_t)nent, .e = ent, .names = names}; rf_io io = {rd, unz, line, NULL};
    rf_tree(&m, &io);
    if (getenv("V")) for (int i = 0; i < nsaid; i++) puts(said[i]);
    assert(has("13 entries, 2 folders and 2 files at the top") && has("/regulation.bin: 2.0 MiB, no known header, bytes as even as encrypted ones (starts ") && has("a multiple of 16 long)") && has("/version: 5 bytes, no known header (starts 31 2e 30"));
    assert(has("chr/: 3 files, 13.7 KiB: .chrbnd.dcx 2, .anibnd.dcx 1") && has("chr/: c0000.anibnd.dcx, c0000.chrbnd.dcx, c1000.chrbnd.dcx") && has("chr/c0000.chrbnd.dcx: 8.8 KiB, DCX KRAK level 6, 78.1 KiB unpacked"));
    assert(has("msg/: 3 files") && has("folders engus, frafr") && has("msg/engus/: item.msgbnd.dcx, menu.msgbnd.dcx") && has("msg/engus/item.msgbnd.dcx: 293.0 KiB, DCX ZSTD level 6 of BND4 07D7R6, 1.0 MiB unpacked"));

    char root[] = "/tmp/facts-XXXXXX", a[300], b[300]; assert(mkdtemp(root)); snprintf(a, sizeof a, "%s/One mod", root); snprintf(b, sizeof b, "%s/Two", root); mkdir(a, 0755); mkdir(b, 0755);
    static uint8_t h[RF_HEAD]; dcx(h, "KRAK", 1 << 20); put(a, "msg/engus/item.msgbnd.dcx", h, 2000); put(a, "chr/c0000.chrbnd.dcx", h, 2000); put(a, "chr/c9999.chrbnd.dcx", h, 2000); put(a, ".hidden", h, 10);
    noise(h); put(b, "regulation.bin", h, RF_HEAD);
    char roots[700]; snprintf(roots, sizeof roots, "%s:%s", a, b); nsaid = 0; rf_mods(&m, find, roots, &io);
    if (getenv("V")) for (int i = 0; i < nsaid; i++) puts(said[i]);
    assert(has("mod msg/engus/item.msgbnd.dcx: 2.0 KiB, DCX KRAK level 6, 1.0 MiB unpacked; the game's: 293.0 KiB, DCX ZSTD level 6 of BND4 07D7R6, 1.0 MiB unpacked: another form"));
    assert(has("mod folder One mod: 3 files, 2 in place of a file of the game (1 of another form), 1 the game has no file for: chr/c9999.chrbnd.dcx") && has("mod folder Two: 1 files, 1 in place of a file of the game (0 of another form), 0 the game has no file for"));
    char out[200], kind[80]; uint8_t t[32] = "TPF"; t[0xc] = 4; rf_form(&io, t, sizeof t, 32, out, sizeof out, kind, sizeof kind); assert(!strcmp(out, "TPF, platform 4") && !strcmp(kind, out));
    rf_form(&io, t, 0, 0, out, sizeof out, kind, sizeof kind); assert(strstr(out, "empty")); rf_form(&io, (const uint8_t *)"DCX", 3, 3, out, sizeof out, kind, sizeof kind); assert(*out);
    char e[32]; rf_ext("a.b.c.dcx", 9, e, sizeof e); assert(!strcmp(e, ".c.dcx")); rf_ext("noext", 5, e, sizeof e); assert(!strcmp(e, "(none)")); rf_ext("x.dcx", 5, e, sizeof e); assert(!strcmp(e, ".dcx"));
    puts("romfs_facts: passed"); char cmd[400]; snprintf(cmd, sizeof cmd, "rm -rf '%s'", root); return system(cmd) != 0;
}
