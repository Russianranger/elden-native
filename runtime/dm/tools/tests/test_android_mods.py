"""Mods (android/app/.../Mods.java: the data mods' folders, the zip import fitted to the game's own files (ModFit.java, GameTree.java), the save of their own and the RomFS
overlay line) on the JVM, and the launcher wiring: the profile key, the row, the picker result, the start's overlay and save."""
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[3]
SRC = REPO / 'android/app/src/main/java/dev/nxnative/android'
TEST = REPO / 'android/app/src/jvmtest/java/dev/nxnative/android/ModsJvmTest.java'
GRADLE = REPO / 'android/app/build.gradle'


class Mods(unittest.TestCase):
    def test_wiring(self):
        self.assertIn("modsOf(g)", GRADLE.read_text(encoding='utf-8'))
        self.assertIn('p.mods = c.length > 31', (SRC / 'Profile.java').read_text(encoding='utf-8'))
        self.assertIn('ModsUi.row(a, g, options::add, again)', (SRC / 'GameSettings.java').read_text(encoding='utf-8'))
        self.assertIn('ModsUi.documentResult(this, request, data.getData())', (SRC / 'MainActivity.java').read_text(encoding='utf-8'))
        self.assertIn('Mods.addTo(env, ModsUi.overlay(this, id));', (SRC / 'GameActivity.java').read_text(encoding='utf-8'))
        for game in ('0400A3A01EE4C000', '0400F5802371E000'): self.assertIn('\nmods\t1\n', (REPO / f'dm/games/{game}/game.tsv').read_text(encoding='utf-8'))

    def test_a_start_with_a_mod_on_plays_a_save_of_its_own(self):
        a = (SRC / 'GameActivity.java').read_text(encoding='utf-8')
        # the player's save is resolved and locked first; the test app's own save folder is used as it is
        self.assertIn('File save = saveDir(files, game, saveId);\n            if (testSave == null && !ModsUi.overlay(this, id).isEmpty()) save = modSave(save, saveId);', a)
        body = a[a.index('private File modSave(File save, String id)'):]
        body = body[:body.index('\n    }\n')]
        # a copy that fails stops the start before anything of the mods' save is used, and never falls back to the player's save
        self.assertLess(body.index('State.FAILED) throw new IOException'), body.index('holdModLock(mod)'))
        self.assertEqual(body.count('return '), 1)
        self.assertIn('return mod;', body)
        self.assertIn('env.add("DM_ROMFS_FACTS=1")', a)
        self.assertIn('env.add("DM_RULES=1")', a)

    def test_the_host_reads_the_rules_the_import_keeps(self):
        self.assertIn('RULES = "rules.txt"', (SRC / 'ModFit.java').read_text(encoding='utf-8'))
        host = (REPO / 'dm/host/hle_rules.c').read_text(encoding='utf-8')
        self.assertIn('"%s/rules.txt"', host)
        self.assertIn('getenv("DM_RULES")', host)
        self.assertIn('dm_rules_start();', (REPO / 'dm/host/main.c').read_text(encoding='utf-8'))

    @unittest.skipUnless(shutil.which('javac') and shutil.which('java'), 'no JDK')
    def test_jvm(self):
        with tempfile.TemporaryDirectory(prefix='mods_') as tmp:
            subprocess.run(['javac', '-Xlint:all,-try', '-Werror', '-encoding', 'UTF-8', '-d', tmp, str(SRC / 'Mods.java'), str(SRC / 'ModFit.java'), str(SRC / 'EldenMods.java'), str(SRC / 'SaveStore.java'), str(SRC / 'SaveMigrate.java'), str(TEST)], check=True, capture_output=True, text=True)
            r = subprocess.run(['java', '-cp', tmp, 'dev.nxnative.android.ModsJvmTest'], capture_output=True, text=True)
            self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
            self.assertEqual(r.stdout.strip(), 'ok')

    @unittest.skipUnless(shutil.which('javac') and shutil.which('java'), 'no JDK')
    def test_the_games_own_file_list(self):
        """GameTree on a RomFS folder and on a .nup of the same dump (nup_pack.py)"""
        npdm = bytearray(0x100); npdm[:4] = b'META'; npdm[0x70] = 0x80; npdm[0x74] = 0x20; npdm[0x80:0x84] = b'ACI0'; npdm[0x90:0x98] = int('0400F5802371E000', 16).to_bytes(8, 'little')
        with tempfile.TemporaryDirectory(prefix='mods_tree_') as tmp:
            t = Path(tmp)
            (t / 'dump/base/exefs').mkdir(parents=True); (t / 'dump/base/exefs/main').write_bytes(b'NSO0' + bytes(0x200)); (t / 'dump/base/exefs/main.npdm').write_bytes(bytes(npdm))
            (t / 'dump/base/romfs/msg/engus').mkdir(parents=True); (t / 'dump/base/romfs/msg/engus/item.msgbnd.dcx').write_bytes(b'DCX'); (t / 'dump/base/romfs/regulation.bin').write_bytes(b'x')
            subprocess.run([sys.executable, '-I', str(REPO / 'dm/tools/nup_pack.py'), str(t / 'dump'), str(t / 'game.nup'), '--raw'], check=True, capture_output=True, text=True)
            (t / 'BuildConfig.java').write_text('package dev.nxnative.android;\npublic final class BuildConfig { public static final String NX_PROFILES = "", NX_DMSH_VK_CHAIN = "", NX_DMSH_VK_ABI = "", '
                                                'NX_DMSH_VK_ABI_COMPAT = "", NX_DMSH_VK_ABI_SAME = ""; }\n')
            srcs = [SRC / f'{n}.java' for n in ('GameTree', 'ModFit', 'BuildCheck', 'DumpLayout', 'RomfsCheck', 'GameList', 'Frontend', 'Nup', 'Nsp', 'Zstd', 'Pack', 'Profile', 'ShaderLibs', 'Words')] + [TEST.with_name('GameTreeJvmTest.java'), t / 'BuildConfig.java']
            c = subprocess.run(['javac', '-encoding', 'UTF-8', '-d', tmp, *map(str, srcs)], capture_output=True, text=True)
            self.assertEqual(c.returncode, 0, c.stderr[-3000:])
            r = subprocess.run(['java', '-cp', tmp, 'dev.nxnative.android.GameTreeJvmTest', str(t / 'dump/base/romfs'), str(t / 'game.nup') + ':base/romfs'], capture_output=True, text=True)
            self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
            self.assertEqual(r.stdout.strip(), 'ok')


if __name__ == '__main__':
    unittest.main()
