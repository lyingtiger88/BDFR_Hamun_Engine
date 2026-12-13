# Stage 6 — Blender Vulkan device interop and GPU-resident viewport

**Status:** architecture gate / implementation specification  
**Base:** `feat/blender54-uv-image-texture-stage5`  
**Scope:** remove the Stage 5 CPU readback + re-upload path without introducing a second Vulkan device or bypassing Blender's resource lifetime rules.

## 1. Verified Stage 5 baseline

The current Stage 5 integration is a functional pipeline prototype, not a GPU-resident integration:

1. `hamun_engine.cc` evaluates Blender objects, expands mesh triangles, copies positions/normals/UVs into CPU vectors, and copies the first available Image Texture into a CPU RGBA vector.
2. It calls `hamun_gpu_viewport_render_shadow_textured` through a C ABI, passing CPU pointers.
3. `GpuViewport.cpp` owns a separate `VkInstance`, `VkPhysicalDevice`, `VkDevice`, queue and render resources.
4. The DLL renders to a private Vulkan image, copies that image to a readback buffer, waits for queue idle, maps the buffer, and copies RGBA pixels into the caller's CPU buffer.
5. Blender uploads that CPU buffer into a context-owned `GPUTexturePool` texture for display.

This path must remain available as a diagnostic/fallback until the GPU-resident path has passed the visual regression suite.

## 2. Non-negotiable design constraints

- Do not create a second Vulkan instance/device for the Blender viewport path.
- Do not call `vkQueueWaitIdle` or `vkDeviceWaitIdle` per frame.
- Do not read the final viewport color back to CPU.
- Do not retain raw `GPUTexture`, `VkImage`, `VkImageView`, descriptor, or region pointers beyond their documented owner/context lifetime.
- Do not submit commands directly to Blender's queue without coordinating with its render graph and resource-state tracker.
- Keep the Stage 5 C ABI and CPU path intact until Stage 6 has passed validation.
- Keep the existing per-region viewport isolation and TexturePool ownership rules.
- Preserve the Blender source license notices and the repository's GPL-3.0-or-later distribution model.

## 3. Blender Vulkan API findings

The upstream Vulkan backend exposes useful internal integration points, but they are not a stable public plugin ABI:

- `VKBackend::get()` exposes the active backend and its `VKDevice device` member.
- `VKDevice::instance_get()`, `vk_handle()`, `physical_device_get()`, and `queue_family_get()` expose instance/device metadata. The queue handle itself is not exposed by a public getter in the inspected header.
- `VKContext::render_graph()` and `flush_render_graph(...)` expose the active context's render-graph coordination.
- `VKTexture::vk_image_handle()` exposes the backing image internally; texture views resolve to their source image.
- Blender's render graph tracks resource reads/writes, schedules commands, and generates synchronization barriers. Bypassing it risks invalid layouts and read/write hazards.
- `VKTexture::export_memory(...)` is for exporting memory to another API/process/instance; it is not the preferred mechanism for sharing a texture with a renderer running on the same Vulkan device.

Relevant upstream headers:
- `source/blender/gpu/vulkan/vk_backend.hh`
- `source/blender/gpu/vulkan/vk_device.hh`
- `source/blender/gpu/vulkan/vk_context.hh`
- `source/blender/gpu/vulkan/vk_texture.hh`
- `source/blender/gpu/vulkan/render_graph/vk_render_graph.hh`

## 4. Selected architecture

### Preferred route: renderer work scheduled through Blender's GPU/render-graph ownership

Implement a Blender-side `HamunGpuBridge` in the Blender fork. It must execute on the active Blender GPU context and keep all resources owned by Blender's GPU backend.

The first GPU-resident milestone should use Blender's GPU abstraction for the viewport presentation target and resource lifetime. Hamun should provide renderer-side scene/material data and a backend adapter; the bridge should schedule the work through Blender's supported GPU commands or a dedicated render-graph node. The final color remains a GPU texture and is sampled/presented directly by Blender.

If a native Vulkan command node is required for Hamun's existing Vulkan renderer:
- add an explicit external-command node to Blender's Vulkan render graph rather than issuing an unsynchronized queue submission from the DLL;
- declare every image/buffer read and write to the graph;
- make layout/access transitions part of the node's declared resource usage;
- use Blender's queue submission and timeline synchronization;
- do not expose a naked queue handle as the integration contract.

### Rejected shortcut

Passing `VkDevice` and `VkQueue` into the current DLL and keeping its existing private resource creation/submission code is not sufficient. It would still bypass Blender's render graph, resource-state tracking, descriptor/resource ownership and frame lifetime. Passing a `VkImage` pointer alone also does not solve synchronization or image-layout ownership.

## 5. Implementation sequence

### Stage 6.1 — Blender-native GPU proof (implemented; awaiting local build)
- Added an opt-in path controlled by `HAMUN_STAGE6_NATIVE_GPU=1`.
- The path uses Blender's active GPU abstraction, its 3D uniform-color shader, matrix stack, and immediate triangle submission.
- It draws evaluated visible meshes, including evaluated Edit Mode geometry, with a 20,000-triangle safety cap.
- It bypasses the legacy Hamun DLL path and does not allocate a CPU RGBA framebuffer, read pixels back, or upload a CPU framebuffer.
- Stage 5 remains the default path when the environment variable is absent.
- This is a geometry/presentation proof, not yet the final Hamun Vulkan renderer: evaluated geometry is still streamed from CPU each draw and is diagnostic flat-shaded output.

### Stage 6.2 — Bridge boundary and GPU target
- Add explicit frame/context lifetime and capability checks for the active Blender backend.
- Replace immediate per-draw geometry streaming with persistent GPU vertex/index buffers and revision-based updates.
- Introduce a GPU-resident output target owned by Blender's context/resource lifetime.
- Add debug assertions for active context, target dimensions, format and usage.

### Stage 6.3 — Render-graph integration
- Prototype a dedicated render-graph node for Hamun rendering, or adapt Hamun's draw submission to Blender's GPU abstraction.
- Declare output target and all sampled resources to the graph.
- Implement synchronization/layout transitions through graph resource tracking.
- Ensure no per-frame queue/device idle waits.

### Stage 6.4 — GPU scene and material data
- Upload mesh/UV/index data to persistent GPU buffers with revision-based updates.
- Replace per-frame CPU geometry copies with GPU buffer updates only when Blender depsgraph revisions change.
- Upload source images once per image revision; retain GPU textures with explicit lifetime and invalidation.
- Introduce material-slot batching and per-face material indices. Do not silently use only the first material.
- Keep the CPU path for unsupported image nodes and non-Vulkan fallback.

### Stage 6.5 — Validation and retirement criteria
- Compare output against Stage 5 for a textured UV cube, untextured cube, two-material mesh and multi-object scene.
- Verify UV edits, image reload, mesh edits, object add/delete and camera movement.
- Open two viewports with different camera orientations and verify independent output.
- Resize/close/reopen viewports and Blender windows; verify no stale GPU handles or leaks.
- Run Vulkan validation layers; require no synchronization, layout, lifetime or descriptor errors.
- Measure CPU frame time, GPU frame time and readback bytes. The target readback amount for the new path is **zero bytes per frame**.
- Keep the Stage 5 fallback until every required test passes on the Windows Blender 5.4 development build.

## 6. Known blockers / decisions before implementation

1. The inspected upstream `VKDevice` header does not expose a public queue getter. Avoid adding one merely to let the DLL submit arbitrary work.
2. The render graph's internal node API is implementation-specific; a native node must be integrated inside Blender's Vulkan module and tested against the exact Blender 5.4 fork revision.
3. The current Hamun DLL expects CPU pointers and returns CPU pixels. Its ABI must be versioned before adding GPU resource handles; do not silently change the existing exported function signatures.
4. The current single-texture ABI cannot represent Blender's multi-material scenes. Stage 6 must introduce material batches rather than extending the "first image wins" behavior.

## 7. Definition of done

Stage 6 is not complete when the project merely shares a Vulkan device. It is complete only when Blender displays Hamun's rendered result from a GPU-resident texture, with graph-coordinated synchronization, no per-frame CPU readback/re-upload, correct multi-material behavior, independent viewports, and a clean Vulkan validation log.
