// code_find.h: functions found by a table made here, and numbers handed to calls in instructions put together here
#include "../code_find.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
static uint8_t img[0x4000]; static uint64_t got[16]; static int ngot;
static void hit(void *c, uint64_t o) { (void)c; assert(ngot < 16); got[ngot++] = o; }
static void w32(uint64_t at, uint32_t v) { memcpy(img + at, &v, 4); }
int main(void) {
    cf_code c; uint64_t s = 0, e = 0; enum { MOD = 0x3000, HDR = 0x3100, FDE = 0x3400, TEXT = 0x2000 };
    assert(!cf_open(&c, img, sizeof img, TEXT) && !cf_fn(&c, 0x100, &s, &e));   // no MOD0: nothing is known
    w32(4, MOD); memcpy(img + MOD, "MOD0", 4); w32(MOD + 0x10, HDR - MOD); img[HDR] = 1; img[HDR + 1] = 0x1b; img[HDR + 2] = 3; img[HDR + 3] = 0x3b; w32(HDR + 8, 3);
    static const struct { uint32_t at, len; } f[] = {{0x100, 0x40}, {0x180, 0x200}, {0x1000, 0}};
    for (uint32_t i = 0; i < 3; i++) { w32(HDR + 12 + i * 8, f[i].at - HDR); w32(HDR + 16 + i * 8, FDE + i * 0x20 - HDR); w32(FDE + i * 0x20 + 12, f[i].len); }
    assert(cf_open(&c, img, sizeof img, TEXT) && c.n == 3 && cf_start(&c, 1) == 0x180);
    assert(!cf_fn(&c, 0xfc, &s, &e) && cf_fn(&c, 0x100, &s, &e) && s == 0x100 && e == 0x140 && cf_fn(&c, 0x13c, &s, &e) && !cf_fn(&c, 0x140, &s, &e) && cf_fn(&c, 0x37c, &s, &e) && s == 0x180 && e == 0x380 && !cf_fn(&c, 0x380, &s, &e));
    assert(cf_fn(&c, 0x1ffc, &s, &e) && s == 0x1000 && e == TEXT && !cf_fn(&c, TEXT, &s, &e));   // without a length of its own, the last one ends with the code
    w32(HDR + 8, 0x10000); assert(!cf_open(&c, img, sizeof img, TEXT)); w32(HDR + 8, 3); img[HDR + 3] = 0x1b; assert(!cf_open(&c, img, sizeof img, TEXT)); img[HDR + 3] = 0x3b; w32(MOD + 0x10, 0x7fffffff); assert(!cf_open(&c, img, sizeof img, TEXT)); w32(MOD + 0x10, HDR - MOD); assert(cf_open(&c, img, sizeof img, TEXT));

    // 373 = 0x175: handed over in w1 before a call; compared; put somewhere without a call; in a register that is no argument; replaced before the call; past a return
    w32(0x200, 0x52802ea1); w32(0x204, 0xaa1303e0); w32(0x208, 0x94000123);                       // mov w1, #373; mov x0, x19; bl
    w32(0x240, 0x7105d51f);                                                                       // cmp w8, #373
    w32(0x280, 0x52802ea2); w32(0x2b0, 0x94000001);                                               // mov w2, #373; the call comes too late
    w32(0x300, 0x52802ea9); w32(0x304, 0x94000001);                                               // mov w9, #373: no argument
    w32(0x340, 0x52802ea1); w32(0x344, 0x52800021); w32(0x348, 0x94000001);                       // mov w1, #373; mov w1, #1; bl
    w32(0x380, 0x52802ea0); w32(0x384, 0xd65f03c0); w32(0x388, 0x94000001);                       // mov w0, #373; ret
    w32(0x3c0, 0xd2802ea1); w32(0x3c4, 0xd63f0100);                                               // mov x1, #373; blr x8
    ngot = 0; assert(cf_calls(&c, 0, sizeof img, 373, hit, NULL) == 3 && got[0] == 0x200 && got[1] == 0x240 && got[2] == 0x3c0);
    ngot = 0; assert(cf_calls(&c, 0x204, 0x3c0, 373, hit, NULL) == 1 && got[0] == 0x240);
    // 212000 = 0x33c20, two instructions, in either place before the call; its low half alone is not it, nor is another high half
    w32(0x500, 0x52878401); w32(0x504, 0xf9400260); w32(0x508, 0x72a00061); w32(0x50c, 0x94000001);
    w32(0x540, 0x52878401); w32(0x544, 0x94000001); w32(0x580, 0x52878401); w32(0x584, 0x72a00081); w32(0x588, 0x94000001);
    ngot = 0; assert(cf_calls(&c, 0, TEXT, 212000, hit, NULL) == 1 && got[0] == 0x500);
    ngot = 0; assert(cf_calls(&c, 0, TEXT, 0x3c20, hit, NULL) == 1 && got[0] == 0x540);
    // 0x1ebc0 bytes into an object, in one register or in two steps; other places, another base, and too late are not
    w32(0x700, 0x529d7808); w32(0x704, 0xaa1303e0); w32(0x708, 0x72a00028); w32(0x70c, 0xf8686a60);   // mov w8, #0xebc0; movk w8, #1, lsl #16; ldr x0, [x19, x8]
    w32(0x740, 0x91407a68); w32(0x744, 0xf945e100); w32(0x780, 0x91407a68); w32(0x784, 0xb90bc101);   // add x8, x19, #0x1e, lsl #12; ldr x0, [x8, #0xbc0]; the same with str w1
    w32(0x7c0, 0x91407a68); w32(0x7c4, 0x912f0109); w32(0x800, 0x91407a68); w32(0x804, 0x3dc2f100);   // add x9, x8, #0xbc0; ldr q0, [x8, #0xbc0]
    w32(0x840, 0x91407a68); w32(0x844, 0xf945e500); w32(0x848, 0xf945e120); w32(0x880, 0x91407e68); w32(0x884, 0xf945e100); w32(0x8c0, 0x91407a68); w32(0x8e4, 0xf945e100);
    ngot = 0; assert(cf_uses(&c, 0, TEXT, 0x1ebc0, hit, NULL) == 5 && got[0] == 0x700 && got[1] == 0x740 && got[2] == 0x780 && got[3] == 0x7c0 && got[4] == 0x800);
    ngot = 0; assert(cf_uses(&c, 0x704, 0x7c0, 0x1ebc0, hit, NULL) == 2 && cf_uses(&c, 0, TEXT, 0x1e000, hit, NULL) == 6);
    puts("code_find: ok"); return 0;
}
