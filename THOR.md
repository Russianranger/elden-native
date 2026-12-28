# Testing on an AYN Thor

Fork 0.30.2 has been checked on a PC: it compiles, its logic passes unit tests, the picture step of Console mode was run on a software GPU, and the APK passes the build's checks. The fixes below have not run on an AYN Thor yet. These notes say how to tell whether each one works there.

Compare one change at a time: the same spot, camera still, native frames (frame generation off), a minute each, in the order off, on, on, off, so that a warming device does not favour one side. The logs are in `Android/data/dev.eldennative.android.thor/files/logs`.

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
