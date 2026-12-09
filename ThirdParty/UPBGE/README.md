# UPBGE imported source — runtime profiling

Source: https://github.com/UPBGE/upbge/tree/4dc87e2d169e922cd4b0749b86f6f04c35b0dd58/source/gameengine/Ketsji

Pinned upstream commit: `4dc87e2d169e922cd4b0749b86f6f04c35b0dd58`.

| File | Original Git blob SHA | License |
|---|---|---|
| Ketsji/KX_TimeLogger.h | dd1156818392dc8020fa0056a5a33b2c9ec349f7 | GPL-2.0-or-later |
| Ketsji/KX_TimeLogger.cpp | ef0cd442a729800cf71bb4740b315d8ca0e76e12 | GPL-2.0-or-later |

Both files are imported unchanged with their original NaN Holding BV copyright and GPL notices. Hamun's combined distribution uses GPL-3.0-or-later; see the repository LICENSE and LICENSE-MIT. Do not remove upstream notices. Keep corresponding source available when distributing binaries.

The native Hamun wrapper is in Engine/HamunCore. The imported logger is private to HamunCore; no Blender, Python, or graphics dependencies are required. The sandbox reports the rolling CPU elapsed duration of RenderFrame (including any blocking work), not GPU execution time.

This is the first narrow integration milestone, not a port of the UPBGE game engine. Scene conversion, logic, physics, animation and renderer integration require separate dependency and API review.

## Fixed-step timing adaptation

HamunCore GameTiming.cpp adapts the tick-rate and bounded frame-count portion of UPBGE KX_KetsjiEngine::GetFrameTimes from [KX_KetsjiEngine.cpp](https://github.com/UPBGE/upbge/blob/4dc87e2d169e922cd4b0749b86f6f04c35b0dd58/source/gameengine/Ketsji/KX_KetsjiEngine.cpp), original blob c8a8f3caaf7a363c372ffef5aa6b23fbb118eda2, GPL-2.0-or-later. Original notices retained. Hamun uses its own accumulator, rejects invalid elapsed times, clamps long stalls, retains sub-tick remainder, and drops excess whole ticks rather than stretching simulation steps. Camera input stays variable-step. Sandbox logs scheduled ticks; the foundation smoke test actually applies ticks to a HamunWorld entity. Full gameplay/physics dispatch is not implemented.
