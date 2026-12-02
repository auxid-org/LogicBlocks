// LogicBlocks: The Visual Logic Engine
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
// Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
//
// This source code is licensed under the Apache License, Version 2.0.
// A copy of this license is included in the LICENSE file at the root of this project,
// and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.

#include <auxid/macros.hpp>

#include <cstdio>

#include <emscripten.h>
#include <webgpu/webgpu.h>

import auxid;
import logicblocks;

using namespace au;
using namespace lb;
using namespace iavis;

namespace
{
  auto create_canvas_surface(void *instance, void *user_data) -> void *
  {
    const auto *selector = static_cast<const char *>(user_data);
    WGPUEmscriptenSurfaceSourceCanvasHTMLSelector src = WGPU_EMSCRIPTEN_SURFACE_SOURCE_CANVAS_HTML_SELECTOR_INIT;
    src.selector = WGPUStringView{selector, WGPU_STRLEN};
    WGPUSurfaceDescriptor desc = WGPU_SURFACE_DESCRIPTOR_INIT;
    desc.nextInChain = &src.chain;
    return wgpuInstanceCreateSurface(static_cast<WGPUInstance>(instance), &desc);
  }
} // namespace

extern "C"
{
  EMSCRIPTEN_KEEPALIVE auto lb_resize(f32 fb_w, f32 fb_h, f32 dpr) -> void
  {
    if (!g_app)
      return;
    g_app->camera.set_viewport(fb_w / dpr, fb_h / dpr, dpr);
    g_app->canvas.resize(fb_w, fb_h);
  }

  EMSCRIPTEN_KEEPALIVE auto lb_pointer_down(f32 sx, f32 sy, u32 shift) -> void
  {
    App &a = *g_app;
    Scene2D &s = a.scene;
    a.last_x = sx;
    a.last_y = sy;
    const u32 hit = card_at(sx, sy);
    if (hit == INVALID_INDEX)
    {
      if (shift == 0u)
        s.clear_selection();
      a.panning = true;
      return;
    }
    a.last_clicked = hit;
    if (shift != 0u)
    {
      s.toggle_selected(hit);
      return;
    }
    if (!s.is_selected(hit))
      s.select_only(hit);
    s.primary = hit;
    a.dragging = true;
  }

  EMSCRIPTEN_KEEPALIVE auto lb_pointer_move(f32 sx, f32 sy) -> void
  {
    App &a = *g_app;
    Scene2D &s = a.scene;
    const f32 dx = sx - a.last_x;
    const f32 dy = sy - a.last_y;
    a.last_x = sx;
    a.last_y = sy;
    if (a.dragging)
    {
      const f32 wdx = dx / a.camera.zoom;
      const f32 wdy = dy / a.camera.zoom;
      for (u32 card : s.selection)
        s.move_card(card, s.cards[card].x + wdx, s.cards[card].y + wdy);
      return;
    }
    if (a.panning)
    {
      a.camera.pan_screen_delta(dx, dy);
      return;
    }
    a.hovered = card_at(sx, sy);
  }

  EMSCRIPTEN_KEEPALIVE auto lb_pointer_up() -> void
  {
    g_app->dragging = false;
    g_app->panning = false;
  }

  EMSCRIPTEN_KEEPALIVE auto lb_wheel(f32 sx, f32 sy, f32 factor) -> void
  {
    g_app->camera.zoom_at_screen(sx, sy, factor);
  }

  // Adds a card centred on the point, wired from the last clicked card if it's still there.
  EMSCRIPTEN_KEEPALIVE auto lb_add_card(f32 sx, f32 sy) -> void
  {
    App &a = *g_app;
    Scene2D &s = a.scene;
    if (card_at(sx, sy) != INVALID_INDEX)
      return; // double-click on a card: nothing to add
    const u32 from = a.last_clicked;
    const f32 wx = a.camera.screen_to_world_x(sx) - CARD_W * 0.5f;
    const f32 wy = a.camera.screen_to_world_y(sy) - CARD_H * 0.5f;
    const u32 card = add_card(wx, wy, rgba(26, 188, 156), 0u);
    if (s.is_card_live(from))
      s.add_connector(s.cards[from].marker_start + 1u, s.cards[card].marker_start, rgba(255, 200, 90));
    s.select_only(card);
    a.last_clicked = card; // double-click again to grow a chain
  }

  // Hides every selected card with its connectors (Scene2D keeps them for restore_card).
  EMSCRIPTEN_KEEPALIVE auto lb_delete_selected() -> void
  {
    Scene2D &s = g_app->scene;
    const Vec<u32> doomed = s.selection;
    for (u32 card : doomed)
      s.hide_card(card);
    g_app->hovered = INVALID_INDEX;
  }

  // [status, lod, zoom * 1000, visible cards, glyphs, clusters, selected, cards, pending, text cache hits]
  EMSCRIPTEN_KEEPALIVE auto lb_stats(u32 *out) -> void
  {
    App &a = *g_app;
    const bool lod0 = a.camera.compute_lod() == LodLevel::Lod0_Full;
    out[0] = static_cast<u32>(a.canvas.status() + 1);
    out[1] = static_cast<u32>(a.camera.compute_lod());
    out[2] = static_cast<u32>(a.camera.zoom * 1000.0f);
    out[3] = lod0 ? static_cast<u32>(a.visible.size()) : 0u;
    out[4] = static_cast<u32>(a.glyphs.size());
    out[5] = static_cast<u32>(a.clusters.size());
    out[6] = static_cast<u32>(a.scene.selection.size());
    out[7] = a.scene.card_count();
    out[8] = static_cast<u32>(a.scene.index.pending_items().size());
    out[9] = a.text.last_hits;
  }

  EMSCRIPTEN_KEEPALIVE auto lb_alloc(usize n) -> u8 *
  {
    // SAFETY: matched by lb_free.
    return static_cast<u8 *>(memory::HeapAllocator::alloc(n));
  }

  EMSCRIPTEN_KEEPALIVE auto lb_free(u8 *ptr) -> void
  {
    // SAFETY: ptr came from lb_alloc.
    memory::HeapAllocator::free(ptr);
  }

  EMSCRIPTEN_KEEPALIVE auto lb_initialize(const char *canvas_selector, u32 fb_width, u32 fb_height, f32 css_width,
                                          f32 css_height, float dpr) -> void
  {
    if (g_app)
      return;

    g_app = new App();
    g_app->start_ms = emscripten_get_now();
    g_app->camera.set_viewport(css_width, css_height, dpr);
    // Start close in on the top-left corner so the labels are readable; zoom out for LOD 1 / 2.
    g_app->camera.zoom = 0.8f;
    g_app->camera.origin_x = -60.0;
    g_app->camera.origin_y = -90.0;
    build_scene();

    g_canvas_selector = String(canvas_selector);

    const Canvas2DInitInfo info{
        .app_name = "logicblocks-sandbox-example",
        .framebuffer_width = fb_width,
        .framebuffer_height = fb_height,
        .validation_enabled = true,
        .surface_callback = create_canvas_surface,
        .surface_user_data = g_canvas_selector.data(),
    };
    g_app->canvas.init_async(info);

    emscripten_set_main_loop(frame, 0, 0);
  }
} // extern "C"

int main()
{
  auxid::initialize_main_thread();
  return 0;
}
