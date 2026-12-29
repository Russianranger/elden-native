# Testing on an AYN Thor

What 0.30.2 fixed has been confirmed by a run on an AYN Thor. What 0.30.3 and 0.30.4 add has been checked on a PC only: it compiles, its logic passes unit tests and simulations, and the frame wait and the mod files were run through the app's own code in an emulator. These notes say how to tell whether each part works on the device.

Compare one change at a time: the same spot, camera still, native frames (frame generation off), a minute each, in the order off, on, on, off, so that a warming device does not favour one side. The logs are in `Android/data/dev.eldennative.android.thor/files/logs`.

## The first test of our own overhaul (0.30.4, branch `overhaul`)

The aim is an overhaul of our own: FP that comes back over time, a necromancer whose undead stay and fight, and what we add after that. None of it comes from another mod. 0.30.4 is 0.30.3 with the part that makes it possible, a mod that is one small text file of rules ([rules.md](runtime/docs/reference/rules.md)). **Nothing of it has run on a device yet.** It has been run beside a made-up game in an emulated process.

**Performance → Game → Mods → Import mod** takes the `.zip` with the rules. It holds [first-steps](runtime/dm/games/0400F5802371E000/rules/first-steps/rules.txt):

| Try | What should happen | What the log says |
| --- | --- | --- |
| Spend some FP and wait | 1.5 seconds later the bar fills by 1 % of itself a second | `rules: the player ... FP 60 of 78`, `rules: FP comes back` |
| Kale at the Church of Elleh sells Tibia's Summons, a Glintstone Staff and the Skeletal Militiaman Ashes for 100 runes each, in the places of the throwing daggers, the torch and the leather shield | The spell needs no stats and costs 15 FP | `rules: First steps: ... values changed` |
| Cast the spell | Two skeletons that stay and fight, also away from a summoning stone. Cast it again to send them away | |
| Use the ashes the same way | The same two, by the game's own way. If the ashes work and the spell does not, the spell is what needs another try | |

- With the mod on, the game uses the mods' own save (a copy of yours). Your save is not touched, and without the mod the game is as it was.
- Known limits: one group at a time, and the skeletons go when the summoning stone they belong to is unloaded, which happens on long rides. Both are rules in the game's code, not in its tables.
- `rules: N rule tables in the game's memory` is the line everything depends on. If it is missing or says 0, nothing else can work, and the log is what is needed to find out why.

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
