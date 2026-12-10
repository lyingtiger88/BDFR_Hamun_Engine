# UPBGE imported source and adaptations

Pinned upstream commit: `4dc87e2d169e922cd4b0749b86f6f04c35b0dd58`.

## Imported source

| File | Original Git blob SHA | License |
|---|---|---|
| Ketsji/KX_TimeLogger.h | dd1156818392dc8020fa0056a5a33b2c9ec349f7 | GPL-2.0-or-later |
| Ketsji/KX_TimeLogger.cpp | ef0cd442a729800cf71bb4740b315d8ca0e76e12 | GPL-2.0-or-later |

Both files are imported unchanged with their original NaN Holding BV copyright and GPL notices.

## Adapted UPBGE timing

`Engine/HamunCore/src/GameTiming.cpp` adapts fixed-framerate tick-rate and bounded-frame-count concepts from `KX_KetsjiEngine::GetFrameTimes` in upstream `source/gameengine/Ketsji/KX_KetsjiEngine.cpp` (original blob `c8a8f3caaf7a363c372ffef5aa6b23fbb118eda2`). The upstream GPL notice is retained. Hamun adds a bounded accumulator, invalid-delta rejection, interpolation remainder and explicit dropped-time accounting.

## Hamun world and scene graph

`Engine/HamunWorld` provides non-owning `GameObject` handles, component assignment/removal, and a parent-first `SceneGraph` snapshot with double-precision row-vector world matrices. These are native Hamun implementations, not copied UPBGE files. The Sandbox foundation smoke test exercises fixed ticks, hierarchical transforms and a world snapshot.

The logger integration remains a CPU elapsed-time profiler, not a GPU timestamp query. These milestones do not constitute a complete UPBGE runtime port: physics, animation, logic bricks, Python runtime and full renderer/editor integration remain separate work.
