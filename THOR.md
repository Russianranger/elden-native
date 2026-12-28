# Testing on an AYN Thor

Fork 0.30.1 was written from the source, the project's measurements on other Adreno phones and two pull requests by s7oth. It compiles, its logic passes unit tests on a PC, and the APK passes the build's checks. It has not run on an AYN Thor. These notes say how to tell whether each change does something there.

Compare one change at a time: the same spot, camera still, native frames (frame generation off), a minute each, in the order off, on, on, off, so that a warming device does not favour one side. The logs are in `Android/data/dev.eldennative.android.thor/files/logs`.

| Change | How to turn it on | What the log says | How to turn it off |
| --- | --- | --- | --- |
| Queue release on fast screens | **Speed → 60 FPS timing**, cap 60, a Turnip driver, the device's refresh rate at 120 Hz | `ER pacing at 120 Hz: ... took frames from 33.0 to 27.9 ms: kept on`, or `no gain, off` | `DM_ER_PACING=0` |
| Even 40 FPS | Frame rate cap 40 | `window frame rate 120 fps` | Another cap |
| Console mode | **Picture → Console mode → Handheld** | `ER handheld: 3D scene 1280x720` at start, then `ER handheld: scene 1280x720 (drawn into the colour; the game names 640x360)` | **Docked** |
| GPU times for the dynamic resolution | On, with 3D render resolution at Dynamic | `counter timestamps: GPU time of their place in the submission` | **Advanced → GPU timing → Per submission** |
| Memory limits | On at 12 GB or less | `low-RAM profile keys apply` | `DM_VK_LOW_RAM=0` |

The switches named `DM_...` go into **Advanced → Extra environment**, one per line.

## What is known and what is not

- The hold at 30 FPS was measured on another Adreno 740 phone with a 120 Hz display: 30.33 FPS with 25.5 ms of GPU work a frame and 5.75 ms a frame blocked while presenting ([TESTING.md](TESTING.md), stage 5). The GPU time alone would allow about 39. What causes the rest is still open, which is why the release has to prove itself in each scene. It may well find no gain.
- Handheld mode at 1280 × 720 ran at a median of 39.9 FPS for 30 minutes on an Odin 3, whose Adreno 830 is faster than the Thor's GPU. Expect less.
- In handheld mode the scene is copied rather than upscaled. If its edges shimmer, `DM_VK_DLSS=2` smooths them for some GPU time.
