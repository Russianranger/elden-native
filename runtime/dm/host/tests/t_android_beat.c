// The even beat of a limited frame rate (vka_beat.h) against a simulated game, GPU, queue and compositor: the compositor wakes up `lead` ms before every refresh and takes up
// the oldest image that is done, has arrived and whose desired time lies before that refresh; its timing comes back five presents later, as on Android
#include "../../gfx/vk_android/vka_beat.h"
#include <assert.h>
#include <math.h>
#include <stdlib.h>
static uint32_t rng = 1;
static double rnd(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng / 4294967296.0; }
static double gauss(void) { double s = 0; for (int i = 0; i < 12; i++) s += rnd(); return s - 6; }
typedef struct {
    double hz, says_hz;       // the panel's refresh rate and the one the driver reports
    double fps;               // the limit
    double lead, lead_j;      // ms from the compositor's wake-up to the refresh, and its jitter
    double gpu, gpu_j, wander;   // ms of GPU work: mean, scatter, slow wander
    double spike_p, spike;    // a frame's chance of a longer one, and how much longer (ms)
    double cpu_p, cpu;        // the same for the game's own frame (its limiter starts over from the late end)
    double copy, copy_j;      // ms from the present call to the copy's end
    double arrive;            // ms the present call takes to hand the image over
    int bias;                 // refreshes the panel shows an image after the one the compositor counted on
    int no_margin;            // the driver reports no margins
    int catch_up;             // the limiter keeps its own times, so a late frame is followed by quicker ones
    double fps2; int from2, to2;   // a stretch at another rate (a heavy scene)
} world;
typedef struct { double even, worst_run, late_ms, lat, lat_p99, longest; int dropped, frames; double shake; } result;
enum { N = 4000, SKIP = 120 };
static result play(const world *w, int beat_on, vka_beat *b) {
    static double ready[N], done[N], arrived[N], want[N], shown[N], marg[N], early[N]; static uint8_t told[N];
    memset(b, 0, sizeof *b); memset(told, 0, sizeof told);
    double R = 1000 / w->hz, base = 1000 + rnd() * R; uint64_t refresh = (uint64_t)(1e9 / w->says_hz);
    double start = 1000, gpu_end = 0, wander = 0, due_start = 1000; int head = 0; double vs = 0; long j = 0;
    unsigned n = vb_refreshes((uint64_t)(1e9 / w->fps), refresh);
    for (int i = 0; i < N; i++) { shown[i] = -1; }
    double t_sf = 0;
    for (int i = 0; i < N; i++) {
        double P = 1000 / (w->fps2 && i >= w->from2 && i < w->to2 ? w->fps2 : w->fps);
        // the game: its frame starts when its limiter lets it, its GPU work follows, one frame after the other
        double over = rnd() < w->cpu_p ? w->cpu : 0;
        due_start += P; start = w->catch_up ? fmax(start + 5, due_start) + (over ? over : 0) : start + P + over;
        if (!w->catch_up) due_start = start;
        wander = wander * 0.995 + gauss() * 0.1 * w->wander;
        double g = w->gpu + wander + fabs(gauss()) * w->gpu_j + (rnd() < w->spike_p ? w->spike : 0); if (g < 1) g = 1;
        gpu_end = fmax(gpu_end, start) + g; ready[i] = gpu_end + 0.2;
        if (i && ready[i] < ready[i - 1] + 0.5) ready[i] = ready[i - 1] + 0.5;
        // the compositor up to this present call
        for (;;) {
            vs = base + j * R; t_sf = vs - w->lead + gauss() * w->lead_j;
            if (t_sf > ready[i]) break;
            int up = -1;
            while (head < i && arrived[head] <= t_sf && done[head] <= t_sf && want[head] < vs) { up = head++; if (want[up] == 0) break; }   // (timed images do not wait for each other: the last one due wins)
            if (up >= 0) { shown[up] = vs + w->bias * R; marg[up] = t_sf - done[up]; early[up] = shown[up]; while (marg[up] > R && early[up] - R > t_sf) { marg[up] -= R; early[up] -= R; } }
            j++;
        }
        // the timing of the frames five and more presents back
        for (int k = 0; k + 5 <= i; k++) if (k > i - 40 && !told[k] && shown[k] > 0 && shown[k] + 2 < ready[i]) {
            double off = gauss() * 0.02; told[k] = 1;
            vb_seen(b, (uint32_t)(k + 7), (uint64_t)((shown[k] + off) * 1e6), (uint64_t)((off + (w->no_margin ? shown[k] : early[k])) * 1e6), w->no_margin ? 0 : (int64_t)(marg[k] * 1e6));
        }
        uint64_t q = n ? vb_want(b, (uint32_t)(i + 7), (uint64_t)(ready[i] * 1e6), refresh, n) : 0;
        want[i] = beat_on ? q / 1e6 : 0;
        done[i] = ready[i] + w->copy + rnd() * w->copy_j; arrived[i] = ready[i] + w->arrive * (0.8 + 0.4 * rnd());
        if (n) vb_handed(b, (uint32_t)(i + 7), (uint64_t)(arrived[i] * 1e6));
    }
    result r = {0}; double last = -1, lats[N]; int nl = 0, even = 0, tot = 0, run = 0, wr = 0; double e_was = 0;
    for (int i = SKIP; i < N - 20; i++) {
        if (shown[i] < 0) { r.dropped++; continue; }
        lats[nl++] = shown[i] - ready[i]; r.lat += shown[i] - ready[i];
        if (last > 0) { double iv = shown[i] - last; int k = (int)lround(iv / R); tot++; if (k == (int)n) { even++; run = 0; } else if (++run > wr) wr = run; if (iv > r.longest) r.longest = iv; r.shake += fabs(k - (double)n); }
        last = shown[i]; (void)e_was;
    }
    r.frames = tot; r.even = 100.0 * even / tot; r.lat /= nl; r.worst_run = wr; r.shake = 100 * r.shake / tot;
    for (int i = 1; i < nl; i++) { double v = lats[i]; int k = i; while (k > 0 && lats[k - 1] > v) { lats[k] = lats[k - 1]; k--; } lats[k] = v; }
    r.lat_p99 = lats[nl * 99 / 100];
    return r;
}
static int bad;
static void compare(const char *what, world w, double least_even, double most_extra) {
    static vka_beat b; char line[500]; if (!w.says_hz) w.says_hz = w.hz;
    result a = {0}, z = {0}; const int runs = 6;
    for (int s = 0; s < runs; s++) {
        rng = 1u + 2654435761u * (unsigned)(s + 1); result x = play(&w, 0, &b); rng = 1u + 2654435761u * (unsigned)(s + 1); result y = play(&w, 1, &b);
        a.even += x.even / runs; a.lat += x.lat / runs; a.lat_p99 += x.lat_p99 / runs; a.dropped += x.dropped; a.longest = fmax(a.longest, x.longest);
        z.even += y.even / runs; z.lat += y.lat / runs; z.lat_p99 += y.lat_p99 / runs; z.dropped += y.dropped; z.longest = fmax(z.longest, y.longest);
    }
    int ok = z.even >= least_even && z.even >= a.even - 0.3 && z.lat <= a.lat + most_extra && z.dropped <= a.dropped + 2;
    printf("%s %-46s even %6.2f %% -> %6.2f %%; from the present to the screen %5.1f -> %5.1f ms (p99 %5.1f -> %5.1f), longest %5.1f -> %5.1f, dropped %d -> %d\n", ok ? "ok  " : "BAD ", what, a.even, z.even, a.lat, z.lat, a.lat_p99,
           z.lat_p99, a.longest, z.longest, a.dropped, z.dropped);
    if (getenv("V") && vb_line(&b, line, sizeof line)) printf("       %s\n", line);
    bad += !ok;
}
int main(void) {
    assert(vb_refreshes(33333333, 8333333) == 4 && vb_refreshes(33333333, 16666667) == 2 && vb_refreshes(25000000, 8333333) == 3 && vb_refreshes(33333333, 11111111) == 3);
    assert(!vb_refreshes(25000000, 16666667) && !vb_refreshes(22222222, 8333333) && !vb_refreshes(16666667, 16666667) && !vb_refreshes(33333333, 0) && !vb_refreshes(0, 8333333));
    assert(vb_refreshes(33333333, 16681000) == 2 && vb_refreshes(50000000, 8333333) == 6);
    world thor = {.hz = 120, .fps = 30, .lead = 11, .lead_j = 0.15, .gpu = 17, .gpu_j = 0.8, .wander = 0.3, .copy = 1.0, .copy_j = 1.5, .arrive = 1.5}, w;
    compare("120 Hz, calm", thor, 99, 9);
    w = thor; w.gpu = 22; w.gpu_j = 2.5; w.wander = 1; compare("120 Hz, uneven GPU work", w, 96, 10);
    w = thor; w.gpu = 22; w.gpu_j = 2.5; w.wander = 1; w.spike_p = 0.004; w.spike = 9; w.copy_j = 5; compare("120 Hz, uneven, spikes, a busy queue", w, 93, 13);
    w = thor; w.hz = w.says_hz = 60; w.lead = 14; compare("60 Hz, calm", w, 99, 17);
    w.gpu = 22; w.gpu_j = 2.5; w.wander = 1; compare("60 Hz, uneven GPU work", w, 97, 17);
    w = thor; w.fps = 40; w.gpu = 15; w.gpu_j = 1.5; compare("40 fps at 120 Hz", w, 97, 9);
    w = thor; w.hz = 120.03; w.says_hz = 119.9; compare("the panel a little fast, the driver a little off", w, 98.5, 9);
    w = thor; w.hz = 119.95; w.says_hz = 120; compare("the panel a little slow", w, 98.5, 9);
    w = thor; w.cpu_p = 0.003; w.cpu = 21; compare("long frames of the game's, its limiter starts over", w, 98, 9);
    w.catch_up = 1; compare("the same, its limiter keeps its times", w, 97, 12);
    w = thor; w.gpu = 24; w.gpu_j = 5; w.wander = 2; w.spike_p = 0.02; w.spike = 10; w.copy_j = 4; w.arrive = 6; compare("120 Hz, a heavy and very uneven scene", w, 90, 20);
    w = thor; w.arrive = 7; compare("the present call holds the image for 7 ms", w, 98, 9);
    w = thor; w.arrive = 12; w.copy_j = 0.5; compare("the same for 12 ms", w, 98, 9);
    w = thor; w.bias = 1; compare("the panel a refresh behind the compositor's count", w, 98.5, 9);
    w = thor; w.fps2 = 27; w.from2 = 1300; w.to2 = 2700; w.gpu_j = 2; compare("a stretch at 27 fps", w, 60, 12);
    w = thor; w.no_margin = 1; compare("a driver without margins: left alone", w, 0, 0.5);
    // Anything else: the picture is never held back for long, and frames are not lost
    double most = 0, least = 100; int lost = 0;
    for (int s = 0; s < 60; s++) {
        rng = 77u + 40503u * (unsigned)s; static vka_beat b; double hz[] = {60, 90, 120, 144}, fps[] = {30, 30, 40, 20, 24, 45};
        world x = {.hz = hz[(int)(rnd() * 4)], .fps = fps[(int)(rnd() * 6)], .lead = 5 + rnd() * 20, .lead_j = rnd() * 0.6, .gpu = 8 + rnd() * 18, .gpu_j = rnd() * 6, .wander = rnd() * 3, .spike_p = rnd() * 0.03,
                   .spike = rnd() * 40, .cpu_p = rnd() * 0.01, .cpu = rnd() * 60, .copy = rnd() * 3, .copy_j = rnd() * 8, .arrive = 0.3 + rnd() * 10, .bias = rnd() < 0.2, .catch_up = rnd() < 0.5};
        x.says_hz = x.hz * (1 + (rnd() - 0.5) * 0.01); x.hz *= 1 + (rnd() - 0.5) * 0.001; if (x.gpu + x.gpu_j > 0.85 * 1000 / x.fps) x.gpu = 0.6 * 1000 / x.fps;
        uint32_t seed = rng; result a = play(&x, 0, &b); rng = seed; result z = play(&x, 1, &b); double extra = z.lat - a.lat, R = 1000 / x.hz;
        if (extra > most) most = extra;
        if (z.even - a.even < least) least = z.even - a.even;
        lost += z.dropped - a.dropped > 6;
        if (extra > 3 * R + 12 || z.even < a.even - 1.5) { bad++; printf("BAD  world %d: %.0f Hz, %.0f fps, lead %.1f, GPU %.1f + %.1f, copy %.1f + %.1f, call %.1f, behind %d, catches up %d: even %.2f -> %.2f %%, %.1f -> %.1f ms\n", s, x.hz, x.fps, x.lead, x.gpu,
                                                       x.gpu_j, x.copy, x.copy_j, x.arrive, x.bias, x.catch_up, a.even, z.even, a.lat, z.lat); }
    }
    printf("%s 60 made-up phones and scenes: at most %.1f ms more on the way, the evenness %+.2f points at worst, %d with frames lost\n", bad || lost > 3 ? "BAD " : "ok  ", most, least, lost); bad += lost > 3;
    {   // a pause, another refresh rate and another rate start over; frames nobody asked about and unknown ids are left alone; the ids may wrap
        static vka_beat b; memset(&b, 0, sizeof b); uint64_t t = 5000000000ull, R = 8333333; uint32_t id = UINT32_MAX - 30; char l[500];
        for (int i = 0; i < 100; i++, id++, t += 4 * R) { uint64_t q = vb_want(&b, id, t, R, 4); vb_handed(&b, id, t + 1000000); vb_seen(&b, id - 5, t - 16 * R + 5000000 - 8000000, t - 16 * R + 5000000 - 8000000, 3000000); assert(!q || (q > t && q < t + 60000000)); if (i > 20) assert(q); }
        assert(b.needs && b.due && vb_line(&b, l, sizeof l) && strstr(l, "4 refreshes a frame at 120.00 Hz") && !vb_line(&b, l, sizeof l));
        vka_beat was = b; assert(!vb_want(&b, id, t + 600000000, R, 4) && !b.needs && !b.due); b = was;
        assert(!vb_want(&b, id, t, 2 * R, 2) && !b.needs); b = was; assert(!vb_want(&b, id, t, R, 3) && !b.needs); b = was;
        assert(vb_want(&b, id, t, R + R / 500, 4) && b.needs);   // (the driver's own drift)
        b = was; vb_seen(&b, id + 1000, t, t, 1); vb_seen(&b, id - 50, t, t, 1); vb_handed(&b, id + 3, t); assert(b.needs == was.needs);
        b = was; vb_want(&b, id, t, R, 4); vb_seen(&b, id, 0, 0, 0); assert(b.needs == was.needs);
    }
    if (bad) { printf("%d FAILED\n", bad); return 1; }
    puts("PASS"); return 0;
}
