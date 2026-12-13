# Hamun Stage 6 — local build and GPU-native viewport proof

## Implemented in Stage 6.1

The Blender fork now has an opt-in viewport path controlled by:

\`\`\`powershell
$env:HAMUN_STAGE6_NATIVE_GPU = "1"
\`\`\`

When enabled, the \`HAMUN Vulkan\` viewport engine submits evaluated mesh triangles through Blender's active GPU abstraction using Blender's immediate-mode GPU API.

This proof path:
- uses the active Blender GPU backend (Vulkan when Blender is running with Vulkan);
- does not load or create a separate \`HamunRenderer.dll\` Vulkan device;
- does not create a CPU RGBA framebuffer;
- does not perform GPU readback or CPU-to-GPU framebuffer re-upload;
- supports visible evaluated mesh objects and edit-mode evaluated meshes;
- has a global safety cap of 20,000 triangles per viewport draw.

**Important limitations:** this is a native-GPU geometry proof, not yet the final Hamun Vulkan renderer. Geometry is currently streamed from evaluated Blender mesh data on the CPU for each draw. It is flat-shaded with a diagnostic color. UVs, image textures, material slots, persistent GPU mesh buffers, and native Hamun render-graph nodes are not implemented in this milestone. With the environment variable unset, the Stage 5 Vulkan DLL path remains the default.

## Build locally on Windows

1. Close Blender and HamunEditorCore.
2. Check out branch \`feat/blender54-vulkan-device-interop-stage6\`.
3. Open PowerShell in the repository root.
4. Run:

\`\`\`powershell
.\Integrations\Blender54\Build-Test-Stage6.ps1
\`\`\`

To also run the configured CTest suite:

\`\`\`powershell
.\Integrations\Blender54\Build-Test-Stage6.ps1 -RunCTest
\`\`\`

The script verifies the branch and clean tracked integration source, backs up the existing local Blender integration file, installs the Stage 6 source, builds \`bf_draw\` and \`blender\`, and restores the previous source if the build fails.

Default paths match the previously documented development workstation:
- Build: \`D:\HamunDev\build_windows_Release_x64_vc17_Release\`
- Blender source: \`D:\HamunDev\Blender\source\blender\draw\engines\hamun\hamun_engine.cc\`

Override either path through the script parameters if the local checkout differs.

## Run the Stage 6.1 local proof

In the same PowerShell session used to launch the Blender executable:

\`\`\`powershell
$env:HAMUN_STAGE6_NATIVE_GPU = "1"
& "D:\HamunDev\build_windows_Release_x64_vc17_Release\bin\Release\blender.exe"
\`\`\`

Select \`HAMUN Vulkan\` as the viewport engine. The console should periodically print a line similar to:

\`\`\`text
[HAMUN][stage6.1] Blender GPU backend draw: objects=... triangles=... (CPU framebuffer readback=0)
\`\`\`

If the custom Blender executable is in another location, replace the executable path above. If the engine is not listed or the log line does not appear, capture the Blender console output and build log before changing the source.

To return to Stage 5 behavior:

\`\`\`powershell
Remove-Item Env:HAMUN_STAGE6_NATIVE_GPU -ErrorAction SilentlyContinue
\`\`\`

## Local validation checklist

- [ ] Blender starts without a GPU validation error.
- [ ] \`HAMUN Vulkan\` appears in the viewport engine selector.
- [ ] A cube is visible in the viewport.
- [ ] Multiple visible mesh objects are drawn.
- [ ] Edit Mode uses evaluated edit geometry.
- [ ] Camera orbit, pan, zoom and viewport resize remain responsive.
- [ ] Two 3D viewports can display different views simultaneously.
- [ ] Closing and reopening a viewport does not crash.
- [ ] Console reports \`CPU framebuffer readback=0\`.
- [ ] Stage 5 still works after removing the environment variable.

A successful compile is not proof of correct GPU synchronization or final renderer integration. Stage 6.1 must pass the local visual checklist before Stage 6.2 render-graph integration proceeds.
