// tickwait.h: a frame limiter that polls the clock is slept through without its frames coming any later, and nothing else is.
// The game's loop is played on a clock of the test's own: work, then reads of the clock until a period has passed since the last one let the loop go
#include "../tickwait.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

#define MS 1000000.0
#define POLL 220          // ns from one read to the next
#define SITE 0x19d1c40ull
#define SITE_FIRST 0x19d1b98ull

static uint32_t rs = 1;
static double rnd(void) { rs = rs * 1664525u + 1013904223u; return (double)(rs >> 8) / (1 << 24); }

static tickwait w;
static uint64_t now, svc, ref;
static double wake_ms(void) { return 0.02 + 0.08 * rnd(); }   // how late a sleep ends: the usual
static double (*wake)(void);
typedef struct { int frames, waited, slept, late, sleeps; double poll_ms, slept_ms, worst_ms; } result;

// One read as the host answers it. Returns the time the game gets
static uint64_t read_clock(uint64_t site) {
    uint64_t until = tkw_read(&w, site, site, svc, now);
    if (until) { assert(until > now); now = until + (uint64_t)(wake() * MS); tkw_woke(&w, until, now); }
    return now;
}
// One frame: work, then the limiter. first: the loop looks at the clock once from another place before it (what a compiler makes of a while loop); chain: the next period
// starts where the last one was due, not where it ended
static int strays;   // other code reads the clock too, through the same place in the SDK: before the loop and after it, with no SVC between
static uint64_t sleeps(void) { uint64_t n = 0; for (int i = 0; i < TKW_SITES; i++) n += w.s[i].sleeps; return n; }
static uint64_t slept_ns(void) { uint64_t n = 0; for (int i = 0; i < TKW_SITES; i++) n += w.s[i].slept_ns; return n; }
static uint64_t wrongs(void) { uint64_t n = 0; for (int i = 0; i < TKW_SITES; i++) n += w.s[i].wrong; return n; }
static void frame(double work_ms, double period_ms, int first, int chain, result *r) {
    uint64_t period = (uint64_t)(period_ms * MS); int s0 = (int)sleeps();
    svc += 40; now += (uint64_t)(work_ms * MS); svc += 3;
    if (strays) for (int k = 0; k < 20; k++) { read_clock(SITE); now += (uint64_t)(rnd() * 60000); }
    uint64_t due = ref + period, begin = now, t;
    int waited = now < due; uint64_t slept0 = slept_ns();
    if (first) { t = read_clock(SITE_FIRST); now += POLL; if (t >= due) goto out; }
    do { t = read_clock(SITE); now += POLL; } while (t < due);
out:
    r->frames++; r->waited += waited; r->slept += (int)sleeps() > s0; r->sleeps += (int)sleeps() - s0;
    if (waited) {
        double over = (double)(t - due) / MS, sl = (double)(slept_ns() - slept0) / MS;
        r->slept_ms += sl; r->poll_ms += (double)(now - begin) / MS - sl;
        if (over > r->worst_ms) r->worst_ms = over;
        r->late += over > 0.01;   // later than the next read would have been without a sleep
    }
    ref = chain && t < due + period ? due : t;
    if (strays) for (int k = 0; k < 30; k++) { read_clock(SITE); now += (uint64_t)(12000 + rnd() * 90000); }
}
static uint64_t period_of(uint64_t site) { tickwait_site *s = tkw_site(&w, site); return s ? s->period : 0; }
static void fresh(void) { memset(&w, 0, sizeof w); now = 5000000000ull; ref = now; svc = 100; wake = wake_ms; }
static result play(int n, double work, double spread, double period, int first, int chain) {
    result r = {0};
    for (int i = 0; i < n; i++) frame(work + (rnd() - 0.5) * 2 * spread, period, first, chain, &r);
    return r;
}
static void show(const char *what, const result *r) {
    printf("%-34s %5d frames, %5d waited, %5d slept: %.2f ms polled and %.2f ms slept a wait; %d late, %.3f ms at worst; margin %.2f ms\n", what, r->frames, r->waited, r->slept,
           r->waited ? r->poll_ms / r->waited : 0, r->waited ? r->slept_ms / r->waited : 0, r->late, r->worst_ms, w.margin / MS);
}

static double sloppy(void) { return rnd() < 0.02 ? 2.2 : 0.02 + 0.08 * rnd(); }   // two in a hundred wake 2.2 ms late
static double coarse(void) { return 0.4 + 0.5 * rnd(); }

int main(void) {
    result r; setvbuf(stdout, NULL, _IONBF, 0);
    for (int kind = 0; kind < 8; kind++) {   // the loop's two shapes, each with either way of starting the next period, and all of that with stray reads around the loop
        int first = kind & 1, chain = kind >> 1 & 1; strays = kind >> 2;
        printf("-- loop %d, next period from %s%s\n", first + 1, chain ? "when the last was due" : "the last read", strays ? ", other reads of the clock around it" : "");
        // Calm scenes under the 30 fps limiter: slept through after nine frames, polled for the margin only, and no frame ends later than by polling alone
        fresh(); r = play(3000, 13, 3, 1000 / 30.0, first, chain); show("30 fps", &r);
        assert(r.waited == 3000 && r.slept >= 3000 - TKW_NEED - 2 && !r.late && r.poll_ms / r.waited < 1.75 && r.slept_ms / r.waited > (strays ? 16 : 18));
        assert(tkw_apart(period_of(SITE), 33333333) < 2000);
        // One frame in eight takes longer than its period: the others are still slept through, none ends late
        fresh(); r = (result){0}; for (int i = 0; i < 4000; i++) frame(rnd() < 0.125 ? 34 + 20 * rnd() : 14 + 6 * rnd(), 1000 / 30.0, first, chain, &r);
        show("30 fps with overruns", &r);
        assert(!r.late && r.slept > r.waited * 3 / 4);
        // The rate goes up (a cap of 40): at most a frame or two late while it is found out, then slept through at the new rate; down again: none late
        fresh(); play(300, 13, 3, 1000 / 30.0, first, chain); r = play(600, 13, 3, 25, first, chain); show("30 to 40 fps", &r);
        assert(r.late <= 2 && r.slept > 500 && r.worst_ms < 9 && tkw_apart(period_of(SITE), 25000000) < 2000);
        r = play(600, 13, 3, 1000 / 30.0, first, chain); show("40 to 30 fps", &r);
        assert(!r.late && r.slept > 500 && tkw_apart(period_of(SITE), 33333333) < 2000);
        // A system that wakes threads late: the margin covers what it has seen
        fresh(); wake = coarse; r = play(3000, 13, 3, 1000 / 30.0, first, chain); show("slow wake-ups", &r); assert(!r.late && r.slept > 2900);
        fresh(); wake = sloppy; r = play(6000, 13, 3, 1000 / 30.0, first, chain); show("a few very late wake-ups", &r); assert(r.late * 1000 < r.frames * 4 && r.slept > 5800);
    }
    strays = 0;
    // Work that nearly fills the period leaves little worth a sleep
    fresh(); r = play(2000, 32.2, 0.9, 1000 / 30.0, 0, 0); show("hardly any wait", &r); assert(!r.late && r.slept * 4 < r.waited);
    // Losing the core for 8 ms inside the loop now and then
    fresh(); r = (result){0};
    for (int i = 0; i < 3000; i++) {
        if (i % 97 == 50) { svc += 40; now += (uint64_t)(12 * MS); for (int k = 0; k < 3000; k++) { read_clock(SITE); now += POLL; } now += (uint64_t)(8 * MS); frame(0, 1000 / 30.0, 0, 0, &r); }
        else frame(13 + 3 * rnd(), 1000 / 30.0, 0, 0, &r);
    }
    show("preempted in the loop", &r); assert(!r.late && r.slept > 2600);

    // What is not a frame limiter is never slept through: a clock read now and then, a timer read around every job, a spin that ends when another thread is done, a loop with an SVC
    fresh(); for (int i = 0; i < 200000; i++) { svc += rnd() < 0.3; now += (uint64_t)(rnd() * 90000); assert(!tkw_read(&w, 0x1000 + (rs >> 20) % 7 * 4, 0, svc, now)); }
    assert(!sleeps());
    fresh(); { uint64_t slept = 0; for (int i = 0; i < 4000; i++) { svc += 9; now += (uint64_t)((4 + 9 * rnd()) * MS); uint64_t end = now + (uint64_t)((1 + 14 * rnd()) * MS); while (now < end) { read_clock(SITE); now += POLL; } slept = sleeps(); }
        printf("a spin on another thread: %llu sleeps in 4000 waits, %u wrong\n", (unsigned long long)slept, (unsigned)wrongs()); assert(slept < 12); }
    fresh(); for (int i = 0; i < 400; i++) { now += (uint64_t)(12 * MS); uint64_t due = now + (uint64_t)(20 * MS); while (now < due) { svc++; assert(!tkw_read(&w, SITE, SITE, svc, now)); now += 900; } }
    assert(!sleeps());

    // A spin that ends with another thread's work, which itself keeps to an even 30 fps give or take 0.4 ms: whatever is slept ends in time or stops being slept
    fresh(); { int late = 0; double worst = 0; uint64_t t0 = now; for (int i = 1; i <= 6000; i++) { svc += 9; now += (uint64_t)((10 + 4 * rnd()) * MS); uint64_t end = t0 + (uint64_t)((i * 1000 / 30.0 + 0.8 * rnd()) * MS);
            if (now >= end) continue; while (now < end) { read_clock(SITE); now += POLL; } double over = (double)(now - end) / MS; late += over > 0.02; if (over > worst) worst = over; }
        printf("a spin on a paced thread: %d of 6000 ended late, %.2f ms at worst, %u sleeps, %u wrong\n", late, worst, (unsigned)sleeps(), (unsigned)wrongs()); assert(late < 60 && worst < 2); }

    // Two waits a frame in one thread, 9 ms apart, each at an even 30 a second: both are learned
    fresh(); { int late = 0; uint64_t t0 = now; for (int i = 1; i <= 2000; i++) for (int k = 0; k < 2; k++) {
            uint64_t end = t0 + (uint64_t)((i * 1000 / 30.0 + k * 9) * MS); svc += 9; now += (uint64_t)((2 + rnd()) * MS); while (now < end) { read_clock(SITE + 64 * (uint64_t)k); now += POLL; } late += now - end > 20000; }
        printf("two waits a frame: %d ended late, %u sleeps\n", late, (unsigned)sleeps()); assert(!late && sleeps() > 3900); }

    // The report's figures
    fresh(); r = play(300, 13, 3, 1000 / 30.0, 0, 0); { tickwait_site *s = tkw_busiest(&w); assert(s && s->site == SITE && s->waits >= 299 && s->sleeps == (uint32_t)r.sleeps && s->slept_ns > 0 && s->wait_ns > s->slept_ns && !s->over && !s->wrong); }
    puts("tickwait: passed");
    return 0;
}
