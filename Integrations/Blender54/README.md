# Blender 5.4 Vulkan viewport bridge — Stage 3

This directory holds the **Blender-fork integration** of Hamun's Vulkan viewport. It is intentionally separate from `Engine/HamunRenderer` and `Tools/HamunEditor`, which belong to a different application/build layout.

## Verified local baseline (2026-12-04)
- Blender fork source: `D:\HamunDev\Blender\source\blender\draw\engines\hamun\hamun_engine.cc`
- Native DLL implementation: `GpuViewport.cpp` (local path must be confirmed before synchronization)
- Build directory: `D:\HamunDev\build_windows_Release_x64_vc17_Release`
- Editor binary: `...\bin\Release\HamunEditorCore.exe`
- User-tested: Object Mode, live Edit Mode, and multi-object Stage 3; Stage 3 build succeeded.
- GitHub `main` does **not** yet contain those Blender-fork source files. Do **not** substitute the earlier Stage 2 upload for the current Stage 3 source.

## Repository layout
- `blender/source/blender/draw/engines/hamun/hamun_engine.cc` — exact copy of the validated local Stage 3 bridge, once imported
- `renderer/GpuViewport.cpp` — native DLL implementation, once its exact working local path is confirmed
- `Sync-Stage3FromWindows.ps1` — controlled import from the working machine (no overwrite of the working source)

## Next steps
1. Run the sync script from a checkout of this branch on the Windows development computer.
2. Review `git diff --cached` before committing.
3. Commit and push the Stage 3 snapshot to this branch.
4. Only after comparing build compatibility should the integration PR be merged into `main`.

This integration branch alone does **not** change the local Blender source or executable.
