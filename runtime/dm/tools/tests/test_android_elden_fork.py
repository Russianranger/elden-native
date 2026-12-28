"""This fork's additions for the AYN Thor: Console mode (EldenHandheld.java), the 120 Hz request for a 40 fps limit (EvenPace.java) and their wiring to the game's start.
The C side's logic has unit tests of its own (dm/host/tests/t_android_er_pace.c, t_android_er_view.c). The JVM part is skipped without a JDK."""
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
        self.assertIn('VKA_ENV("DM_VK_DLSS", hh ? 1 : 3)', x)
        self.assertEqual(re.findall(r'.*er_view_note\(&vp.*', d), ['    if (vka_er_handheld() && !d->rast_discard) er_view_note(&vp, &scr);'])
        self.assertIn('(vka_er_handheld() && (!limit || limit == 60))', p)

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
