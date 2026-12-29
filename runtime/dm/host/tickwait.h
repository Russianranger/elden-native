// A frame limiter that polls the clock. Elden Ring's own 30 fps wait (CSFlipper::Flip, main+0x19d1aa0; found by s7oth, PRs #14 and #18) reads the system counter over and over
// until a thirtieth of a second has passed since the frame before. On the Switch 2 that costs nothing anyone else could use; here it keeps one of the fastest cores at full
// clock for the rest of every frame, which is heat, battery and a core the renderer's threads cannot have. The yield back-off and the spin gates (hle_thread.c) do not see the
// loop: it makes no SVC and polls no memory.
//
// Nothing here knows the loop's address. A wait is recognised by what it does: reads of the clock from one call site, one straight after the other, for half a millisecond and
// more. Once such waits have ended the same time apart eight times in a row, that time is the limiter's period, and the next wait is slept through up to a margin before the
// moment it is due to end. The loop then polls the rest itself, so it ends on the same tick as before and the frames keep their pace. What the game reads stays the real clock.
//
// Wrong guesses cost one frame, not a habit: a wait that turns out to be over when the sleep ends (the period got shorter, or the wait was for something else) drops what was
// learned, and it takes twice as many equal waits to learn again. A sleep the system ended late widens the margin. The wait after a frame that came late, which had none of
// its own, is polled in full: where its period starts depends on the game.
//
// Pure logic on one thread's own state, times in nanoseconds of one clock: dm/host/tests/t_android_tickwait.c
#ifndef DM_TICKWAIT_H
#define DM_TICKWAIT_H
#include <stdint.h>
#include <string.h>

enum { TKW_POLLS = 16,            // reads straight after each other before a wait may be slept through: a look at the clock now and then is no wait
       TKW_NEED = 8, TKW_NEED_MAX = 256,   // equal periods in a row before the first sleep, and at most after wrong guesses
       TKW_SITES = 4 };           // waits of one thread learned side by side
#define TKW_DENSE 10000ull        // reads this close are one straight after the other (a poll takes well under a microsecond)
#define TKW_GAP 5000000ull        // reads further apart than this belong to different waits; between the two, the loop may have been interrupted
#define TKW_SPIN 500000ull        // a run of reads this long is a wait
#define TKW_SAME 150000ull        // periods this close are the same one
#define TKW_SHORTEST 3000000ull   // periods taken for a limiter's: 333 to 9 a second
#define TKW_LONGEST 110000000ull
#define TKW_MARGIN 1500000ull     // polled at the end of each wait: covers the wake-up, and lets the core come back up to speed
#define TKW_MARGIN_MAX 5000000ull
#define TKW_WORTH 300000ull       // a shorter sleep is not worth the call

typedef struct {                  // a wait as learned: when it last ended, its period (0: not known), and the candidate being counted
    uint64_t site, lr, end, period, cand; uint32_t seen, need;
    uint32_t waits, sleeps, over, wrong; uint64_t wait_ns, slept_ns;   // since the last report
} tickwait_site;
typedef struct {
    // The run of reads under way (n = 0: none). mark: the last read of its last dense stretch, where the loop was still polling; reads of other code after it do not count
    uint64_t site, svc, lr, first, last, mark, due, wake; uint32_t n, dense; int slept;
    tickwait_site s[TKW_SITES];
    uint64_t margin, late, late_max;   // late: the worst wake-up of late, fading; late_max: the worst since the last report
} tickwait;

static inline uint64_t tkw_apart(uint64_t a, uint64_t b) { return a > b ? a - b : b - a; }
static inline tickwait_site *tkw_site(tickwait *w, uint64_t site) { for (int i = 0; i < TKW_SITES; i++) if (w->s[i].site == site) return &w->s[i]; return 0; }
static inline tickwait_site *tkw_new(tickwait *w) {   // a free record, or the one whose wait ended longest ago
    tickwait_site *o = &w->s[0];
    for (int i = 0; i < TKW_SITES; i++) { if (!w->s[i].site) return &w->s[i]; if (w->s[i].end < o->end) o = &w->s[i]; }
    return o;
}
static inline void tkw_learn(tickwait *w, tickwait_site *s, uint64_t d) {   // two waits in a row ended d apart
    if (d < TKW_SHORTEST || d > TKW_LONGEST) return;
    if (s->period && tkw_apart(d, s->period) <= TKW_SAME) {   // the usual case: down at once, up slowly (a wait the system held up ends late, never early)
        if (d < s->period) s->period = d; else s->period += (d - s->period) / 16;
        s->cand = 0; s->seen = 0;
        return;
    }
    if (s->period && d < s->period && s->period - d <= w->margin) { s->period = d; return; }   // ended while the margin was being polled: a little shorter than thought
    // Another period: counted until it has come often enough in a row. The known one stays until then; if the new one is shorter, the first sleep shows it (tkw_close)
    if (s->cand && tkw_apart(d, s->cand) <= TKW_SAME) { s->seen++; if (d < s->cand) s->cand = d; } else { s->cand = d; s->seen = 1; }
    if (s->seen >= (s->need ? s->need : TKW_NEED)) { s->period = s->cand; s->cand = 0; s->seen = 0; }
}
// The run of reads is over: what it says about its wait
static inline void tkw_close(tickwait *w) {
    int wait = w->n && (w->slept || (w->mark && w->mark - w->first >= TKW_SPIN)); w->n = 0;
    if (!wait) return;   // a look at the clock, or a frame that came late: its limiter reads it once and goes on
    tickwait_site *s = tkw_site(w, w->site);
    if (!s) { s = tkw_new(w); memset(s, 0, sizeof *s); s->site = w->site; s->lr = w->lr; }
    int polled = w->mark > w->wake; uint64_t end = polled ? w->mark : w->wake;
    s->waits++; s->wait_ns += end - w->first;
    if (!polled) {   // over by the time the sleep ended: nothing was polled after it
        if (w->wake + 50000 >= w->due) s->over++;   // woken too late: tkw_woke has widened the margin for the next ones
        else {                                      // or it had ended before it was due: the period is not what was thought
            uint32_t need = s->need ? s->need : TKW_NEED;
            s->wrong++; s->period = s->cand = 0; s->seen = 0; s->need = need * 2 > TKW_NEED_MAX ? TKW_NEED_MAX : need * 2;
        }
    } else if (s->end) tkw_learn(w, s, end - s->end);
    s->end = end;
}
// One read of the clock, at `now`, from call site `site` (not 0; lr: for the log), svc = the thread's SVC count (a loop that makes SVCs is not one of these).
// Returns when to sleep until before the read is answered, 0 = answer it now. After the sleep: tkw_woke, and the read is answered with the time it is then
static inline uint64_t tkw_read(tickwait *w, uint64_t site, uint64_t lr, uint64_t svc, uint64_t now) {
    if (w->n && (site != w->site || svc != w->svc || now - w->last > TKW_GAP)) tkw_close(w);
    if (!w->n) { w->site = site; w->lr = lr; w->svc = svc; w->first = now; w->mark = w->wake = 0; w->slept = 0; w->dense = 0; w->last = now; }
    w->n++;
    w->dense = now - w->last <= TKW_DENSE ? w->dense + 1 : 1; w->last = now;
    if (w->dense < TKW_POLLS) return 0;
    if (!w->mark) w->first = now;   // the wait begins where the polling does (short of its first reads)
    w->mark = now;
    if (!w->margin) w->margin = TKW_MARGIN;
    tickwait_site *s = tkw_site(w, site);
    if (!s || !s->period) return 0;
    uint64_t due = s->end + s->period;   // (after a frame without a wait this lies in the past: the wait is polled)
    if (due <= now || due - now > s->period || due - now < w->margin + TKW_WORTH) return 0;
    w->due = due;
    return due - w->margin;
}
static inline void tkw_woke(tickwait *w, uint64_t until, uint64_t now) {
    uint64_t late = now > until ? now - until : 0;
    tickwait_site *s = tkw_site(w, w->site);
    if (s) { s->sleeps++; s->slept_ns += now > w->last ? now - w->last : 0; }
    w->slept = 1; w->dense = 0; w->wake = w->last = now;
    if (late > w->late_max) w->late_max = late;
    w->late = late > w->late ? late : w->late - w->late / 256;   // fades over some ten seconds
    uint64_t m = w->late + w->late / 4 + TKW_MARGIN / 2;
    w->margin = m < TKW_MARGIN ? TKW_MARGIN : m > TKW_MARGIN_MAX ? TKW_MARGIN_MAX : m;
}
// The site with the most waits since the last report, for the log; 0 = none
static inline tickwait_site *tkw_busiest(tickwait *w) {
    tickwait_site *b = 0;
    for (int i = 0; i < TKW_SITES; i++) if (w->s[i].waits && (!b || w->s[i].waits > b->waits)) b = &w->s[i];
    return b;
}
#endif
