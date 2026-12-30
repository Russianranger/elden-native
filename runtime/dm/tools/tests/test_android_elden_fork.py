"""This fork's additions for the AYN Thor: Console mode (EldenHandheld.java), the 120 Hz request (EvenPace.java), the even beat, the frame wait and their wiring to the game's
start, the fastest core for the main thread and the large pages. The C side's logic has unit tests of its own (dm/host/tests/t_android_er_pace.c, t_android_beat.c, t_android_tickwait.c,
t_android_er_view.c, t_android_er_tess.c, t_android_coreplace.c, t_android_rsslog.c). The JVM part is skipped without a JDK."""
import re
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[3]
J = REPO / 'android/app/src'
MAIN = J / 'main/java/dev/nxnative/android'
TEST = J / 'jvmtest/java/dev/nxnative/android'
VKA = REPO / 'dm/gfx/vk_android'


def read(p):
    return p.read_text(encoding='utf-8')


class Wiring(unittest.TestCase):
    def test_console_mode_reaches_the_game(self):
        g = read(MAIN / 'GameActivity.java')
        self.assertIn('env.addAll(EldenHandheld.env(handheld));', g)
        self.assertIn('if (EldenHandheld.index(handheld) != 0) break;', g)   # the docked picture's sizes are not sent with it
        self.assertRegex(read(MAIN / 'Prefs.java'), r'GAME_SETTINGS = \{[^}]*"er_handheld"')   # Reset to defaults clears it
        loader = read(REPO / 'dm/host/loader.c')
        self.assertIn('getenv("DM_ER_HANDHELD")', loader)
        self.assertRegex(loader, r'static void window_apply[\s\S]*?elden_handheld\(m\);')

    def test_docked_stays_as_it_was(self):
        # Every renderer change of handheld mode sits behind the operation mode
        x, d, p = read(VKA / 'vka_exec.c'), read(VKA / 'vka_draw.c'), read(VKA / 'vka_present.c')
        self.assertIn('static int er_drs_lock(void) { return vka_er_handheld() && ', x)
        self.assertIn('if (hh && sx >= 0 && sy >= 0 && !sl && VKA_ENV("DM_ER_DLSS_FULL_RECT", 1))', x)
        self.assertEqual(re.findall(r'.*er_view_note\(&vp.*', d), ['    if (vka_er_handheld() && !d->rast_discard) er_view_note(&vp, &scr);'])
        self.assertIn('if (odd_rate(fps) || (vka_er_handheld() && limit >= 0)) fps = 120;', p)   # as EvenPace.fast asks for the display's mode
        self.assertIn('if (f == 2 && !strcmp(DM_GAME_ID, "0400F5802371E000") && dm_opmode() == 0) {', read(REPO / 'dm/gfx/nvn/hle_nvn.c'))   # the DLSS input range
        self.assertNotIn('gpu_timestamps', read(REPO / 'dm/games/0400F5802371E000/game.tsv'))   # the resolution controller reads what the original app gives it

    def test_the_even_beat_is_for_a_limit_below_60(self):
        # vka_beat.h: the game's own frames under a limit below 60, with display timing; switched off, the frames go out as before and are still measured
        p, g = read(VKA / 'vka_present.c'), read(REPO / 'dm/games/0400F5802371E000/game.tsv')
        self.assertIn('int beat_want = VKA_ENV("DM_VK_BEAT", DM_GAME_PRESENT_BEAT);', p)
        self.assertIn('V.display_timing && limit > 0 && limit < 60 && !it->planned ?', p)
        self.assertIn('int dm_fps_cap_get(void), limit = it->src || g_fg_on ? -1 : dm_fps_cap_get();', p)   # no generated frame, none with frame generation on
        self.assertIn('if (beat && !g_beat.off) { want = on_beat; g_last_desired = 0; }', p)
        self.assertIn('g_beat.off = g_beat.bias = 0; vb_reset(&g_beat);', p[p.index('static int swap_create(void)'):p.index('static void window_take(void)')])   # a new swapchain has no timing of the old one's frames
        self.assertLess(p.index('pr = vk.vkQueuePresentKHR'), p.index('vb_handed(&g_beat'))
        self.assertIn('\npresent_beat\ton\n', g)

    def test_the_frame_wait_is_slept_through(self):
        # tickwait.h, asked only where a profile says the game's own limiter polls the clock: every other game's reads cost what they did
        h, t, g = read(REPO / 'dm/host/hle.c'), read(REPO / 'dm/host/hle_thread.c'), read(REPO / 'dm/games/0400F5802371E000/game.tsv')
        self.assertIn('if (dm_clock_sleep) dm_clock_poll(ret_addr, regs, g->orig);', h)
        self.assertIn('int on = (e && *e ? atoi(e) != 0 : DM_GAME_CLOCK_SLEEP) && !dm_detclock_enabled();', t)
        self.assertIn('\nclock_sleep\ton\n', g)
        others = [x.parent.name for x in (REPO / 'dm/games').glob('*/game.tsv') if x.parent.name != '0400F5802371E000' and re.search(r'^(clock_sleep|present_beat)\t', read(x), re.M)]
        self.assertEqual(others, [])

    def test_the_main_thread_has_the_fastest_core(self):
        # hle_place.c, only where a profile says the main thread carries the frame: placed before the game's first thread starts, and every thread of the game by itself as it starts
        m, t, g, n = read(REPO / 'dm/host/main.c'), read(REPO / 'dm/host/hle_thread.c'), read(REPO / 'dm/games/0400F5802371E000/game.tsv'), read(J / 'main/cpp/nxlaunch.c')
        self.assertLess(m.index('dm_place_start();'), m.index('dm_rules_start();'))
        self.assertIn('__attribute__((weak)) void dm_place_self(void) {}', t)
        self.assertRegex(t, r'dm_place_self\(\);')
        self.assertIn('\nmain_fast_core\ton\n', g)
        self.assertEqual([x.parent.name for x in (REPO / 'dm/games').glob('*/game.tsv') if x.parent.name != '0400F5802371E000' and re.search(r'^main_fast_core\t', read(x), re.M)], [])
        # the launcher's "Use fast cores" gives the fastest cores to the replay: not while the host has given them to the main thread
        self.assertIn('#pragma weak nxhost_main_fast_core', n)
        self.assertRegex(n, r'if \(nxhost_main_fast_core && nxhost_main_fast_core\(\)\) g = ')

    def test_large_pages_are_asked_for_before_the_memory_is_touched(self):
        s, h = read(REPO / 'dm/host/loader.c'), read(REPO / 'dm/host/hle_svc.c')
        self.assertIn('lp_ask(', s)
        self.assertRegex(h, r'lp_ask\([^;]*, 2\)')   # the heap only when asked for: a large page is whole from its first byte on

    def test_a_frame_is_the_submissions_own(self):
        # The game's frame number moves on while the replay is inside the frame: by it, a frame's last timestamp counted as the next frame's first (0.30.1: the scene changed size)
        x, d = read(VKA / 'vka_exec.c'), read(VKA / 'vka_draw.c')
        self.assertIn('uint64_t vka_job_frame(void) { return g_job_frame_set ? g_job_frame : g_frame; }', x)
        self.assertIn('post((pop){2, (uint32_t)vka_job_frame(), q,', x)
        self.assertIn('erv_input(vka_job_frame(), ', x)
        self.assertRegex(d, r'static void er_view_note[\s\S]{0,400}?uint64_t f = vka_job_frame\(\);')

    def test_picture_defaults(self):
        x, t, sh, d = (read(VKA / f) for f in ('vka_exec.c', 'vka_tex.c', 'vka_shader.c', 'vka_draw.c'))
        self.assertIn('int mode = VKA_ENV("DM_VK_DLSS", 3);', x)             # handheld mode too: a copy leaves the game's per-frame shift in the picture
        self.assertIn('VKA_ENV("DM_ER_RGBA8_FMTLIST", 1)', t)                # on every GPU, or a first run shows targets in the wrong format
        self.assertIn('out->tess[st - 3] = vka_tess_decl(nvn_prog_ctl(p, i));', sh)   # by the program's slot
        self.assertNotIn('nvn_prog_ctl', d)

    def test_a_cap_above_30_reaches_the_game(self):
        g = read(MAIN / 'GameActivity.java')
        self.assertIn('if (Prefs.elden60(this, id) || Prefs.chosenFpsCap(this, id) && EvenPace.above30(Prefs.paceCap(this, id))) env.add("DM_ER_TIMING=60");', g)

    def test_loader_instructions(self):
        # The words the loader writes for 720 and 540: mov w8, #(h / 2) and mov x8, #h, from the ones it expects (432 and 864)
        for h, w8, x8 in ((864, 0x52803608, 0xd2806c08), (720, 0x52802d08, 0xd2805a08), (540, 0x528021c8, 0xd2804388)):
            self.assertEqual((0x52800008 | (h // 2) << 5, 0xd2800008 | h << 5), (w8, x8))

    def test_updates_come_from_the_fork(self):
        self.assertIn('PROJECT = "Russianranger/elden-native"', read(MAIN / 'UpdateCheck.java'))
        self.assertIn('FORK_ID = "dev.eldennative.android.thor"', read(REPO.parent / 'build-standalone.py'))


@unittest.skipUnless(shutil.which('javac') and shutil.which('java'), 'no JDK')
class Jvm(unittest.TestCase):
    def test_choices(self):
        with tempfile.TemporaryDirectory(prefix='elden_') as d:
            subprocess.run(['javac', '-encoding', 'UTF-8', '-d', d] + [str(MAIN / f) for f in ('EldenHandheld.java', 'EvenPace.java', 'EldenResolution.java')]
                           + [str(TEST / f) for f in ('EldenHandheldJvmTest.java', 'EldenResolutionJvmTest.java')], check=True)
            for name in ('EldenHandheldJvmTest', 'EldenResolutionJvmTest'):
                r = subprocess.run(['java', '-ea', '-cp', d, 'dev.nxnative.android.' + name], capture_output=True, text=True)
                self.assertEqual(r.returncode, 0, r.stderr)


if __name__ == '__main__':
    unittest.main()
