# Rules of our own for a game (`rules.txt`)

A mod can change how a game plays without replacing one of its files: a `rules.txt` names values in the game's own rule tables ("params": spells, effects, spirits, shops, characters) and what they become. The host finds the tables in the game's memory once the game has unpacked them, and writes the new values there. The dump is not opened for it, nothing of it is changed or kept, and a start without the mod is the game as it is.

Code: `dm/host/hle_rules.c` (the search and the thread beside the game), `rules.h` (the file, the changes, FP over time), `param_tables.h` (the tables). Tests: `t_param_tables`, `t_rules`, on tables made up in the test. Only for a game whose profile has the `mods` key; its launcher start sets `DM_RULES=1`. Android and Linux.

## The file

At the top of the mod's folder (a `.zip` with only this file is a mod). Plain text; what follows `#` on a line is a note.

```
rules 1                      # the form of this file: always the first line
name = First steps           # shown in the log

[player]                     # what the host does for the player
fp_regen = 1                 # FP that comes back: percent of the whole bar a second (0 to 100)
fp_regen_wait = 1.5          # none for this many seconds after FP was spent

[Magic 5030]                 # a table and the ID of a row
mp = 15                      # a field of that row = its new value
refCategory1 = 2

[BuddyStoneParam *]          # every row of a table
activateRange = 65535
```

Tables and fields have the names the game's own definitions give them, as the community's tools show them. Known here so far: `Magic`, `SpEffectParam`, `BuddyParam`, `BuddyStoneParam`, `GameSystemCommonParam`, `EquipParamWeapon`, `NpcParam` and `ShopLineupParam`, each with the fields in `ru_fields` (`rules.h`); a field is added there with its place in the row. Values are numbers, a flag is 0 or 1. A line that cannot be followed is left out and named in the log with its number; the others count. Where two mods change the same value, the first by name wins, as with files.

A mod can also ask what the game has; the answers are in the log, taken before any change:

| Line | Answer |
|---|---|
| `show tables` (before the first `[ ]`) | every rule table of the game: type, rows, bytes a row |
| `show` (under `[Magic 5030]`) | the row's known fields, zeros left out |
| `show` (under `[BuddyStoneParam *]`) | the three most frequent values of each known field |
| `show stateInfo = 373` (under `[SpEffectParam *]`) | which rows have this value |
| `show pointers` | where the game keeps the table's address (needed before a table can get new rows) |

## How it works

- **Search.** Every 2 s from the start until all known tables are there: the pages the game has written (`mincore`) in its private memory are read through the kernel's copy, and each 16-byte step is tested for a table's header. Nearly all memory fails the first comparison, so a gigabyte takes a fraction of a second on a big core. Without rules there is one look, half a minute in, for the log.
- **What counts as a table.** The header's fixed zeros, row entries whose data follows on without a gap, IDs that rise, a type name in capitals, the row length the fields were written for, and the sorted list behind the table that the game's own look-ups use. A table that fails any of it is not touched. A table without that list is used only after a minute and only if it is the one of its type.
- **Writing.** Only the bytes of a named field, in memory. Every 5 s one rule of each table is looked at; if the game has unpacked its tables again, the rules are applied again.
- **The player.** FP is added where the built-in cheats have the player's numbers (`k_player`, by main build), ten times a second, only while the character lives and never over the bar. A point is added with a compare-and-swap, so FP the game takes in the same moment is not given back.

## Limits

- Values only, for now. New rows (a spell beside the others instead of in the place of one) are prepared in `param_tables.h` (`pt_grow`) and tested on made-up tables; the host does not use it yet, as where the game keeps a table's address has to be known first.
- Names and descriptions are the game's: texts are not part of these tables.
- Rules may put items and flags into a save that the game would not have there, so a start with a mod on plays the mods' own save (`GameActivity.modSave`).
- Play offline.
