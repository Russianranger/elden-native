// What a game's files are, for the log (DM_ROMFS_FACTS, hle_fs.c rom_facts): the folders at the top of its RomFS with their size and kinds of file, and the form of one file of each kind: a
// compressed container and its method, a known header, or bytes that look encrypted. With mods on, each of their files against the game's own one. A mod made for another console
// or the PC can only work where the forms agree, and nothing else shows that they do not. Names, sizes and the first bytes of a header, never a file's content. Pure logic: tests/t_romfs_facts.c
#pragma once
#include "romfs_image.h"
#include <dirent.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

enum { RF_KINDS = 6, RF_FOLDERS = 48, RF_HEAD = 4096, RF_MOD_LINES = 40, RF_MOD_FILES = 20000 };
typedef struct {
    int (*read)(void *ctx, int64_t entry, uint8_t *buf, size_t n);   // the start of a file of the image: bytes read, below 0 when it cannot be read as it is
    int (*unpack)(void *ctx, const uint8_t *in, size_t n, uint8_t *out, size_t m);   // the start of a zstd frame: bytes written, below 0 for none. May be NULL
    void (*line)(void *ctx, const char *text);
    void *ctx;
} rf_io;

static uint32_t rf_be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static const char *rf_size(uint64_t b, char *s, size_t n) {
    if (b >= 1ull << 30) snprintf(s, n, "%.1f GiB", b / 1073741824.0); else if (b >= 1ull << 20) snprintf(s, n, "%.1f MiB", b / 1048576.0); else if (b >= 1024) snprintf(s, n, "%.1f KiB", b / 1024.0);
    else snprintf(s, n, "%llu bytes", (unsigned long long)b);
    return s;
}
// A header's name: its first four bytes when they are letters or digits (a NUL or a space may end them), else its first eight in hex
static void rf_magic(const uint8_t *h, size_t n, char *out, size_t len) {
    int k = 0; while (k < 4 && (size_t)k < n && ((h[k] >= '0' && h[k] <= '9') || (h[k] >= 'A' && h[k] <= 'Z') || (h[k] >= 'a' && h[k] <= 'z') || (k && h[k] == '_'))) k++;
    if (k == 4 || (k >= 3 && n >= 4 && (h[3] == 0 || h[3] == ' '))) {
        int m = snprintf(out, len, "%.*s", k, (const char *)h);
        if (!memcmp(h, "BND4", 4) && n >= 0x20) snprintf(out + m, len - (size_t)m, " %.8s%s", h[0x18] >= ' ' && h[0x18] < 127 ? (const char *)h + 0x18 : "", h[9] ? ", big-endian" : "");
        else if (k == 3 && !memcmp(h, "TPF", 3) && n >= 0x10) snprintf(out + m, len - (size_t)m, ", platform %u", h[0xc]);   // textures: 0 is the PC
        return;
    }
    int m = 0; for (size_t i = 0; i < 8 && i < n; i++) m += snprintf(out + m, m < (int)len ? len - (size_t)m : 0, "%s%02x", i ? " " : "starts ", h[i]);
    if (!n) snprintf(out, len, "empty");
}
static double rf_entropy(const uint8_t *h, size_t n) {   // bits a byte
    unsigned c[256] = {0}; double e = 0; for (size_t i = 0; i < n; i++) c[h[i]]++;
    for (int i = 0; i < 256; i++) if (c[i]) { double p = (double)c[i] / (double)n; e -= p * log2(p); }
    return e;
}
// The form of a file from its first bytes. kind: the part two files must share to be of the same form (no sizes)
static void rf_form(const rf_io *io, const uint8_t *h, size_t n, uint64_t size, char *out, size_t len, char *kind, size_t klen) {
    char a[64], z[32], in[64] = "";
    if (n >= 0x34 && !memcmp(h, "DCX", 4) && !memcmp(h + 0x18, "DCS", 4) && !memcmp(h + 0x24, "DCP", 4)) {   // FROM SOFTWARE's compressed container; numbers are big-endian
        size_t d = 0x34; while (d + 8 <= n && d < 0x80 && memcmp(h + d, "DCA", 4)) d++;
        if (io->unpack && !memcmp(h + 0x28, "ZSTD", 4) && d + 8 <= n && d < 0x80) {
            uint8_t o[64]; size_t at = d + rf_be32(h + d + 4); int got = at < n ? io->unpack(io->ctx, h + at, n - at, o, sizeof o) : -1;
            if (got >= 16) { rf_magic(o, (size_t)got, a, sizeof a); snprintf(in, sizeof in, " of %s", a); }
        }
        snprintf(kind, klen, "DCX %.4s%s", (const char *)h + 0x28, in);
        snprintf(out, len, "DCX %.4s level %u%s, %s unpacked", (const char *)h + 0x28, h[0x30], in, rf_size(rf_be32(h + 0x1c), z, sizeof z));
        return;
    }
    rf_magic(h, n, a, sizeof a);
    if (strncmp(a, "starts ", 7)) { snprintf(kind, klen, "%s", a); snprintf(out, len, "%s", a); return; }
    if (n >= 1024 && rf_entropy(h, n) > (n >= 4096 ? 7.9 : 7.7)) { snprintf(kind, klen, "no header, even bytes"); snprintf(out, len, "no known header, bytes as even as encrypted ones (%s%s)", a, size % 16 ? "" : "; a multiple of 16 long"); return; }
    snprintf(kind, klen, "no known header"); snprintf(out, len, "no known header (%s)", a);
}
static void rf_form_of(const rf_io *io, int64_t k, uint64_t size, char *out, size_t len, char *kind, size_t klen) {
    uint8_t *h = malloc(RF_HEAD); int n = h ? io->read(io->ctx, k, h, size < RF_HEAD ? (size_t)size : RF_HEAD) : -1;
    if (n < 0) { snprintf(out, len, "not read"); snprintf(kind, klen, "?"); } else rf_form(io, h, (size_t)n, size, out, len, kind, klen);
    free(h);
}
// A file's kind by its name: what follows its last dot, with the part before it for a compressed one (.msgbnd.dcx)
static void rf_ext(const char *name, size_t n, char *out, size_t len) {
    size_t d = n; while (d && name[d - 1] != '.') d--;
    if (!d || n - d > 12) { snprintf(out, len, "(none)"); return; }
    size_t e = d - 1;
    if (n - d == 3 && !memcmp(name + d, "dcx", 3)) { size_t f = e; while (f && name[f - 1] != '.') f--; if (f && e - f <= 16) e = f - 1; }
    snprintf(out, len, "%.*s", (int)(n - e), name + e);
}
typedef struct { char ext[32]; unsigned files; int64_t first; char path[300]; } rf_kind;
typedef struct { uint64_t files, bytes; rf_kind k[RF_KINDS * 4]; unsigned nk, other; } rf_sum;
static void rf_walk(const romfs_img *m, int64_t dir, const char *path, rf_sum *s, int depth) {
    const img_ent *d = &m->e[dir];
    for (uint64_t j = 0; j < d->b; j++) {
        int64_t c = (int64_t)(d->a + j); const img_ent *x = &m->e[c]; char p[300]; snprintf(p, sizeof p, "%s%s%.*s", path, *path ? "/" : "", x->nlen, m->names + x->name);
        if (!x->type) { if (depth < 24) rf_walk(m, c, p, s, depth + 1); continue; }
        char ext[32]; rf_ext(m->names + x->name, x->nlen, ext, sizeof ext); s->files++; s->bytes += x->flags & 4 ? 0 : x->b;   // (4: packed in a .nup, whose size the open answers)
        unsigned i = 0; while (i < s->nk && strcmp(s->k[i].ext, ext)) i++;
        if (i == s->nk) { if (i == sizeof s->k / sizeof *s->k) { s->other++; continue; } s->nk++; rf_kind *n = &s->k[i]; snprintf(n->ext, sizeof n->ext, "%s", ext); n->files = 0; n->first = c; snprintf(n->path, sizeof n->path, "%s", p); }
        s->k[i].files++;
    }
}
static void rf_say(const rf_io *io, const char *f, ...) __attribute__((format(printf, 2, 3)));
static void rf_say(const rf_io *io, const char *f, ...) { char b[900]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a); io->line(io->ctx, b); }
static void rf_names(const romfs_img *m, int64_t dir, int files, unsigned most, char *out, size_t len) {   // the names of a folder's folders or files, `most` of them
    const img_ent *d = &m->e[dir]; size_t at = 0; unsigned n = 0, all = 0; out[0] = 0;
    for (uint64_t j = 0; j < d->b; j++) {
        const img_ent *x = &m->e[d->a + j]; if (!x->type == !!files) continue;
        if (++all > most || at + x->nlen + 4 > len) continue;
        at += (size_t)snprintf(out + at, len - at, "%s%.*s", n++ ? ", " : "", x->nlen, m->names + x->name);
    }
    if (all > n && at + 24 < len) snprintf(out + at, len - at, " and %u more", all - n);
}
static void rf_tree(const romfs_img *m, const rf_io *io) {
    const img_ent *root = &m->e[0]; char z[32], form[200], kind[80]; unsigned dirs = 0;
    for (uint64_t j = 0; j < root->b; j++) dirs += !m->e[root->a + j].type;
    rf_say(io, "%llu entries, %u folders and %llu files at the top", (unsigned long long)m->n, dirs, (unsigned long long)root->b - dirs);
    for (uint64_t j = 0, n = 0; j < root->b && n < 24; j++) {
        int64_t c = (int64_t)(root->a + j); const img_ent *x = &m->e[c]; if (!x->type) continue;
        rf_form_of(io, c, x->b, form, sizeof form, kind, sizeof kind); n++;
        rf_say(io, "/%.*s: %s, %s", x->nlen, m->names + x->name, rf_size(x->b, z, sizeof z), form);
    }
    rf_sum *s = malloc(sizeof *s); if (!s) return;
    for (uint64_t j = 0, n = 0; j < root->b && n < RF_FOLDERS; j++) {
        int64_t c = (int64_t)(root->a + j); const img_ent *x = &m->e[c]; if (x->type) continue;
        char p[300], names[420], b[800]; snprintf(p, sizeof p, "%.*s", x->nlen, m->names + x->name); memset(s, 0, sizeof *s); rf_walk(m, c, p, s, 0); n++;
        for (unsigned i = 0; i < s->nk; i++) for (unsigned k = i + 1; k < s->nk; k++) if (s->k[k].files > s->k[i].files) { rf_kind t = s->k[i]; s->k[i] = s->k[k]; s->k[k] = t; }
        size_t at = 0; b[0] = 0; for (unsigned i = 0; i < s->nk && i < RF_KINDS && at < sizeof b - 60; i++) at += (size_t)snprintf(b + at, sizeof b - at, "%s%s %u", i ? ", " : "", s->k[i].ext, s->k[i].files);
        rf_names(m, c, 0, 16, names, sizeof names);
        rf_say(io, "%s/: %llu files, %s: %s%s%s%s", p, (unsigned long long)s->files, rf_size(s->bytes, z, sizeof z), b, s->nk > RF_KINDS || s->other ? " and other kinds" : "", *names ? "; folders " : "", names);
        int64_t in = c; for (uint64_t i = 0; i < x->b && !m->e[x->a].type; i++) if (!m->e[x->a + i].type) { in = (int64_t)(x->a + i); break; }   // what the files of its first folder are called
        rf_names(m, in, 1, 6, names, sizeof names); if (*names) rf_say(io, "%s/%s%.*s%s: %s", p, in == c ? "" : "", in == c ? 0 : m->e[in].nlen, m->names + m->e[in].name, in == c ? "" : "/", names);
        for (unsigned i = 0; i < s->nk && i < 3; i++) {
            const img_ent *f = &m->e[s->k[i].first]; rf_form_of(io, s->k[i].first, f->b, form, sizeof form, kind, sizeof kind);
            rf_say(io, "%s: %s, %s", s->k[i].path, rf_size(f->b, z, sizeof z), form);
        }
    }
    free(s);
}
// The mods' files (roots: the overlay's ':' list, the first that has a file wins) against the image. find: the entry of a path, below 0 when there is none
typedef struct { unsigned files, ours, fresh, unlike, lines; char lost[400]; } rf_mods_sum;
static void rf_mods_dir(const romfs_img *m, int64_t (*find)(const romfs_img *, const char *), const rf_io *io, const char *root, const char *rel, rf_mods_sum *s, int depth) {
    char dir[1024]; snprintf(dir, sizeof dir, "%s%s%s", root, *rel ? "/" : "", rel); DIR *d = opendir(dir); if (!d) return;
    for (struct dirent *e; (e = readdir(d)) && s->files < RF_MOD_FILES;) {
        if (e->d_name[0] == '.' || (!*rel && !strcmp(e->d_name, "rules.txt"))) continue;   // (rules.txt: the host's own, hle_rules.c)
        char r[700], full[1800]; struct stat st; snprintf(r, sizeof r, "%s%s%s", rel, *rel ? "/" : "", e->d_name); snprintf(full, sizeof full, "%s/%s", root, r);
        if (stat(full, &st)) continue;
        if (S_ISDIR(st.st_mode)) { if (depth < 24) rf_mods_dir(m, find, io, root, r, s, depth + 1); continue; }
        s->files++; int64_t k = find(m, r);
        if (k < 0 || !m->e[k].type) { s->fresh++; size_t at = strlen(s->lost); if (at + strlen(r) + 3 < sizeof s->lost) snprintf(s->lost + at, sizeof s->lost - at, "%s%s", at ? ", " : "", r); continue; }
        s->ours++;
        char fa[200], fb[200], ka[80], kb[80], za[32], zb[32]; rf_form_of(io, k, m->e[k].b, fa, sizeof fa, ka, sizeof ka);
        uint8_t *h = malloc(RF_HEAD); int fd = open(full, O_RDONLY); size_t n = (size_t)st.st_size < RF_HEAD ? (size_t)st.st_size : RF_HEAD;
        if (!h || fd < 0 || !romfs_image_read(fd, h, n, 0)) { snprintf(fb, sizeof fb, "not read"); snprintf(kb, sizeof kb, "?"); } else rf_form(io, h, n, (uint64_t)st.st_size, fb, sizeof fb, kb, sizeof kb);
        free(h); if (fd >= 0) close(fd);
        int unlike = strcmp(ka, kb) != 0; s->unlike += (unsigned)unlike;
        if (s->lines < RF_MOD_LINES || (unlike && s->lines < 2 * RF_MOD_LINES)) { s->lines++; rf_say(io, "mod %s: %s, %s; the game's: %s, %s%s", r, rf_size((uint64_t)st.st_size, zb, sizeof zb), fb, rf_size(m->e[k].b, za, sizeof za), fa, unlike ? ": another form" : ""); }
    }
    closedir(d);
}
static void rf_mods(const romfs_img *m, int64_t (*find)(const romfs_img *, const char *), const char *roots, const rf_io *io) {
    char *l = strdup(roots), *save = NULL; if (!l) return;
    for (char *r = strtok_r(l, ":", &save); r; r = strtok_r(NULL, ":", &save)) {
        rf_mods_sum s = {0}; const char *name = strrchr(r, '/'); rf_mods_dir(m, find, io, r, "", &s, 0);
        rf_say(io, "mod folder %s: %u files, %u in place of a file of the game (%u of another form), %u the game has no file for%s%s", name ? name + 1 : r, s.files, s.ours, s.unlike, s.fresh, *s.lost ? ": " : "", s.lost);
    }
    free(l);
}
