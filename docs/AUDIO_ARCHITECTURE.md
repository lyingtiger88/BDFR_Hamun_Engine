# Hamun Audio

## Decision

Hamun uses a backend-independent `HamunAudio` module with **miniaudio 0.11.26**
as its first playback backend.

The dependency is pinned through CMake FetchContent. miniaudio is released into
the public domain and also offers an MIT No Attribution license. Its upstream
project provides the device layer, decoding, resource management, streaming,
node graph, mixing primitives, and basic 3D spatialization.

Steam Audio is the planned optional environmental-acoustics extension. It is
not fetched or linked in this first milestone. Its C/C++ SDK can be integrated
with a custom engine, and its current upstream licensing is Apache-2.0. The
integration must be added as a separate optional component with its notices
and binary/source distribution obligations preserved.

FMOD Studio and Audiokinetic Wwise are not core dependencies. Future adapters
may be considered without changing the public HamunAudio API.

## Current implementation

- Standalone `Engine/HamunAudio` CMake module.
- Public API hides miniaudio types from engine and game code.
- Audio device/engine initialization and deterministic no-device mode.
- RAII-managed sound sources.
- Decode-to-memory and streaming source modes.
- Play and stop controls.
- Master and per-source volume.
- Pitch and looping controls.
- 3D source position and velocity.
- Listener position, forward direction, and world-up vector.
- Distance attenuation parameters.
- Headless smoke test that creates a temporary WAV, initializes the engine,
  loads and starts a source, stops it, and shuts the engine down.

The miniaudio coordinate convention is used for spatial audio: +X is right,
+Y is up, and -Z is forward. The editor/world transform bridge must convert
coordinates if Hamun's world convention differs.

## Build

Audio is enabled by default:

```powershell
cmake -S . -B build -DHAMUN_ENABLE_AUDIO=ON
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

For offline or minimal builds, audio can temporarily be disabled:

```powershell
cmake -S . -B build -DHAMUN_ENABLE_AUDIO=OFF
```

The first milestone fetches miniaudio from its pinned upstream tag during CMake
configuration. A connected network is therefore required for the first
configuration unless the dependency has already been populated in the build
cache.

## Not yet implemented

- Audio buses and user-editable mixer graphs.
- Integration with HamunAssets and project-relative asset references.
- Asynchronous asset loading and voice prioritization/virtualization.
- Audio events, random containers, snapshots, and adaptive music.
- Audio profiler and editor authoring panels.
- Steam Audio geometry baking, occlusion, transmission, reflections, and
  physics-based reverb.
- Device hot-plug handling and platform-specific output-device selection.
- Verified performance limits for large numbers of concurrent voices.

These items remain roadmap work and must not be reported as complete until
implemented and tested.
