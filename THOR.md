# Testing on an AYN Thor

What 0.30.2 fixed has been confirmed by a run on an AYN Thor, and so has the sleeping frame wait of 0.30.3 and the engine for our own rules of 0.30.4. What 0.30.5 and 0.31.0 add has been checked on a PC only: it compiles, its logic passes unit tests, and the parts beside the game ran against a made-up game in an emulated process. These notes say how to tell whether each part works on the device.

Compare one change at a time: the same spot, camera still, native frames (frame generation off), a minute each, in the order off, on, on, off, so that a warming device does not favour one side. The logs are in `Android/data/dev.eldennative.android.thor/files/logs`.

## What is new in 0.31.0 (branch `overhaul`)

The engine for our own rules can do more: several groups of spirits at the same time, foes that rise again, our own names and descriptions, and values taken from other rows of the game's tables. How it works is in [rules.md](runtime/docs/reference/rules.md). Without a mod that uses it, nothing changes.

## What is new in 0.30.5

| Change | What to expect | What the log says | How to turn it off |
| --- | --- | --- | --- |
| The game's main thread gets the fastest core | Fewer short stops. Two runs of 0.30.4 showed that thread working 26 of the 33 ms of a frame on a middle core, while the fastest core did nothing. By the data of the two kinds of core it should need about 18 to 20 ms there. That is an estimate, not a measurement. | `cores: the game's main thread has core 7 to itself`; in the pace lines `the game's main thread on a core ... ms (now core 7)`, and the same in the line of each long frame | **Fastest core for the game** |
| Large memory pages for the game's code | A few percent of the processor's work at the most | `in large pages: the game's code ... N MiB` in the `[mem] rss:` lines | **Large memory pages** |
| Rules apply at once after a save is loaded | They took up to five seconds | `the game has set tables back or moved them: ... values changed once more` | |

Both switches are under **Performance → Advanced → Advanced switches**. In part the first change repairs what 0.30.3 brought: since the main thread sleeps while it waits, Android takes it for a light load and does not move it to the fastest core any more.

### What does each picture setting cost?

[measure-picture](runtime/dm/games/0400F5802371E000/rules/measure-picture/rules.txt) is a mod that measures it. It changes one of the game's own picture settings or distances every eight seconds and goes back in between, 21 of them in about seven minutes, and the log ends with a list of what each one saved.

1. Set **Performance → Graphics Settings** to **Original**, turn every other mod off and this one on.
2. Load a save, go outside to a place with a wide view and no enemies (The First Step is one), and put the device down for eight minutes.
3. Stop the game and send the log. Turn the mod off again.

## Our own overhaul

The aim is an overhaul of our own: FP that comes back over time, a necromancer whose undead stay and fight, and what we add after that. None of it comes from another mod. What makes it possible is a mod that is one small text file of rules ([rules.md](runtime/docs/reference/rules.md)). **Performance → Game → Mods → Import mod** takes the `.zip`. A newer version of the same rules replaces the older one.

### The necromancer, second step (0.32.0, not tried on a device)

Prepared while the first test is still to come, and to be changed by what that one shows.

- **They grow with the character.** The game has eleven steps of strength for its own ashes. The undead take the step from intelligence and faith together: the first up to 24, the last from 104, one for every 8 between.
- **The spells make demands and lie in the world.** Nothing of value is lost for them: each takes the place of a herb or a remedy on a body, or of a spell that no longer exists.

| Spell | Intelligence / faith | Where |
| --- | --- | --- |
| Shambling Horde | 10 / 10 | Stormfoot Catacombs, Limgrave |
| Last Offering | 12 / 10 | Sellen sells it |
| Barrow Guard | 14 / 12 | Deathtouched Catacombs, Stormhill |
| Gravebound Knot | | Stormveil Castle, at the face far below |
| Bone Archers | 18 / 14 | Black Knife Catacombs, Liurnia |
| Pact of the Grave | 20 / 16 | Sellen sells it |
| Rise | 24 / 18 | Divine Tower of Liurnia, beside the body |
| Grave Champions | 32 / 24 | The Tibia Mariner of Wyndham Ruins, Altus Plateau |
| Fia's Mist | as in the game | Deeproot Depths, as in the game |

- Kale sells a Glintstone Staff for 400 runes, for those who do not begin with one.
- **For testing** there is a second mod, [necromancer-stock](runtime/dm/games/0400F5802371E000/rules/necromancer-stock/rules.txt) (`Everything-at-Kale.zip`), beside the first: Kale has everything for nothing, and nothing makes demands.
- **The log says where the main thread's time goes**, 20 seconds each: without the undead, with eight or more of them out, and then once more with the corpses of the Horde at half pace. The game has such a pace for characters that are far away; near by, they move in coarser steps. This is to show what a crowd costs, what half pace saves, and what else could be made cheaper. `python3 runtime/dm/tools/rules_digest.py LOG` sums up such a log.

### The necromancer, first test (0.31.0)

[necromancer](https://github.com/Russianranger/elden-native/blob/41ea3b6b467c566a241c467a8fe9f325826c7fbd/runtime/dm/games/0400F5802371E000/rules/necromancer/rules.txt), as it was for this test, contains everything of First steps. Where both are on, First steps is left out. Kale at the Church of Elleh has all of it for nothing, and nothing needs any stats. The spells take the places of others:

| Spell | FP | What it does | Was |
| --- | --- | --- | --- |
| Shambling Horde | 22 | Seven weak corpses | Briars of Punishment |
| Bone Archers | 18 | Four skeletons with crossbows | Briars of Sin |
| Barrow Guard | 18 | Four skeletons with spears | Tibia's Summons |
| Grave Champions | 30 | Two headless knights. For sale once the Deathroot is taken from Kale: this is how things found in the world will open spells later | Great Oracular Bubble |
| Last Offering | 9 | The weakest of your dead falls, and ghostflame bursts around you | Scholar's Shield |
| Rise | 14 | The last enemy killed by you or your dead gets up on your side, with less life | Lucidity |
| Pact of the Grave | 15 | For 90 seconds: with your dead out 30 percent more damage dealt and 25 percent more taken, alone 10 percent less dealt and 20 percent less taken | Scholar's Armament |

- The groups can be out together. The same spell again replaces its group. More than 20 at a time are not allowed: the weakest fall.
- **The price:** while any of them are out, 15 percent less HP, FP and stamina.
- Each of them that falls gives 4 percent of your HP back. All of them lose a point of HP now and then, so they do not stay forever.
- **Gravebound Knot** (a talisman, was Prince of Death's Pustule): while they are out you take a fifth less damage, and they lose HP for it.
- **Death blight and madness** build up on every enemy and boss, slowly on those who were immune. A full death blight takes a quarter of the life instead of all of it. This holds for you as well. Fia's Mist is there to try it.
- Memory Stones are there to make room for the spells.

What is not certain, in this order:

1. Whether the first group comes. If the game does not take the call from the spell, the host writes it where the game keeps it, after a few seconds at the most.
2. Whether several groups can be out. This rests on that second way alone.
3. Whether the archers use their crossbows, and whether a foe that rose fights for you.
4. How many of them the Thor can carry. Each one costs time of the game's main thread, so expect fewer frames with all of them out.

The log says for each of these what happened. **It holds pieces of the game's code. Do not post it in public.**

### The first test (0.30.4)

- The rules reached the game: 345 tables found 11 seconds after the start, 1139 values changed.
- FP came back over time as planned.
- **Tibia's Summons raised no skeletons.** It was cast three times, and each cast cost our 15 FP, so the game knew our version of the spell. The game itself then refused to summon. It does so unless the character is marked as near a summoning stone, and from all that is known it only gives that mark to someone who has the Spirit Calling Bell. A new character does not have it yet, and our test did not provide it. This is the most likely cause, not a proven one.

### The second test (0.30.5)

Only needed where the necromancer's first spell calls nobody: this one tells what the game asks for.

[first-steps](runtime/dm/games/0400F5802371E000/rules/first-steps/rules.txt), the new version. The spell is meant to work without the bell: it brings the mark of a summoning stone with it, the staff gives that mark while it is held, and buying the spell switches on what getting the bell switches on. Hold the staff and cast after each of these steps, in this order, until two skeletons come that stay and fight:

| Step | What it tells |
| --- | --- |
| Buy nothing and cast, with a character that has the spell from the first test | By the community's notes the game asks for the mark and for nothing else. Then this is enough |
| Buy Tibia's Summons (again) from Kale at the Church of Elleh, 100 runes, in the place of the throwing daggers | It now also sets event flag 60110, "function unlocked: spirits", as the bell does |
| Take the Spirit Calling Bell from Kale (free, in the place of a note) | If only this helps, the game looks for the bell itself, and that check has to go from its code |
| Use the Skeletal Militiaman Ashes (100 runes, in the place of the leather shield) | The same two skeletons, by the game's own way. If the ashes work and the spell does not, the spell is what needs another try |

The Glintstone Staff is in the place of the torch (100 runes); neither it nor the spell needs any stats, and a cast costs 15 FP. Not checked: with the flag set, Renna may take the bell for given and not come with it and the Lone Wolf Ashes.

- If it fails again, the log now shows why: the effects on the character at each cast, and which part of the game's code decides about summoning. **Such a log holds pieces of the game's code. Do not post it in public.**
- With a mod on, the game uses the mods' own save (a copy of yours). Your save is not touched, and without the mod the game is as it was.
- Known limits of this one: one group at a time, and the skeletons go when the summoning stone they belong to is unloaded, which happens on long rides. Both are rules in the game's code, not in its tables.

## What the third and fourth run showed

Two runs of 0.30.4 on the same Thor (29 December 2026), 960 × 540, frame rate cap 30, about 11 minutes of play together.

- It held 30 FPS almost all of the time. Graphics took 22.5 ms a frame, up to 26 in the heaviest places.
- 137 single frames took 42 ms or more, about 12 a minute. 109 of them waited for the game's main thread, none for the graphics.
- That thread ran on a middle core at full clock while the fastest core stood at its lowest clock in 9 of 10 windows. This is what 0.30.5 changes.
- The frame wait of 0.30.3 works: the main thread slept through most of each wait.
- The screen was still at 60 Hz. A cap of 40 needs it at 120, which is a setting of the device.
- The processor was held below its full clock again (2.3 of 2.8 GHz and 2.5 of 3.2). The device's highest performance profile may lift that.

## What is new in 0.30.3

| Change | What to expect | What the log says | How to turn it off |
| --- | --- | --- | --- |
| The wait for the next frame sleeps | Less heat and a longer battery at the same frame rate. The game waited for its next frame by asking for the time over and over, which keeps a processor core fully busy. | `frame wait: ... waits of 14.1 ms, 12.3 ms of each slept` | **Rest during frame waits** |
| Even frame pacing, with the screen at 120 Hz | At a 30 or 40 FPS cap every frame stays on the screen for the same time, so slow pans judder less. Set the device's own refresh rate to 120 Hz, or it stays at 60 and a late frame costs twice as much. | `beat up to present ...: 99.9 % of 1795 frames stayed that long`, `panel 120.00 Hz` | **Even frame pacing** |
| Mods (experimental) | See below | `game files: ...` | Turn the mod off |

Both switches are under **Performance → Advanced → Advanced switches**. Even frame pacing can also be switched in the game's own panel, which makes it easy to compare.

### Mods

**Performance → Game → Mods** imports a `.zip` with files that replace the game's own. Most mods are made for the PC version, and nobody has tried one here yet, so start with a small one that changes texts or numbers.

- With a mod on, the game uses a save of its own: a copy of yours, made at the first such start. Your own save is not changed. **Copy my save for the mods again** puts the mods' save aside and starts from yours once more.
- The app finds the folder in the `.zip` that belongs to the game and says how many of its files the game has, how many it does not have, and what was left out.
- A mod that needs a `.dll` does not do here what it does on a PC. Models, textures, effects and sounds made for the PC probably do not work.
- About 40 seconds after a start the log lists what kind of files the game has and how the mod's files compare. `another form` behind a file means that the two are packed differently, and the game may not read the mod's.

## What the second run showed

One run of 0.30.2 on the same Thor (28 December 2026): 14 minutes of play, handheld at 960 × 540, frame rate cap 30.

- No faults in the picture. The log agrees: the scene changed its size 0 times in 21,600 frames, and the smoothing and the picture formats are the ones meant.
- It held 30 FPS for 94 % of the time. It dipped to 27 FPS twice and to 22 once. The first dip came from the graphics, the other two from the game's main thread, the last with heavy graphics as well.
- Graphics took about 15 ms a frame indoors and 22 in the open, no less than in the first run at 1280 × 720. The smaller size gains nothing here.
- The processor was held to 2.3 and 2.5 GHz of its 2.8 and 3.2 from the start. The device's highest performance profile may lift that.

## What the first run showed

One run of 0.30.1 on a 16 GB Thor (28 December 2026): a new game with about two and a half minutes of play, handheld at 1280 × 720, frame rate cap 40, Turnip 27.0.0 R2.

- It held 30.0 FPS, evenly, with 22 to 25 ms of GPU work a frame in the open and the GPU at its full 680 MHz. No heat warning.
- The cap of 40 did nothing: the game waits for 30 FPS by itself unless **60 FPS timing** is on.
- There were faults in the picture. The log shows four causes, all addressed in 0.30.2:

| Fault | Cause | In 0.30.2 | What the log says now |
| --- | --- | --- | --- |
| The 3D picture shakes and glitters | Fork 0.30.1 copied the picture. The game shifts every frame by part of a pixel and expects the frames to be added up. | Console mode adds them up (Snapdragon GSR2) | `DLSS stand-in (GSR2 3-pass + RCAS)` |
| Shadows flicker | Fork 0.30.1 was meant to hold the 3D size and did not: it went from 1280 × 720 to 1216 × 684 and back | The frame times the game reads are kept together by frame | `the scene has changed its size 0 times` |
| Sparks, dust and some smoke cut in half | Two kinds of sprites were drawn as triangles (also in the original app) | Drawn as the game declares them | `patch draw: size 1 mode 0x49` or another mode, not `mode 0` |
| Wrong colors on the first start | Pictures the game composes were made without the formats it uses (also in the original app, except on an Adreno 830) | Made with them | No `asked for a view as VkFormat 37` or `43` for `VkFormat 41` |

Objects can still appear a moment late the first time they are seen: their shaders are finished in the background, and the next run has them ready.

## What to test

| Change | How to turn it on | What the log says | How to turn it off |
| --- | --- | --- | --- |
| Queue release on fast screens | **Speed → 60 FPS timing**, cap 60, a Turnip driver, the device's refresh rate at 120 Hz | `ER pacing at 120 Hz: ... took frames from 33.0 to 27.9 ms: kept on`, or `no gain, off` | `DM_ER_PACING=0` |
| Even 40 FPS | Frame rate cap 40, then start the game | `ER timing: modes 4 and 13 use 60 fps`, `window frame rate 120 fps` | A cap of 30 |
| Console mode | **Picture → Console mode → Handheld** | `ER handheld: 3D scene 1280x720` at start, then `ER handheld: frame 6200: scene 1280x720 (as named; ...)` | **Docked** |
| Smoothing in Console mode | On | `DLSS stand-in: GSR2 3-pass` | `DM_VK_DLSS=1` copies, `DM_VK_DLSS=2` is lighter and less smooth |
| Memory limits | On at 12 GB or less | `low-RAM profile keys apply` | `DM_VK_LOW_RAM=0` |
| GPU times for the dynamic resolution, docked | **Advanced → GPU timing → Per segment** | `counter timestamps: GPU time of their place in the submission` | **Per submission**, the default |

The switches named `DM_...` go into **Advanced → Extra environment**, one per line.

## What is known and what is not

- With 22 to 25 ms of GPU work a frame, 1280 × 720 is at its limit at 40 FPS, which leaves 25. For a steady 40 try 960 × 540; for a steady 30 set the cap to 30.
- The hold at 30 FPS was measured on another Adreno 740 phone with a 120 Hz display: 30.33 FPS with 25.5 ms of GPU work a frame and 5.75 ms a frame blocked while presenting ([TESTING.md](TESTING.md), stage 5). The GPU time alone would allow about 39. What causes the rest is still open, which is why the release has to prove itself in each scene. It may well find no gain.
- Handheld mode at 1280 × 720 ran at a median of 39.9 FPS for 30 minutes on an Odin 3, whose Adreno 830 is faster than the Thor's GPU. Expect less.
