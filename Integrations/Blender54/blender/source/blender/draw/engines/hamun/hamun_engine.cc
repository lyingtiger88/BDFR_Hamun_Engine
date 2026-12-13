/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Hamun native Vulkan viewport - stage 1: GPU triangle proof + RGBA bridge. */

#include "RE_engine.h"
#include "BLT_translation.hh"
#include "BKE_context.hh"
#include "BKE_object.hh"
#include "BKE_mesh.hh"
#include "BKE_mesh_wrapper.hh"
#include "BKE_attribute.hh"
#include "BKE_customdata.hh"
#include "BKE_image.hh"
#include "BKE_material.hh"
#include "BKE_node_legacy_types.hh"
#include "DEG_depsgraph_query.hh"
#include "DNA_object_types.h"
#include "DNA_mesh_types.h"
#include "DNA_material_types.h"
#include "DNA_node_types.h"
#include "DNA_image_types.h"
#include "DNA_view3d_types.h"
#include "BLI_math_matrix.hh"
#include "BLI_math_vector.hh"
#include "DNA_screen_types.h"
#include "GPU_immediate.hh"
#include "GPU_matrix.hh"
#include "GPU_shader.hh"
#include "GPU_shader_builtin.hh"
#include "GPU_state.hh"
#include "GPU_texture.hh"
#include "GPU_texture_pool.hh"
#include "GPU_vertex_format.hh"
#include "IMB_imbuf.hh"
#include "IMB_imbuf_types.hh"

#include <windows.h>
#include <cstdio>
#include <cstdint>
#include <vector>
#include <cstring>
#include <algorithm>
#include <cmath>
#include <chrono>
#include <unordered_map>

namespace blender {

using HamunGpuRenderFn = int (*)(uint32_t, uint32_t, uint8_t *, uint64_t,
                                const float *, uint32_t, const uint32_t *, uint32_t,
                                const float *, const float *, uint32_t, const float *,
                                char *, uint32_t);
using HamunGpuRenderTexturedFn = int (*)(uint32_t, uint32_t, uint8_t *, uint64_t,
                                        const float *, uint32_t, const uint32_t *, uint32_t,
                                        const float *, const float *, uint32_t, const float *,
                                        const float *, const uint8_t *, uint32_t, uint32_t,
                                        char *, uint32_t, uint32_t, float, float);

static HMODULE hamun_renderer_dll = nullptr;
static HamunGpuRenderFn hamun_render_function = nullptr;
static HamunGpuRenderTexturedFn hamun_render_textured_function = nullptr;
static bool hamun_load_attempted = false;
/* Stage 4.3: each Blender 3D View region needs its own CPU image, camera
 * state, and render throttle. TexturePool remains owned by the active GPU
 * context; only CPU-side data is cached here. */
static constexpr auto HAMUN_MIN_FRAME_INTERVAL = std::chrono::milliseconds(33);
constexpr uint32_t HAMUN_PREVIEW_W = 512;
constexpr uint32_t HAMUN_PREVIEW_H = 512;
static constexpr size_t HAMUN_MAX_VIEW_CACHES = 8;
static uint64_t hamun_scene_revision = 1;
static uint64_t hamun_view_use_counter = 0;

struct HamunViewportFrame {
  bool valid = false;
  bool last_edit_mode = false;
  float last_view_projection[16] = {};
  uint64_t seen_scene_revision = 0;
  uint64_t last_used = 0;
  std::chrono::steady_clock::time_point last_render_attempt{};
  std::vector<uint8_t> rgba;
};

static std::unordered_map<const ARegion *, HamunViewportFrame> hamun_view_frames;

/* Bound cache memory to at most eight region-sized RGBA images. We never
 * dereference stored region pointers; Blender owns their lifetimes. */
static HamunViewportFrame &hamun_view_frame_for(const ARegion *region)
{
  const auto found = hamun_view_frames.find(region);
  if (found != hamun_view_frames.end()) {
    found->second.last_used = ++hamun_view_use_counter;
    return found->second;
  }
  if (hamun_view_frames.size() >= HAMUN_MAX_VIEW_CACHES) {
    auto oldest = hamun_view_frames.begin();
    for (auto it = hamun_view_frames.begin(); it != hamun_view_frames.end(); ++it) {
      if (it->second.last_used < oldest->second.last_used) {
        oldest = it;
      }
    }
    hamun_view_frames.erase(oldest);
  }
  auto &frame = hamun_view_frames[region];
  frame.last_used = ++hamun_view_use_counter;
  fprintf(stderr, "[HAMUN][view] registered viewport=%p cached=%zu\n",
          static_cast<const void *>(region), hamun_view_frames.size());
  return frame;
}

static void hamun_load_renderer()
{
  if (hamun_load_attempted) {
    return;
  }
  hamun_load_attempted = true;

  hamun_renderer_dll = LoadLibraryW(L"HamunRenderer.dll");
  if (hamun_renderer_dll == nullptr) {
    fprintf(stderr, "[HAMUN] LoadLibrary failed (Windows error %lu)\n", GetLastError());
    return;
  }
  hamun_render_textured_function = reinterpret_cast<HamunGpuRenderTexturedFn>(
      GetProcAddress(hamun_renderer_dll, "hamun_gpu_viewport_render_shadow_textured"));
  hamun_render_function = reinterpret_cast<HamunGpuRenderFn>(
      GetProcAddress(hamun_renderer_dll, "hamun_gpu_viewport_render"));
  if (hamun_render_textured_function == nullptr && hamun_render_function == nullptr) {
    fprintf(stderr, "[HAMUN] GPU render entry point missing (Windows error %lu)\n", GetLastError());
    return;
  }
  fprintf(stderr, "[HAMUN] Native Vulkan DLL bridge ready (textured=%d)\n",
          int(hamun_render_textured_function != nullptr));
}

static void hamun_view_update(RenderEngine * /*engine*/,
                              const bContext * /*context*/,
                              Depsgraph * /*depsgraph*/)
{
  hamun_load_renderer();
  /* Blender reports scene/depsgraph changes through this callback. */
  ++hamun_scene_revision;
  if (hamun_scene_revision == 0) {
    /* On wraparound, invalidate every cached frame. */
    hamun_scene_revision = 1;
    for (auto &item : hamun_view_frames) {
      item.second.seen_scene_revision = 0;
    }
  }
}

/* Stage 5 image bridge: stream one image to the versioned single-texture
 * Vulkan ABI. Oversized photos must NOT silently fall back to white: resample
 * only the preview copy, without modifying Blender's original image buffer.
 * Multi-material selection still requires a future per-material draw ABI. */
static bool hamun_copy_material_image(Object *ob,
                                      std::vector<uint8_t> &rgba,
                                      uint32_t &width,
                                      uint32_t &height)
{
  if (ob == nullptr || ob->totcol <= 0) {
    return false;
  }
  static unsigned long long image_checks = 0;
  for (int material_index = 0; material_index < ob->totcol; ++material_index) {
    Material *material = BKE_object_material_get(ob, short(material_index + 1));
    if (material == nullptr || material->nodetree == nullptr) {
      continue;
    }
    for (bNode &node : material->nodetree->nodes) {
      if (node.type_legacy != SH_NODE_TEX_IMAGE || node.id == nullptr ||
          node.storage == nullptr) {
        continue;
      }
      Image *image = reinterpret_cast<Image *>(node.id);
      NodeTexImage *image_node = static_cast<NodeTexImage *>(node.storage);
      ++image_checks;
      const bool log_image = image_checks == 1 || (image_checks % 120) == 0;
      void *lock = nullptr;
      ImBuf *ibuf = BKE_image_acquire_ibuf(image, &image_node->iuser, &lock);
      if (ibuf == nullptr) {
        if (log_image) {
          fprintf(stderr, "[HAMUN][image] '%s': no image buffer; check file path/load\n",
                  image->id.name + 2);
        }
        BKE_image_release_ibuf(image, ibuf, lock);
        continue;
      }
      const bool valid_size = ibuf->x > 0 && ibuf->y > 0;
      if (valid_size && ibuf->byte_buffer.data == nullptr &&
          ibuf->float_buffer.data != nullptr) {
        IMB_byte_from_float(ibuf);
      }
      if (!valid_size || ibuf->byte_buffer.data == nullptr) {
        if (log_image) {
          fprintf(stderr, "[HAMUN][image] '%s': invalid %dx%d or missing RGBA8 pixels\n",
                  image->id.name + 2, ibuf->x, ibuf->y);
        }
        BKE_image_release_ibuf(image, ibuf, lock);
        continue;
      }
      constexpr uint32_t max_preview_dimension = 2048;
      const uint32_t source_width = uint32_t(ibuf->x);
      const uint32_t source_height = uint32_t(ibuf->y);
      const double scale = std::min(
          1.0,
          std::min(double(max_preview_dimension) / source_width,
                   double(max_preview_dimension) / source_height));
      width = std::max(1u, uint32_t(double(source_width) * scale));
      height = std::max(1u, uint32_t(double(source_height) * scale));
      rgba.resize(size_t(width) * size_t(height) * 4);
      const uint8_t *source_pixels = ibuf->byte_buffer.data;
      if (width == source_width && height == source_height) {
        std::memcpy(rgba.data(), source_pixels, rgba.size());
      }
      else {
        /* Bilinear resampling in byte space is sufficient for the preview
         * path; color-managed filtering is left for the material pipeline. */
        for (uint32_t y = 0; y < height; ++y) {
          const float sy = (float(y) + 0.5f) * float(source_height) / float(height) - 0.5f;
          const float y_clamped = std::clamp(sy, 0.0f, float(source_height - 1));
          const uint32_t y0 = uint32_t(y_clamped);
          const uint32_t y1 = std::min(y0 + 1, source_height - 1);
          const float fy = y_clamped - float(y0);
          for (uint32_t x = 0; x < width; ++x) {
            const float sx = (float(x) + 0.5f) * float(source_width) / float(width) - 0.5f;
            const float x_clamped = std::clamp(sx, 0.0f, float(source_width - 1));
            const uint32_t x0 = uint32_t(x_clamped);
            const uint32_t x1 = std::min(x0 + 1, source_width - 1);
            const float fx = x_clamped - float(x0);
            const size_t p00 = (size_t(y0) * source_width + x0) * 4;
            const size_t p10 = (size_t(y0) * source_width + x1) * 4;
            const size_t p01 = (size_t(y1) * source_width + x0) * 4;
            const size_t p11 = (size_t(y1) * source_width + x1) * 4;
            const size_t dst = (size_t(y) * width + x) * 4;
            for (int channel = 0; channel < 4; ++channel) {
              const float top = float(source_pixels[p00 + channel]) * (1.0f - fx) +
                                float(source_pixels[p10 + channel]) * fx;
              const float bottom = float(source_pixels[p01 + channel]) * (1.0f - fx) +
                                   float(source_pixels[p11 + channel]) * fx;
              rgba[dst + channel] = uint8_t(std::clamp(
                  top * (1.0f - fy) + bottom * fy + 0.5f, 0.0f, 255.0f));
            }
          }
        }
      }
      if (log_image) {
        const size_t first = 0;
        const size_t center = (size_t(height / 2) * width + width / 2) * 4;
        fprintf(stderr,
                "[HAMUN][image] '%s' source=%ux%u preview=%ux%u "
                "pixel0=%u,%u,%u pixelCenter=%u,%u,%u\n",
                image->id.name + 2, source_width, source_height, width, height,
                unsigned(rgba[first]), unsigned(rgba[first + 1]), unsigned(rgba[first + 2]),
                unsigned(rgba[center]), unsigned(rgba[center + 1]),
                unsigned(rgba[center + 2]));
      }
      BKE_image_release_ibuf(image, ibuf, lock);
      return true;
    }
  }
  return false;
}

/* Stage 3: accumulate all visible evaluated meshes in one indexed stream.
 * Keep edit-mode evaluation, per-object transforms and a global triangle budget. */
static bool hamun_make_scene_frame(const bContext *context,
                                   Depsgraph *depsgraph,
                                   std::vector<uint8_t> &rgba)
{
  if (hamun_render_function == nullptr || depsgraph == nullptr || context == nullptr) {
    return false;
  }
  const ARegion *region = CTX_wm_region(context);
  if (region == nullptr || region->regiondata == nullptr) {
    fprintf(stderr, "[HAMUN] Stage2: viewport region unavailable\n");
    return false;
  }
  const RegionView3D *rv3d = static_cast<const RegionView3D *>(region->regiondata);

  /* Reuse the CPU-side staging capacity across redraws. This is safe because
   * the native bridge consumes the arrays synchronously before returning.
   * Keep separate storage for each thread to avoid cross-viewport races. */
  static thread_local std::vector<float> positions;
  static thread_local std::vector<uint32_t> indices;
  static thread_local std::vector<float> face_normals;
  static thread_local std::vector<float> vertex_uv;
  static thread_local std::vector<uint8_t> texture_rgba;
  static thread_local uint32_t texture_width = 1;
  static thread_local uint32_t texture_height = 1;
  positions.clear();
  indices.clear();
  face_normals.clear();
  vertex_uv.clear();
  texture_rgba.clear();
  texture_width = 1;
  texture_height = 1;
  bool have_texture = false;
  const size_t max_triangles = 20000; /* Global safety budget, across objects. */
  size_t rendered_objects = 0;
  size_t skipped_objects = 0;
  size_t accepted_triangles = 0;
  bool limit_reached = false;

  DEGObjectIterSettings iter_settings{};
  iter_settings.depsgraph = depsgraph;
  iter_settings.flags = DEG_ITER_OBJECT_FLAG_LINKED_DIRECTLY |
                        DEG_ITER_OBJECT_FLAG_LINKED_VIA_SET |
                        DEG_ITER_OBJECT_FLAG_VISIBLE;

  DEG_OBJECT_ITER_BEGIN (&iter_settings, ob) {
    if (ob->type != OB_MESH) {
      continue;
    }
    /* Edit-mode geometry is evaluated separately from the object-mode Mesh.
     * Read Blender's final edit-mode evaluation instead of the stale object data.
     * Mesh wrappers may still be backed by BMesh: materialize their arrays before
     * requesting vert_positions() and corner_tris(). */
    const bool is_edit_object = (ob->mode & OB_MODE_EDIT) != 0;
    const Mesh *mesh = is_edit_object ? BKE_object_get_editmesh_eval_final(ob) :
                                        BKE_object_get_evaluated_mesh(ob);
    if (mesh == nullptr && is_edit_object) {
      mesh = BKE_object_get_editmesh_eval_cage(ob);
    }
    if (mesh == nullptr) {
      continue;
    }
    if (is_edit_object) {
      BKE_mesh_wrapper_ensure_mdata(const_cast<Mesh *>(mesh));
    }

    const Span<float3> verts = mesh->vert_positions();
    const Span<int> corner_verts = mesh->corner_verts();
    const Span<int3> triangles = mesh->corner_tris();
    const char *uv_name = CustomData_get_active_layer_name(&mesh->corner_data, CD_PROP_FLOAT2);
    const auto uv_attribute = mesh->attributes().lookup<float2>(
        uv_name != nullptr ? uv_name : "", bke::AttrDomain::Corner);
    if (!have_texture) {
      have_texture = hamun_copy_material_image(ob, texture_rgba, texture_width, texture_height);
    }
    if (verts.is_empty() || triangles.is_empty()) {
      continue;
    }
    /* C ABI is one combined triangle stream. Reserve by total, not per mesh. */
    const size_t remaining = max_triangles - accepted_triangles;
    if (remaining == 0) {
      limit_reached = true;
      break;
    }
    const size_t tri_count = std::min(size_t(triangles.size()), remaining);
    const size_t triangles_before = indices.size() / 3;
    positions.reserve(positions.size() + tri_count * 9);
    indices.reserve(indices.size() + tri_count * 3);
    face_normals.reserve(face_normals.size() + tri_count * 3);
    for (size_t tri_id = 0; tri_id < tri_count; ++tri_id) {
      const int3 tri = triangles[tri_id];
      const int corners[3] = {tri[0], tri[1], tri[2]};
      float3 world[3];
      bool valid = true;
      for (int k = 0; k < 3; ++k) {
        const int c = corners[k];
        if (c < 0 || c >= corner_verts.size()) { valid = false; break; }
        const int v = corner_verts[c];
        if (v < 0 || v >= verts.size()) { valid = false; break; }
        world[k] = math::transform_point(ob->object_to_world(), verts[v]);
      }
      if (!valid) { continue; }
      const float3 e1 = world[1] - world[0];
      const float3 e2 = world[2] - world[0];
      float3 normal = math::cross(e1, e2);
      const float length = math::length(normal);
      if (length > 1.0e-12f) { normal /= length; }
      else { normal = float3(0.0f, 0.0f, 1.0f); }
      const uint32_t base = uint32_t(positions.size() / 3);
      for (int k = 0; k < 3; ++k) {
        positions.push_back(world[k].x);
        positions.push_back(world[k].y);
        positions.push_back(world[k].z);
        const int corner = corners[k];
        const float2 uv = (uv_attribute && corner >= 0 &&
                           corner < uv_attribute.varray.size()) ?
                              uv_attribute.varray[corner] : float2(0.0f, 0.0f);
        vertex_uv.push_back(uv.x);
        vertex_uv.push_back(uv.y);
        indices.push_back(base + uint32_t(k));
      }
      face_normals.push_back(normal.x);
      face_normals.push_back(normal.y);
      face_normals.push_back(normal.z);
    }
    const size_t triangles_added = indices.size() / 3 - triangles_before;
    accepted_triangles += triangles_added;
    if (triangles_added > 0) {
      ++rendered_objects;
    }
    else {
      ++skipped_objects;
    }
    if (tri_count < size_t(triangles.size()) || accepted_triangles >= max_triangles) {
      limit_reached = true;
      break;
    }
  }
  DEG_OBJECT_ITER_END;
  static unsigned long long scene_log_counter = 0;
  ++scene_log_counter;
  if ((scene_log_counter % 30) == 1 || limit_reached) {
    fprintf(stderr,
            "[HAMUN][stage3] objects=%zu triangles=%zu skipped=%zu capped=%d\n",
            rendered_objects, accepted_triangles, skipped_objects, int(limit_reached));
  }
  if (indices.empty()) {
    fprintf(stderr, "[HAMUN][stage3] no visible triangles found\n");
    rgba.clear();
    return false;
  }

  float view_projection[16];
  std::memcpy(view_projection, rv3d->persmat, sizeof(view_projection));
  /* 12 floats: type, xyz position, xyz direction, RGB, energy, range. */
  const float sun[12] = {0.0f, 0.0f, 0.0f, 2.0f,
                         0.0f, 0.0f, -1.0f,
                         1.0f, 0.85f, 0.40f, 2.0f, 20.0f};
  rgba.resize(size_t(HAMUN_PREVIEW_W) * HAMUN_PREVIEW_H * 4);
  char error[1024] = {};
  const auto hamun_gpu_begin = std::chrono::steady_clock::now();
  /* Diagnostic summary at a controlled cadence, so an absent image or
   * older DLL is easy to identify without spamming one log per GPU frame. */
  static unsigned long long hamun_texture_probe_frames = 0;
  ++hamun_texture_probe_frames;
  if ((hamun_texture_probe_frames % 60) == 1) {
    fprintf(stderr,
            "[HAMUN][stage5] textured_export=%d image=%d size=%ux%u "
            "uv=%zu vertices=%zu objects=%zu\n",
            int(hamun_render_textured_function != nullptr), int(have_texture),
            texture_width, texture_height, vertex_uv.size() / 2,
            positions.size() / 3, rendered_objects);
  }
  int ok = 0;
  if (hamun_render_textured_function != nullptr) {
    static const uint8_t white_texel[4] = {255, 255, 255, 255};
    const uint8_t *texture_pixels = have_texture ? texture_rgba.data() : white_texel;
    ok = hamun_render_textured_function(
        HAMUN_PREVIEW_W, HAMUN_PREVIEW_H, rgba.data(), uint64_t(rgba.size()),
        positions.data(), uint32_t(positions.size() / 3),
        indices.data(), uint32_t(indices.size()),
        view_projection, sun, 1, face_normals.data(),
        vertex_uv.data(), texture_pixels, texture_width, texture_height,
        error, uint32_t(sizeof(error)), 1024, 1.0f, 1.0f);
  }
  else if (hamun_render_function != nullptr) {
    ok = hamun_render_function(HAMUN_PREVIEW_W, HAMUN_PREVIEW_H,
                               rgba.data(), uint64_t(rgba.size()),
                               positions.data(), uint32_t(positions.size() / 3),
                               indices.data(), uint32_t(indices.size()),
                               view_projection, sun, 1, face_normals.data(),
                               error, uint32_t(sizeof(error)));
  }
  const auto hamun_gpu_end = std::chrono::steady_clock::now();
  static unsigned long long hamun_perf_frames = 0;
  ++hamun_perf_frames;
  const auto hamun_gpu_ms = std::chrono::duration<double, std::milli>(
      hamun_gpu_end - hamun_gpu_begin).count();
  if (hamun_gpu_ms > 50.0 || (hamun_perf_frames % 30) == 1) {
    fprintf(stderr, "[HAMUN][perf] VulkanDLL=%.2f ms frame=%llu\n",
            hamun_gpu_ms, hamun_perf_frames);
  }
  if (!ok) {
    fprintf(stderr, "[HAMUN] Stage2 GPU render failed: %s\n",
            error[0] ? error : "unknown");
    rgba.clear();
    return false;
  }
  /* Stage 3 success; object and triangle counts are logged periodically above. */
  return true;
}


/* Stage 6.1: GPU-native proof path.
 * This path deliberately uses Blender's active GPU backend and immediate
 * geometry submission. It does not create a second Vulkan device, read pixels
 * back from the GPU, or upload a CPU framebuffer. Geometry is still streamed
 * from the evaluated depsgraph on the CPU; persistent GPU mesh buffers and
 * render-graph integration are later Stage 6 milestones. */
static bool hamun_stage6_native_gpu_enabled()
{
  wchar_t value[8] = {};
  const DWORD length = GetEnvironmentVariableW(
      L"HAMUN_STAGE6_NATIVE_GPU", value, DWORD(std::size(value)));
  return length > 0 && length < std::size(value) &&
         (value[0] == L'1' || value[0] == L'y' || value[0] == L'Y');
}

static bool hamun_draw_stage6_native_gpu_scene(const bContext *context,
                                                Depsgraph *depsgraph)
{
  if (context == nullptr || depsgraph == nullptr) {
    return false;
  }
  const ARegion *region = CTX_wm_region(context);
  if (region == nullptr || region->regiondata == nullptr ||
      region->winx <= 0 || region->winy <= 0) {
    return false;
  }
  const RegionView3D *rv3d = static_cast<const RegionView3D *>(region->regiondata);

  constexpr size_t max_triangles = 20000;
  size_t submitted_triangles = 0;
  size_t submitted_objects = 0;
  bool matrix_pushed = false;
  bool projection_pushed = false;
  bool program_bound = false;

  GPU_matrix_push();
  matrix_pushed = true;
  GPU_matrix_push_projection();
  projection_pushed = true;
  GPU_matrix_set(rv3d->viewmat);
  GPU_matrix_projection_set(rv3d->winmat);
  GPU_depth_test(GPU_DEPTH_LESS_EQUAL);

  GPUVertFormat *format = immVertexFormat();
  const uint position = GPU_vertformat_attr_add(
      format, "pos", gpu::VertAttrType::SFLOAT_32_32_32);
  immBindBuiltinProgram(GPU_SHADER_3D_UNIFORM_COLOR);
  program_bound = true;
  immUniformColor4f(0.28f, 0.62f, 0.94f, 1.0f);

  DEGObjectIterSettings iter_settings{};
  iter_settings.depsgraph = depsgraph;
  iter_settings.flags = DEG_ITER_OBJECT_FLAG_LINKED_DIRECTLY |
                        DEG_ITER_OBJECT_FLAG_LINKED_VIA_SET |
                        DEG_ITER_OBJECT_FLAG_VISIBLE;

  DEG_OBJECT_ITER_BEGIN (&iter_settings, ob) {
    if (ob->type != OB_MESH || submitted_triangles >= max_triangles) {
      continue;
    }
    const bool is_edit_object = (ob->mode & OB_MODE_EDIT) != 0;
    const Mesh *mesh = is_edit_object ? BKE_object_get_editmesh_eval_final(ob) :
                                        BKE_object_get_evaluated_mesh(ob);
    if (mesh == nullptr && is_edit_object) {
      mesh = BKE_object_get_editmesh_eval_cage(ob);
    }
    if (mesh == nullptr) {
      continue;
    }
    if (is_edit_object) {
      BKE_mesh_wrapper_ensure_mdata(const_cast<Mesh *>(mesh));
    }

    const Span<float3> verts = mesh->vert_positions();
    const Span<int> corner_verts = mesh->corner_verts();
    const Span<int3> triangles = mesh->corner_tris();
    if (verts.is_empty() || triangles.is_empty()) {
      continue;
    }

    const size_t remaining = max_triangles - submitted_triangles;
    const size_t triangle_count = std::min(size_t(triangles.size()), remaining);
    if (triangle_count == 0) {
      continue;
    }

    immBegin(GPU_PRIM_TRIS, uint(triangle_count * 3));
    size_t object_triangles = 0;
    for (size_t tri_id = 0; tri_id < triangle_count; ++tri_id) {
      const int3 tri = triangles[tri_id];
      const int corners[3] = {tri[0], tri[1], tri[2]};
      float3 world[3];
      bool valid = true;
      for (int k = 0; k < 3; ++k) {
        const int corner = corners[k];
        if (corner < 0 || corner >= corner_verts.size()) {
          valid = false;
          break;
        }
        const int vertex = corner_verts[corner];
        if (vertex < 0 || vertex >= verts.size()) {
          valid = false;
          break;
        }
        world[k] = math::transform_point(ob->object_to_world(), verts[vertex]);
      }
      if (!valid) {
        continue;
      }
      for (int k = 0; k < 3; ++k) {
        immVertex3f(position, world[k].x, world[k].y, world[k].z);
      }
      ++object_triangles;
    }
    immEnd();

    if (object_triangles > 0) {
      submitted_triangles += object_triangles;
      ++submitted_objects;
    }
  }
  DEG_OBJECT_ITER_END;

  if (program_bound) {
    immUnbindProgram();
  }
  /* Restore the known neutral state used by Blender's following draw passes. */
  GPU_depth_test(GPU_DEPTH_NONE);
  if (projection_pushed) {
    GPU_matrix_pop_projection();
  }
  if (matrix_pushed) {
    GPU_matrix_pop();
  }

  static unsigned long long native_gpu_frames = 0;
  ++native_gpu_frames;
  if ((native_gpu_frames % 60) == 1) {
    fprintf(stderr,
            "[HAMUN][stage6.1] Blender GPU backend draw: objects=%zu triangles=%zu "
            "frame=%llu (CPU framebuffer readback=0)\\n",
            submitted_objects, submitted_triangles, native_gpu_frames);
  }
  return submitted_triangles > 0;
}

static void hamun_view_draw(RenderEngine * /*engine*/,
                            const bContext *context,
                            Depsgraph *depsgraph)
{
  hamun_load_renderer();
  if (hamun_stage6_native_gpu_enabled()) {
    /* Opt-in Stage 6 path; Stage 5 remains the default fallback. */
    hamun_draw_stage6_native_gpu_scene(context, depsgraph);
    return;
  }
  const ARegion *region = CTX_wm_region(context);
  if (region == nullptr || region->winx <= 0 || region->winy <= 0 ||
      region->regiondata == nullptr) {
    return;
  }
  const RegionView3D *rv3d = static_cast<const RegionView3D *>(region->regiondata);
  HamunViewportFrame &frame = hamun_view_frame_for(region);
  const bool edit_mode_now = CTX_data_edit_object(context) != nullptr;
  const bool edit_mode_changed = !frame.valid ||
                                 (edit_mode_now != frame.last_edit_mode);
  bool camera_changed = !frame.valid;
  if (!camera_changed) {
    for (int i = 0; i < 16; ++i) {
      if (std::fabs(rv3d->persmat[i / 4][i % 4] -
                    frame.last_view_projection[i]) > 1.0e-6f) {
        camera_changed = true;
        break;
      }
    }
  }

  const bool scene_changed = frame.seen_scene_revision != hamun_scene_revision;
  const auto now = std::chrono::steady_clock::now();
  if ((camera_changed || edit_mode_changed || scene_changed || !frame.valid) &&
      now - frame.last_render_attempt >= HAMUN_MIN_FRAME_INTERVAL &&
      hamun_render_function != nullptr) {
    frame.last_render_attempt = now;
    const auto hamun_frame_begin = std::chrono::steady_clock::now();
    const bool hamun_frame_ok = hamun_make_scene_frame(context, depsgraph, frame.rgba);
    const auto hamun_frame_end = std::chrono::steady_clock::now();
    const double hamun_total_ms = std::chrono::duration<double, std::milli>(
        hamun_frame_end - hamun_frame_begin).count();
    if (hamun_total_ms > 50.0) {
      fprintf(stderr, "[HAMUN][perf] SceneFrame=%.2f ms viewport=%p\n",
              hamun_total_ms, static_cast<const void *>(region));
    }
    if (hamun_frame_ok) {
      std::memcpy(frame.last_view_projection, rv3d->persmat,
                  sizeof(frame.last_view_projection));
      frame.valid = true;
      frame.last_edit_mode = edit_mode_now;
      frame.seen_scene_revision = hamun_scene_revision;
    }
    else {
      frame.valid = false;
    }
  }
  if (frame.rgba.empty()) {
    return;
  }

  /* Stage 4.2: acquire a temporary texture from Blender's context-owned pool.
   * Blender keeps reusable allocations alive and handles context teardown.
   * Always upload: the acquired texture may hold data from a different caller.
   * Never store the returned pointer beyond this draw callback. */
  auto &texture_pool = gpu::TexturePool::get();
  const auto upload_begin = std::chrono::steady_clock::now();
  gpu::Texture *tex = texture_pool.acquire_texture_2d(
      int2(int(HAMUN_PREVIEW_W), int(HAMUN_PREVIEW_H)),
      1,
      gpu::TextureFormat::UNORM_8_8_8_8,
      GPU_TEXTURE_USAGE_SHADER_READ,
      "Hamun Vulkan RGBA");
  if (tex == nullptr) {
    fprintf(stderr, "[HAMUN][texture] Could not acquire pooled RGBA texture\n");
    return;
  }
  GPU_texture_update(tex, GPU_DATA_UBYTE, frame.rgba.data());
  const double upload_ms = std::chrono::duration<double, std::milli>(
      std::chrono::steady_clock::now() - upload_begin).count();
  static unsigned long long texture_draws = 0;
  ++texture_draws;
  if ((texture_draws % 120) == 1 || upload_ms > 15.0) {
    fprintf(stderr, "[HAMUN][texture] pooled upload=%.2f ms draw=%llu\n",
            upload_ms, texture_draws);
  }

  /* External-engine dispatcher already calls ED_region_pixelspace(). */
  GPUVertFormat *format = immVertexFormat();
  const uint pos = GPU_vertformat_attr_add(
      format, "pos", gpu::VertAttrType::SFLOAT_32_32_32);
  const uint uv = GPU_vertformat_attr_add(
      format, "texCoord", gpu::VertAttrType::SFLOAT_32_32);

  immBindBuiltinProgram(GPU_SHADER_3D_IMAGE);
  immBindTexture("image", tex);
  immBegin(GPU_PRIM_TRI_FAN, 4);
  immAttr2f(uv, 0.0f, 1.0f);
  immVertex3f(pos, 0.0f, 0.0f, 0.0f);
  immAttr2f(uv, 1.0f, 1.0f);
  immVertex3f(pos, float(region->winx), 0.0f, 0.0f);
  immAttr2f(uv, 1.0f, 0.0f);
  immVertex3f(pos, float(region->winx), float(region->winy), 0.0f);
  immAttr2f(uv, 0.0f, 0.0f);
  immVertex3f(pos, 0.0f, float(region->winy), 0.0f);
  immEnd();
  immUnbindProgram();
  GPU_texture_unbind(tex);
  texture_pool.release_texture(tex);
}

RenderEngineType DRW_engine_viewport_hamun_type = {
    /*next*/ nullptr,
    /*prev*/ nullptr,
    /*idname*/ "HAMUN_VULKAN",
    /*name*/ N_("HAMUN Vulkan"),
    /*flag*/ 0,
    /*update*/ nullptr,
    /*render*/ nullptr,
    /*render_frame_finish*/ nullptr,
    /*draw*/ nullptr,
    /*bake*/ nullptr,
    /*view_update*/ &hamun_view_update,
    /*view_draw*/ &hamun_view_draw,
    /*view_pause*/ nullptr,
    /*view_resume*/ nullptr,
    /*update_script_node*/ nullptr,
    /*update_render_passes*/ nullptr,
    /*update_custom_camera*/ nullptr,
    /*draw_engine*/ nullptr,
    /*rna_ext*/ {nullptr, nullptr, nullptr},
};

}  // namespace blender
