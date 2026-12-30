"""The rule files of our own in dm/games/<title ID>/rules/<name>/rules.txt: each line is one the host can follow (dm/host/rules.h reads them here), and none holds more than one form
of a thing: a table, a row, a field, a number."""
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parents[3]
FILES = sorted((REPO / 'dm/games').glob('*/rules/*/rules.txt'))
READ = r'''
#include "rules.h"
static void say(void *c, const char *t) { (void)c; puts(t); }
int main(int argc, char **argv) {
    static char text[RU_FILE]; static ru_op op[RU_OPS]; static ru_ask ask[RU_ASKS]; static ru_turn turn[RU_TURNS]; static ru_text texts[RU_TEXTS]; static char words[RU_WORDS];
    ru_set s = {.op = op, .ask = ask, .turn = turn, .text = texts, .words = words, .say = say}; int bad = 0, effect = ru_table_at("SpEffectParam", 13);
    for (int i = 1; i < argc; i++) {
        FILE *f = fopen(argv[i], "rb"); size_t n = f ? fread(text, 1, sizeof text, f) : 0; if (f) fclose(f);
        if (!ru_parse(&s, text, n) || s.bad || n == sizeof text || !s.name[0]) { printf("%s\n", argv[i]); bad = 1; }
        for (int a = 0; a < s.n; a++) for (int b = a + 1; b < s.n; b++)
            if (s.op[a].what == RU_SET && s.op[b].what == RU_SET && s.op[a].f == s.op[b].f && s.op[a].all == s.op[b].all && s.op[a].row == s.op[b].row && s.op[a].turn == s.op[b].turn) { printf("%s: lines %d and %d set the same value\n", argv[i], s.op[a].line, s.op[b].line); bad = 1; }
        for (int a = 0; a < s.n; a++) if (!s.op[a].all && ru_tables[s.op[a].table].has >= 0 && s.op[a].row < 0) bad = 1;
        for (int d = 0; d < s.ndeed; d++) {   // an effect a deed waits for is made in the same file, and asks for the same group in the game's own way
            int made = 0, asks = s.deed[d].what != RU_CALL; for (int a = 0; a < s.n; a++) if (s.op[a].table == effect && s.op[a].row == s.deed[d].effect) { made = 1; if (s.op[a].f && !strcmp(s.op[a].f->name, "cycleOccurrenceSpEffectId")) asks |= s.op[a].v == s.deed[d].to; }
            if (!made || !asks) { printf("%s: line %d waits for an effect that is not made here, or calls another group\n", argv[i], s.deed[d].line); bad = 1; }
        }
    }
    return bad;
}
'''


class RuleFiles(unittest.TestCase):
    def test_there_are_some(self):
        self.assertTrue(FILES)
        for f in FILES: self.assertIn('\nmods\t1\n', (f.parents[2] / 'game.tsv').read_text(encoding='utf-8'), f)

    @unittest.skipUnless(shutil.which('clang') or shutil.which('cc'), 'no C compiler')
    def test_every_line_can_be_followed(self):
        with tempfile.TemporaryDirectory(prefix='rules_') as tmp:
            (Path(tmp) / 'read.c').write_text(READ)
            subprocess.run([shutil.which('clang') or 'cc', '-O1', '-w', '-I', str(REPO / 'dm/host'), '-o', f'{tmp}/read', f'{tmp}/read.c', '-lm'], check=True)
            r = subprocess.run([f'{tmp}/read', *map(str, FILES)], capture_output=True, text=True)
            self.assertEqual(r.returncode, 0, r.stdout)
            self.assertEqual(r.stdout, '')


if __name__ == '__main__':
    unittest.main()
