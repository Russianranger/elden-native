"""dm/tools/rules_digest.py: what a run with a rules file did, from a made-up log and a made-up file."""
import sys
import tempfile
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(REPO / 'dm/tools'))
import rules_digest as D  # noqa: E402

RULES = """rules 1
name = Dead
[summons]
call 10 = 215000
[Magic 1]                    # The first, was another
refId1 = 10
[Magic 2]                    # Second
copy = 1
refCategory1 = 1
refId1 = 77
[Magic 3]
refId1 = 30
[Bullet 77]
spEffectIDForShooter = 20
[Text EquipParamGoods 1]
name = Many Dead             # what the player reads
"""
LOG = """[nxlaunch] build Test 1.0 · abc · signer 97de
[dm] rules: Dead: 12 values changed
[dm] [RED] rules: Other: 3 values changed, not every line of it could be followed (above)
[dm] rules: 40.1 s after the start the game has unpacked its tables again: 12 values changed once more, 0.10 s after it was seen
[dm] rules: the called ones: the game has 80 places for them
[dm] rules: effects 50.0 s: +10 +20 +999
[dm] [vk] pace up to frame 100 (5.0 s): interval 1 100 %; 30.0 fps; GPU busy p50/p90 20.0/21.0 ms, recording start
[dm] [vk] pace cost up to frame 100, a frame: recording 4.1 ms; the game's main thread on a core 19.5 ms (now core 7), waited for a core 0.1 ms
[dm] rules: 50.1 s: 10 on the player: group 215000, 2 of them at level 3 (0 of it were out, 0 others): the game's own way first
[dm] rules: 52.7 s: the game has not taken the call (waiting -1, last -1, stone in reach 0)
[dm] rules: 53.0 s: 500 has come, HP 90 of 90, team 47, 2 m away, with 7
[dm] rules: 53.1 s: 500 has come, HP 90 of 90, team 47, 4 m away
[dm] rules: 53.1 s: group 215000: 2 of 2 have come, asked for directly, 3.0 s after the spell; 2 are out
[dm] [vk] pace up to frame 200 (5.0 s): interval 1 100 %; 24.0 fps; GPU busy p50/p90 22.0/23.0 ms, recording start
[dm] [vk] pace cost up to frame 200, a frame: recording 4.1 ms; the game's main thread on a core 31.0 ms (now core 7), waited for a core 0.1 ms
[dm] rules: work, none out: the main thread was on a core for 12.0 of 20.0 s, 20.0 ms for each of 600 frames; 3000 looks: 90 % in the game's main, 1 % in its other modules, 5 % in this app
[dm] rules: work:  10.0 % itself,  50.0 % with what it calls: main+0x1000; most at +0x10 (300); called from main+0x9000 (300)
[dm] rules: work, 9 out: the main thread was on a core for 15.0 of 20.0 s, 25.0 ms for each of 600 frames; 3750 looks: 90 % in the game's main, 1 % in its other modules, 5 % in this app
[dm] rules: work:  12.0 % itself,  60.0 % with what it calls: main+0x1000; most at +0x10 (450)
[dm] rules: 60.0 s: 500 is gone after 7 s
[dm] rules: 61.0 s: 20 on the player: one of them falls
[dm] rules: 62.0 s: 0 are out now
[dm] rules: 63.0 s: 900 has died, team 6, AI 900, hit last by the player or one of the called
"""


class Digest(unittest.TestCase):
    def setUp(self):
        with tempfile.TemporaryDirectory(prefix='rules_') as tmp:
            f = Path(tmp) / 'rules.txt'
            f.write_text(RULES, encoding='utf-8')
            self.names = D.names([f], {'Dead'})
            self.others = D.names([f], {'Another'})
        self.d = D.digest(LOG.splitlines(), self.names)

    def test_names(self):
        self.assertEqual(self.names, {10: 'Many Dead', 20: 'Second', 30: 'spell 3'})
        self.assertEqual(self.others, {})

    def test_what_happened(self):
        d = self.d
        self.assertEqual(d['rules'], [('Dead', 12, False), ('Other', 3, True)])
        self.assertEqual((d['again'], d['build'], d['most'], d['falls'], d['died']), ([(40.1, 12)], 'Test 1.0 · abc', 2, [1, 0], [1, 0]))
        c = d['casts'][0]
        self.assertEqual((len(d['casts']), c['name'], c['level'], c['n'], c['want'], c['after'], c['way']), (1, 'Many Dead', 3, 2, 2, 3.0, 'asked for directly'))
        self.assertEqual(d['other'], {20: 1})
        self.assertEqual(d['came'][500], {'n': 2, 'hp': 90, 'team': 47, 'far': [2, 4]})
        self.assertEqual(d['frames'], {'none': [[30.0, 20.0, 19.5]], '1 to 4': [[24.0, 22.0, 31.0]]})

    def test_the_text(self):
        t = '\n'.join(D.show(self.d, self.names))
        for w in ('Dead: 12 values changed\n', 'Other: 3 values changed, NOT EVERY LINE', 'RED: Other', 'Many Dead (level 3): 2 of 2 came after 3.0 s', 'Second: its effect came once', 'trouble at 52.7 s', '1 to 4', 'main thread 31.0 ms', 'core 7 (2)', 'The main thread, 9 out: 25.0 ms a frame', 'main+0x1000 3.00',
                  '9 out, beside none out: +5.0 ms a frame', 'main+0x1000 +5.00'):
            self.assertIn(w, t)

    def test_nothing_to_tell(self):
        with tempfile.TemporaryDirectory(prefix='rules_') as tmp:
            f = Path(tmp) / 'a.log'
            f.write_text('[dm] hello\n', encoding='utf-8')
            self.assertEqual(D.main([str(f)]), 2)
            self.assertEqual(D.main([str(f) + 'x']), 2)


if __name__ == '__main__':
    unittest.main()
