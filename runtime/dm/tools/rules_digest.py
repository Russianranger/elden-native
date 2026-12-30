#!/usr/bin/env python3
"""What a run with a rules file (docs/reference/rules.md) did, from its log: whether the rules reached the game, what each spell brought and how long it stayed, who fell and who rose, and what
the called ones cost in frames.

    python3 dm/tools/rules_digest.py <run.log | .zip | -> [--rules FILE ...] [--json]

--rules: the files whose spells give the effects their names; without it the ones in dm/games/*/rules. Prints counts, times and IDs, and none of the pieces of the game's code such a log can hold.
Exit code: 0, 2 when the input cannot be read or no rules ran in it."""
import argparse
import io
import json
import re
import sys
import zipfile
from pathlib import Path
from typing import Any, Iterable, Optional

REPO = Path(__file__).resolve().parents[2]
BANDS = ((0, 0, 'none'), (1, 4, '1 to 4'), (5, 9, '5 to 9'), (10, 14, '10 to 14'), (15, 999, '15 or more'))   # how many are out, for the frame rate

NUM = r'(-?[\d.]+)'
CAST = re.compile(rf'rules: {NUM} s: (\d+) on the player: group (\d+), (\d+) of them(?: at level (\d+))? \((\d+) of it were out, (\d+) others\): (.*)')
CAME = re.compile(rf'rules: {NUM} s: group (\d+): (\d+) of (\d+) have come(.*), {NUM} s after the spell; (\d+) are out')
ONE = re.compile(rf'rules: {NUM} s: (\d+) has come, HP (\d+) of (\d+), team (\d+), (-?\d+) m away')
NOW = re.compile(rf'rules: {NUM} s: (\d+) are out now')
GONE = re.compile(rf'rules: {NUM} s: (\d+) is gone after (\d+) s(, as it was to)?')
DIED = re.compile(rf'rules: {NUM} s: (\d+) has died, team (-?\d+), AI (-?\d+), hit last by (.*)')
FALL = re.compile(rf'rules: {NUM} s: (\d+) on the player: (one of them falls|none that could fall)')
SHARE = re.compile(rf'rules: {NUM} s: the player has lost (\d+) HP, the (\d+) who are out (\d+)')
EFFECTS = re.compile(rf'rules: effects {NUM} s:(.*)')
TROUBLE = re.compile(rf'rules: {NUM} s: (the game has not taken the call.*|the call for .*|another call waits there.*|the call cannot be written.*|they were gone again at once.*|nothing has taken the last HP.*|\d+ of \d+: the others are still.*)')
CHANGED = re.compile(r'rules: (.+?): (\d+) values? changed(?! once more)(, not every line)?')
AGAIN = re.compile(rf'rules: (?:{NUM} s after the start )?the game has (.*?): (\d+) values? changed once more')
PACE = re.compile(rf'pace up to frame \d+ \({NUM} s\): .*?; {NUM} fps; GPU busy p50/p90 {NUM}/{NUM} ms')
WORK = re.compile(rf'rules: work, (.+?): the main thread was on a core for {NUM} of {NUM} s, {NUM} ms for each of (\d+) frames; (\d+) looks')
SHARES = re.compile(rf'rules: work: +{NUM} % itself, +{NUM} % with what it calls: (\S+?)(?:; |$)')
MAIN = re.compile(rf"pace cost up to frame \d+.*?the game's main thread on a core {NUM} ms(?: \(now core (-?\d+)\))?")


def names(files: Iterable[Path], ran: set[str]) -> dict[int, str]:
    """The effect a spell puts on the caster -> what the player reads as the spell's name, by the files' own lines. ran: the names of the files that count, none: all."""
    out: dict[int, str] = {}
    for f in files:
        called = re.search(r'^name = ([^#\n]*)', f.read_text(encoding='utf-8'), re.M)
        if ran and (not called or called[1].strip() not in ran):
            continue
        ref: dict[int, int] = {}
        kind: dict[int, int] = {}
        shooter: dict[int, int] = {}
        text: dict[int, str] = {}
        note: dict[int, str] = {}
        table, row = '', 0
        for line in f.read_text(encoding='utf-8').splitlines():
            head = re.match(r'\[(Text \w+|\w+) (\d+)\]\s*(?:#\s*(.*))?', line)
            if head:
                table, row = head[1], int(head[2])
                if table == 'Magic' and head[3]:
                    note[row] = re.split(r'[,:(]| was ', head[3])[0].strip()
                continue
            v = re.match(r'(\w+)\s*=\s*([^#]*)', line)
            if not v:
                continue
            if table == 'Magic' and v[1] == 'refId1':
                ref[row] = int(v[2])
            if table == 'Magic' and v[1] == 'refCategory1':
                kind[row] = int(v[2])
            if table == 'Bullet' and v[1] == 'spEffectIDForShooter':
                shooter[row] = int(v[2])
            if table == 'Text EquipParamGoods' and v[1] == 'name':
                text[row] = v[2].strip()
        for spell, at in ref.items():
            effect = shooter.get(at, 0) if kind.get(spell) == 1 else at
            if effect > 0:
                out.setdefault(effect, text.get(spell) or note.get(spell) or f'spell {spell}')
    return out


def digest(lines: Iterable[str], spell: dict[int, str]) -> dict[str, Any]:
    d: dict[str, Any] = {'build': '', 'rules': [], 'again': [], 'red': [], 'found': [], 'texts': '', 'casts': [], 'other': {}, 'came': {}, 'stay': {}, 'died': [0, 0], 'rose': '', 'falls': [0, 0], 'share': [0, 0, 0], 'trouble': [], 'frames': {}, 'most': 0, 'main_core': {}, 'fp': [0, 0], 'work': []}
    out = 0
    window: Optional[list[float]] = None
    for raw in lines:
        line = raw.rstrip('\n')
        if not d['build'] and (m := re.search(r'\[nxlaunch\] build (.*)', line)):
            d['build'] = m[1].split(' · signer')[0]
        if m := PACE.search(line):
            window = [float(m[2]), float(m[3]), 0.0]
            d['frames'].setdefault(next(n for lo, hi, n in BANDS if lo <= out <= hi), []).append(window)
            continue
        if (m := MAIN.search(line)) and window:
            window[2] = float(m[1])
            if m[2] is not None:
                d['main_core'][m[2]] = d['main_core'].get(m[2], 0) + 1
            window = None
            continue
        if 'rules: ' not in line:
            continue
        if m := WORK.search(line):
            d['work'].append({'when': m[1], 'ran': float(m[2]), 'took': float(m[3]), 'ms': float(m[4]), 'frames': int(m[5]), 'looks': int(m[6]), 'fn': {}})
            continue
        if (m := SHARES.search(line)) and d['work']:
            d['work'][-1]['fn'][m[3]] = (float(m[1]), float(m[2]))
            continue
        if '[RED] rules: ' in line:
            d['red'].append(line.split('[RED] rules: ', 1)[1])
        if m := CAST.search(line):
            effect = int(m[2])
            d['casts'].append({'t': float(m[1]), 'effect': effect, 'name': spell.get(effect, f'effect {effect}'), 'group': int(m[3]), 'want': int(m[4]), 'level': int(m[5] or 0), 'again': int(m[6]), 'others': int(m[7]), 'how': m[8], 'n': None})
        elif m := CAME.search(line):
            c = next((c for c in reversed(d['casts']) if c['group'] == int(m[2]) and c['n'] is None), None)
            out = int(m[7])
            if c:
                c.update(n=int(m[3]), way=m[5].strip(' ,'), after=float(m[6]), out=out)
        elif m := ONE.search(line):
            r = d['came'].setdefault(int(m[2]), {'n': 0, 'hp': int(m[4]), 'team': int(m[5]), 'far': []})
            r['n'] += 1
            r['far'].append(int(m[6]))
            out += 1
        elif m := NOW.search(line):
            out = int(m[2])
        elif m := GONE.search(line):
            d['stay'].setdefault(int(m[2]), []).append((int(m[3]), bool(m[4])))
            out = max(0, out - 1)
        elif m := DIED.search(line):
            d['died'][0 if 'player' in m[5] else 1] += 1
        elif m := FALL.search(line):
            d['falls'][0 if m[3].startswith('one') else 1] += 1
        elif m := SHARE.search(line):
            d['share'] = [d['share'][0] + 1, d['share'][1] + int(m[2]), d['share'][2] + int(m[4])]
        elif m := TROUBLE.search(line):
            d['trouble'].append(f'{m[1]} s: {m[2]}')
        elif m := EFFECTS.search(line):
            asked = {c['effect'] for c in d['casts']}
            for e in re.findall(r'\+(\d+)', m[2]):
                if int(e) in spell and int(e) not in asked:
                    d['other'][int(e)] = d['other'].get(int(e), 0) + 1
        elif m := AGAIN.search(line):
            d['again'].append((float(m[1] or 0), int(m[3])))
        elif m := CHANGED.search(line):
            d['rules'].append((m[1], int(m[2]), bool(m[3])))
        elif 'rules: the called ones: ' in line:
            d['found'].append(line.split('the called ones: ', 1)[1])
        elif 'the called ones come at level' in line:
            d['found'].append(line.split('rules: ', 1)[1])
        elif re.search(r'rules: texts: \d+ of \d+ are ours', line):
            d['texts'] = line.split('rules: texts: ', 1)[1]
        elif m := re.search(r'rules: the one that can rise now is (\d+)', line):
            d['rose'] = m[1]
        elif re.search(r' FP spent, ', line):
            d['fp'][0] += 1
        elif m := re.search(r'rules: (\d+) FP came back in', line):
            d['fp'][1] += int(m[1])
        d['most'] = max(d['most'], out)
    for e in list(d['other']):   # (an effect that was asked for later on in the log is one of the casts)
        if any(c['effect'] == e for c in d['casts']):
            del d['other'][e]
    return d


def show(d: dict[str, Any], spell: dict[int, str]) -> list[str]:
    o: list[str] = [d['build']] if d['build'] else []
    for name, n, bad in d['rules']:
        o.append(f'{name}: {n} values changed' + (', NOT EVERY LINE' if bad else ''))
    if d['again']:
        n, last = len(d['again']), d['again'][-1][0]
        o.append(f"put back in {'once' if n == 1 else f'{n} times'}" + (f', last {last:.0f} s after the start' if last else ''))
    if d['texts']:
        o.append('texts: ' + d['texts'])
    o += [f'RED: {r}' for r in dict.fromkeys(d['red'])]
    has = [w for w, k in (('effects', 'effects can be read'), ('places', 'places for them'), ('what calls them', 'its waiting call at'), ('every character', 'list of every character'), ('attributes', 'attributes are found')) if any(k in f for f in d['found'])]
    if d['found']:
        o.append('found: ' + (', '.join(has) or 'nothing') + ''.join(f'; {f}' for f in d['found'] if 'come at level' in f)[-120:])
    o.append('')
    o.append('Spells')
    if not d['casts'] and not d['other']:
        o.append('  none of ours has reached the player')
    for c in d['casts']:
        got = 'no word on how it ended' if c['n'] is None else f"{c['n']} of {c['want']} came" + (f" after {c['after']:.1f} s ({c['way'] or 'no way named'}), {c['out']} out then" if c['n'] else f" in {c['after']:.1f} s")
        o.append(f"  {c['t']:7.1f} s  {c['name']}{' again' if c['again'] else ''} (level {c['level']}): {got}")
    for e, n in d['other'].items():
        o.append(f"  {spell[e]}: its effect came {'once' if n == 1 else f'{n} times'}")
    if d['falls'] != [0, 0]:
        o.append(f"  the sacrifice: {d['falls'][0]} fell, {d['falls'][1]} times there was none that could")
    for t in d['trouble'][:20]:
        o.append(f'  trouble at {t}')
    if d['came']:
        o.append('')
        o.append('Who came')
    for r, c in d['came'].items():
        s = sorted(x for x, _ in d['stay'].get(r, []))
        stay = f'; {len(s)} gone, half of them within {s[len(s) // 2]} s, {sum(1 for _, meant in d["stay"][r] if meant)} let fall' if s else '; none gone'
        o.append(f"  {r}: {c['n']}, HP {c['hp']}, team {c['team']}, {min(c['far'])} to {max(c['far'])} m away{stay}")
    if any(d['died']):
        o.append(f"  enemies: {d['died'][0]} died by the player or the called ones, {d['died'][1]} otherwise" + (f"; the last that can rise: {d['rose']}" if d['rose'] else ''))
    if d['share'][0]:
        o.append(f"  the jewel: {d['share'][0]} blow{'s' if d['share'][0] > 1 else ''}, the player lost {d['share'][1]} HP, the others {d['share'][2]}")
    o.append(f"  most at one time: {d['most']}")
    o.append('')
    o.append('Frames, by how many were out')
    for _, _, name in BANDS:
        w = d['frames'].get(name)
        if w:
            f, g, m = (sorted(x[i] for x in w if x[i]) for i in range(3))
            o.append(f'  {name:10}  {f[len(f) // 2]:5.1f} fps (lowest {f[0]:.1f})  ' + (f'main thread {m[len(m) // 2]:4.1f} ms  ' if m else '') + f'GPU {g[len(g) // 2]:4.1f} ms  {len(w)} times 5 s' if f and g else f'  {name:10}  {len(w)} times 5 s without a picture')
    if not d['frames']:
        o.append('  no such lines in this log')
    if d['main_core']:
        o.append('  the main thread was on ' + ', '.join(f'core {k} ({n})' for k, n in sorted(d['main_core'].items(), key=lambda x: -x[1])))
    o.append(f"FP: spent {d['fp'][0]} times that the log names, {d['fp'][1]} came back")
    return o + work(d['work'])


def work(looks: list[dict[str, Any]], many: int = 14) -> list[str]:
    """Where the main thread's time went: milliseconds of a frame for each function, and with two such looks, the functions that take more in the second one."""
    o: list[str] = []
    for w in looks:
        o += ['', f"The main thread, {w['when']}: {w['ms']:.1f} ms a frame ({w['ran']:.1f} of {w['took']:.1f} s on a core, {w['looks']} looks)"]
        for by, name in ((0, 'in the function itself'), (1, 'with what it calls')):
            o.append(f'  {name}: ' + ', '.join(f"{f} {v[by] * w['ms'] / 100:.2f}" for f, v in sorted(w['fn'].items(), key=lambda x: -x[1][by])[:many]))
    if len(looks) == 2:
        a, b = looks
        more = {f: v[1] * b['ms'] / 100 - a['fn'].get(f, (0, 0))[1] * a['ms'] / 100 for f, v in b['fn'].items()}
        o += ['', f"More of it, {b['when']} than {a['when']}: {b['ms'] - a['ms']:+.1f} ms a frame", '  with what it calls: ' + ', '.join(f'{f} {v:+.2f}' for f, v in sorted(more.items(), key=lambda x: -x[1])[:many])]
    return o


def read(path: str) -> Iterable[str]:
    if path == '-':
        return io.TextIOWrapper(sys.stdin.buffer, encoding='utf-8', errors='replace')
    if path.endswith('.zip'):
        with zipfile.ZipFile(path) as z:
            logs = sorted((i for i in z.infolist() if i.filename.endswith(('.log', '.txt'))), key=lambda i: i.file_size)
            return z.read(logs[-1]).decode('utf-8', 'replace').splitlines() if logs else []
    return Path(path).read_text(encoding='utf-8', errors='replace').splitlines()


def main(argv: Optional[list[str]] = None) -> int:
    p = argparse.ArgumentParser(description=(__doc__ or '').split('\n', maxsplit=1)[0])
    p.add_argument('log')
    p.add_argument('--rules', nargs='*', type=Path)
    p.add_argument('--json', action='store_true')
    a = p.parse_args(argv)
    try:
        lines = list(read(a.log))
        ran = {m[1] for m in map(CHANGED.search, lines) if m}
        spell = names(a.rules, set()) if a.rules is not None else names(sorted((REPO / 'dm/games').glob('*/rules/*/rules.txt')), ran)
        d = digest(lines, spell)
    except (OSError, zipfile.BadZipFile) as e:
        print(f'cannot be read: {e}', file=sys.stderr)
        return 2
    if a.json:
        print(json.dumps(d, indent=1))
    elif not d['rules'] and not d['red']:
        print('no rules ran in this log', file=sys.stderr)
        return 2
    else:
        print('\n'.join(show(d, spell)))
    return 0


if __name__ == '__main__':
    sys.exit(main())
