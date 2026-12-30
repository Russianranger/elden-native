# Rules of our own for a game (`rules.txt`)

A mod can change how a game plays without replacing one of its files: a `rules.txt` names values in the game's own rule tables ("params": spells, effects, spirits, shops, characters) and what they become. The host finds the tables in the game's memory once the game has unpacked them, and writes the new values there. The dump is not opened for it, nothing of it is changed or kept, and a start without the mod is the game as it is.

A file can also ask the running game questions, answered in the log, and try one change after another to measure what each costs. Both are for the one who works on the rules.

Code: `dm/host/hle_rules.c` (the search and the thread beside the game), `hle_rules_look.c` (the answers that need a look at the running game), `hle_rules_summons.c` (what the host does with the spirits the game has called), `hle_rules_texts.c` (names and descriptions), `hle_rules_work.c` (where the main thread's time goes), `rules.h` (the file, the changes, FP over time), `rules_fields.h` (the tables and fields that can be named), `param_tables.h` (the tables), `summons.h` (characters, their effects and the spirits in the game's memory), `texts.h` (its files of texts), `code_find.h` (functions and calls in its code), `work_count.h` (counting by function). Tests: `t_param_tables`, `t_rules`, `t_summons`, `t_texts`, `t_code_find`, `t_work_count`, on tables, characters, texts and code made up in the test. `dm/tools/rules_digest.py` sums up what a log says about a run with rules: which spell brought how many, who fell, the frame rate by how many were out. Only for a game whose profile has the `mods` key; its launcher start sets `DM_RULES=1`. Android; the parts without a device also on Linux.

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

[NpcParam *]
resist_curse <= 600          # no more than this; >= is no less

[Magic 4900]
refId2-10 = -1               # several fields of one name, by their numbers (lotItemNum02-08 where the game writes them with a zero)
refId1 = Magic 5010 refId1   # what a field of another row holds, of any table named here
[EquipParamGoods 4900]
iconId = row 213000          # what the same field holds in another row of this table

[NpcParam 135004000]
difference = 35004000 35001000   # what the second of these rows has other than the first, this one gets as well

[ItemLotParam_map 30386]     # what lies in the world or a boss leaves; ItemLotParam_enemy is what the others leave
lotItemId01 = 5110

[Text EquipParamGoods 4900]  # what the player reads about a thing
name = Bone Archers
info = Raises four crossbow skeletons
caption = Four who kept their crossbows in the grave.\n\nThey stand behind you.
```

The lines are followed from top to bottom, and a value from another row is what stands there at that moment. `replaces = NAME`, beside `name`, leaves a mod of that name out while this one is on. `difference` changes a thing the way the game itself has changed another: the skeleton with a crossbow differs from the one with two swords in a few values, and those make a spirit of the second kind into one of the first, whatever they are.

Tables and fields have the names the game's own definitions give them, as the community's tools show them. The tables known here are in `ru_tables`, the fields in `ru_fields` (`rules_fields.h`); a field is added there with its place in the row. Some tables the game has once for each console it was made for: such a name means all of its copies. Values are numbers, a flag is 0 or 1. A line that cannot be followed is left out and named in the log with its number; the others count. Where two mods change the same value, the first by name wins, as with files.

## Asking the log

The answers are taken before any change, unless the line says otherwise. They change nothing.

| Line | Answer |
|---|---|
| `show tables` (before the first `[ ]`, as the next four) | every rule table of the game: type, rows, bytes a row |
| `show quality` | what the game's own picture settings mean, level by level |
| `show code 0x1834a58` | the function around this place of `main` |
| `show calls 373` | where the game's code hands this number to a call or compares with it; of up to eight such places the whole functions |
| `show uses 0x1ebc0` | the functions that reach this far into an object, and the first two they call from there |
| `show memory 0x4623660 0x190 0x20 : 64` | bytes of the game's memory, from a place of `main` along pointers: once the player is there, and each time FP is spent |
| `show work 20 30` | where the time of the game's main thread goes: 20 seconds of it, beginning when the player has been in the world for 30. Under `[summons]`: when 30 of the called ones are out |
| `show effects` (under `[player]`) | the effects on the player, as they come and go |
| `show` (under `[Magic 5030]`) | the row's known fields, zeros left out |
| `show` (under `[BuddyStoneParam *]`) | the three most frequent values of each known field; of a short table every row |
| `show stateInfo = 373` (under `[SpEffectParam *]`) | which rows have this value |
| `show readers` (under a row or `*`) | which places in the game's code read it, and what called them, while the game runs |
| `show pointers` | where the game keeps the table's address |

**A log with `show code`, `show calls`, `show uses`, `show work`, `show readers` or `show memory` holds pieces of the player's own copy of the game.** It is for the one who works on the rules. It must not be posted in public, and nothing of it belongs in this repository.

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

## Spirits: what the host does with them

The game calls a group of spirits for the player when an effect asks for it. Everything a rule table can say about them is said there. What it cannot say is in `[summons]`: each line names an effect, and when that comes onto the player, for one because a spell of the same file puts it there, the host does something.

```
[summons]
call 7220 = 213000           # the group with this trigger is asked for, beside those who are out; if it is out itself, it falls and is called anew
rise 7250 = 23500000 141660000   # the last enemy that died by the player or a spirit takes the place in this BuddyParam row and is called, with its own ways in this NpcThinkParam row
fall 1447000 = 136610000     # the weakest spirit with this NpcParam row falls (0: of all)
share 7260 = 25              # while the effect is there, they lose this percent of the HP the player loses, each its part
most = 20                    # with more than this out, the weakest fall; never more than the game has places for
every 136610000 = 2 : 8      # the game works on those with this NpcParam row only every second frame (2 to 30) while eight or more are out
level = intelligence + faith : 24 104   # how strong they come, by these attributes of the character together (or `level`, its own): the first step up to 24, the last from 104
show                         # what is found and done, for the log
```

- **Where they are.** The object with every character is reached from `main` as the built-in cheats do it (`k_player`, by main build). In it the host looks for the sets of characters by their consecutive numbers and the player in the first, for the list of all characters by the player in it, and for the object that calls spirits by the tree of groups it begins with, a group that must be in that tree, and calls that are -1 or groups of it. The places inside a character are the ones the community documents for the PC version. Of those only the player's address and the HP have been seen here so far, through the built-in cheats. What does not agree counts as not found: then only the game's own way of calling is left, and the log has a `[RED]` line.
- **Calling in the game's own way.** The effect of a spell has `cycleOccurrenceSpEffectId` set to an effect with state 357, whose ID is the group's trigger plus the level. The game takes it while the player has state 373 (a summoning stone in reach) and nobody is out. With someone out it sends them away instead.
- **Calling directly.** The host writes the trigger into the number in which the game keeps the call that waits (-1 for none), and the game carries it out. It does so for every group after the first, and for the first where the game does not take the call within a few seconds. While someone is out, the effects lose their `cycleOccurrenceSpEffectId` for that time, or the second spell would send the first group away. A group that is out is let fall first, and called when its last one is gone or after six seconds: the game keeps one character for each row of a group. If a group is gone again as soon as it came, it is called once more with the ID of a summoning stone as theirs. After two calls that brought nobody, and none that did, this way is left alone until the next world is loaded. **This has only run against a made-up game so far.**
- **How strong they come.** The last two digits of a call are its level, 0 to 10, and the rows of a group name an effect for each (`dopingSpEffect_lv0` to `_lv10`): the steps the game has for its own ashes. With `level` the host adds the step to every call, and to the effect that asks in the game's own way. The attributes are looked for in the objects the player's own leads to, as eight numbers of 1 to 99 whose sum is the character's level and 79 more. Where they are not found, everyone comes at level 0 and the log says so.
- **Cheaper.** The game works on characters that are far away or too many only every second, fifth or thirtieth frame, and it can be told so for a single one: a number and a flag in the character, which its own events use. With `every` the host sets them for the called ones with that row while there are many. They then move in coarser steps. With `show work` in the same section this begins only after the crowd was looked at without it, and is followed by a look of its own.
- **Groups are sorted once.** The game puts the BuddyParam rows into its tree when a world is made. Rows whose trigger a rule changes are in the right group only if the rule was there before that, which is why the tables' places are looked at a hundred times a second while no player is there. Where it was too late, the host asks for the rows by the triggers they had.
- **Falling.** The host sets the HP to 1 and leaves the rest to an effect of the file on the spirit that takes a point now and then. Where nothing has taken it after three seconds, the host does, and says so in the log. The death is the game's own then, with all that follows from it, for one `spiritDeathSpEffectId` of an effect with state 475 on the player.
- **Rising.** An enemy dies when its HP reach 0; the handle of who hit it last tells whether it was the player or a spirit. Its rows go into the ones named in the file, which keep what makes a spirit follow the player and not go back to where it came from (`k_ways`). Bosses, persons and animals do not count.

What the community's notes say about the effects used here: 199 sets something off when the player kills, 442 when a spirit does, 475 when a spirit dies; 411 is on the player while spirits are out and changes nothing by itself, so another effect can depend on it (`invocationConditionsStateChange1`); 454 lets a character fade like a spirit; `changeTeamType` 47 is the spirits' team. An effect triggers when it begins and then every `motionInterval` seconds. With `spCategory` 0 the same effect is refused while it is there, with 20 it begins anew.

[necromancer](../../dm/games/0400F5802371E000/rules/necromancer/rules.txt) uses all of it.

## How it works

- **Search.** Every second from the start until all tables the rules name are there and two looks agree: the pages the game has written (`mincore`) in its private memory are read through the kernel's copy, and each 16-byte step is tested for a table's header. Nearly all memory fails the first comparison, so a gigabyte takes a fraction of a second on a big core. Without rules there is one look, half a minute in, for the log.
- **What counts as a table.** The header's fixed zeros, row entries whose data follows on without a gap, IDs that rise, a type name in capitals, the row length the fields were written for, and the sorted list behind the table that the game's own look-ups use. A table that fails any of it is not touched. A table without that list is used only after a minute and only if it is the one of its type.
- **Writing.** Only the bytes of a named field, in memory.
- **The game unpacks its tables again**, for one when a save is loaded. It holds each table's address in an object of its own; that place is found once and looked at ten times a second, so the rules are in the new tables about a tenth of a second after the game has them. Of two tables of a type only the one that is held so counts. Where the place is not found, it is looked for again a few times within the first two minutes; until then a few of the changed values are checked instead.
- **The player.** FP is added where the built-in cheats have the player's numbers (`k_player`, by main build), ten times a second, only while the character lives and never over the bar. A point is added with a compare-and-swap, so FP the game takes in the same moment is not given back.
- **Work.** A timer on the main thread's own time interrupts it, up to a few hundred times a second. Each time the place it was at and the calls that led there are noted, and afterwards counted by function: the share of the time in the function itself, and with what it calls. The places are offsets in their module. The code of the sixteen functions of `main` that took most goes to the log as well. It costs less than one percent while it runs.
- **Readers.** The pages that lie wholly inside the rows asked about lose their access for a moment. The first instruction that reads there faults, is noted with the calls that led to it, and goes on with the page open again; it is shut again 50 times a second at first and after FP was spent, else four times. Pages are only shut while the game still holds that very table, never in memory for the graphics, and a file the host reads into them opens them first.
- **Effects.** An active effect is a small object in a chain, with the address of its row in the table. The chain is found from the player's object by those addresses, whatever its place there is.
- **Texts.** A few seconds after the player is there, the game's files of texts are looked for in its memory by their header. The names, short and long descriptions of a kind of thing are the files whose IDs are mostly rows of its table, told apart by how long their texts are. Ours goes in the place of the text that is there and ends after a whole word where that one was shorter. Every five seconds a few letters of each are compared, in case the game has read its texts anew.

## Limits

- Values only, for now. New rows (a spell beside the others instead of in the place of one) are prepared in `param_tables.h` (`pt_grow`) and tested on made-up tables; the host does not use it yet. Until then a rule can `copy` over a row the game leaves unused.
- A text cannot be longer than the one it takes the place of, and a thing without a text gets none. In another language than English the texts are English as well.
- Rules may put items and flags into a save that the game would not have there, so a start with a mod on plays the mods' own save (`GameActivity.modSave`).
- Play offline.
