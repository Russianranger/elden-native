# Rules of our own for a game (`rules.txt`)

A mod can change how a game plays without replacing one of its files: a `rules.txt` names values in the game's own rule tables ("params": spells, effects, spirits, shops, characters) and what they become. The host finds the tables in the game's memory once the game has unpacked them, and writes the new values there. The dump is not opened for it, nothing of it is changed or kept, and a start without the mod is the game as it is.

A file can also ask the running game questions, answered in the log, and try one change after another to measure what each costs. Both are for the one who works on the rules.

Code: `dm/host/hle_rules.c` (the search and the thread beside the game), `hle_rules_look.c` (the answers that need a look at the running game), `rules.h` (the file, the changes, FP over time), `param_tables.h` (the tables), `code_find.h` (functions and calls in the game's code). Tests: `t_param_tables`, `t_rules`, `t_code_find`, on tables and code made up in the test. Only for a game whose profile has the `mods` key; its launcher start sets `DM_RULES=1`. Android; the parts without a device also on Linux.

## The file

At the top of the mod's folder (a `.zip` with only this file is a mod; importing another version of it, with the same `name`, replaces it). Plain text; what follows `#` on a line is a note.

```
rules 1                      # the form of this file: always the first line
name = First steps           # shown in the log, and what tells a newer version of the same mod

[player]                     # what the host does for the player
fp_regen = 1                 # FP that comes back: percent of the whole bar a second (0 to 100)
fp_regen_wait = 1.5          # none for this many seconds after FP was spent

[Magic 5030]                 # a table and the ID of a row
copy = 5000                  # the whole of another row over this one; the lines below then change it
mp = 15                      # a field of that row = its new value
refCategory1 = 2

[BuddyStoneParam *]          # every row of a table
activateRange = 65535

[LoadBalancerNewDrawDistScaleParam *]
DrawDist_ScaleBegin *= 0.8   # the game's own value times this one
```

Tables and fields have the names the game's own definitions give them, as the community's tools show them. The tables known here are in `ru_tables`, the fields in `ru_fields` (`rules.h`); a field is added there with its place in the row. Some tables the game has once for each console it was made for: such a name means all of its copies. Values are numbers, a flag is 0 or 1. A line that cannot be followed is left out and named in the log with its number; the others count. Where two mods change the same value, the first by name wins, as with files.

## Asking the log

The answers are taken before any change, unless the line says otherwise. They change nothing.

| Line | Answer |
|---|---|
| `show tables` (before the first `[ ]`, as the next four) | every rule table of the game: type, rows, bytes a row |
| `show quality` | what the game's own picture settings mean, level by level |
| `show code 0x1834a58` | the function around this place of `main` |
| `show calls 373` | where the game's code hands this number to a call or compares with it |
| `show memory 0x4623660 0x190 0x20 : 64` | bytes of the game's memory, from a place of `main` along pointers: once the player is there, and each time FP is spent |
| `show effects` (under `[player]`) | the effects on the player, as they come and go |
| `show` (under `[Magic 5030]`) | the row's known fields, zeros left out |
| `show` (under `[BuddyStoneParam *]`) | the three most frequent values of each known field; of a short table every row |
| `show stateInfo = 373` (under `[SpEffectParam *]`) | which rows have this value |
| `show readers` (under a row or `*`) | which places in the game's code read it, and what called them, while the game runs |
| `show pointers` | where the game keeps the table's address |

**A log with `show code`, `show calls`, `show readers` or `show memory` holds pieces of the player's own copy of the game.** It is for the one who works on the rules. It must not be posted in public, and nothing of it belongs in this repository.

## Turns: what does a change cost?

```
turns 8 40                   # seconds each, and how many the player is in the world before the first
turn = Shadows low           # the lines below belong to this turn, up to the next one
quality shadows = 1          # one of the game's picture settings, 0 (lowest) to 4
turn = Nearer shadows
[LoadBalancerNewDrawDistScaleParam *]
ShadwDrawDist_ScaleBegin *= 0.5
turn = Another chunk size
switch DM_VK_CHUNK = 128     # a renderer switch that can change while the game runs (DM_VK_..., DM_ER_...)
```

Each turn is on for its time, then the game's own settings for as long. The log has a line for every part (frame rate, GPU, draws, recording, main thread), times one frame of each part pass by pass (`DM_VK_GPUPROF`; every step of it in the first and the last), and ends with a list of each turn beside the parts before and after it. It says something only while the picture stays the same, so the player stands still. The first three tenths of each part do not count. [measure-picture](../../dm/games/0400F5802371E000/rules/measure-picture/rules.txt) is such a file; after its last turn everything is as it was.

## How it works

- **Search.** Every second from the start until all tables the rules name are there and two looks agree: the pages the game has written (`mincore`) in its private memory are read through the kernel's copy, and each 16-byte step is tested for a table's header. Nearly all memory fails the first comparison, so a gigabyte takes a fraction of a second on a big core. Without rules there is one look, half a minute in, for the log.
- **What counts as a table.** The header's fixed zeros, row entries whose data follows on without a gap, IDs that rise, a type name in capitals, the row length the fields were written for, and the sorted list behind the table that the game's own look-ups use. A table that fails any of it is not touched. A table without that list is used only after a minute and only if it is the one of its type.
- **Writing.** Only the bytes of a named field, in memory.
- **The game unpacks its tables again**, for one when a save is loaded. It holds each table's address in an object of its own; that place is found once and looked at ten times a second, so the rules are in the new tables about a tenth of a second after the game has them. Of two tables of a type only the one that is held so counts. Where the place is not found, a few of the changed values are checked instead, and the tables are looked for again.
- **The player.** FP is added where the built-in cheats have the player's numbers (`k_player`, by main build), ten times a second, only while the character lives and never over the bar. A point is added with a compare-and-swap, so FP the game takes in the same moment is not given back.
- **Readers.** The pages that lie wholly inside the rows asked about lose their access for a moment. The first instruction that reads there faults, is noted with the calls that led to it, and goes on with the page open again; it is shut again 50 times a second at first and after FP was spent, else four times. Pages are only shut while the game still holds that very table, never in memory for the graphics, and a file the host reads into them opens them first.
- **Effects.** An active effect is a small object in a chain, with the address of its row in the table. The chain is found from the player's object by those addresses, whatever its place there is.

## Limits

- Values only, for now. New rows (a spell beside the others instead of in the place of one) are prepared in `param_tables.h` (`pt_grow`) and tested on made-up tables; the host does not use it yet. Until then a rule can `copy` over a row the game leaves unused.
- Names and descriptions are the game's: texts are not part of these tables.
- Rules may put items and flags into a save that the game would not have there, so a start with a mod on plays the mods' own save (`GameActivity.modSave`).
- Play offline.
