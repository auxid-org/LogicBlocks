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
#include <cstring>

#include <emscripten.h>
#include <webgpu/webgpu.h>

import auxid;
import logicblocks;

using namespace au;
using namespace lb;

namespace
{
  memory::Box<Engine> g_engine;
  // Canvas2D reads the selector from the surface callback, after lb_initialize returns.
  String g_canvas_selector{};

  auto create_canvas_surface(void *instance, void *user_data) -> void *
  {
    const auto *selector = static_cast<const char *>(user_data);
    WGPUEmscriptenSurfaceSourceCanvasHTMLSelector src = WGPU_EMSCRIPTEN_SURFACE_SOURCE_CANVAS_HTML_SELECTOR_INIT;
    src.selector = WGPUStringView{selector, WGPU_STRLEN};
    WGPUSurfaceDescriptor desc = WGPU_SURFACE_DESCRIPTOR_INIT;
    desc.nextInChain = &src.chain;
    return wgpuInstanceCreateSurface(static_cast<WGPUInstance>(instance), &desc);
  }

  auto frame() -> void
  {
    if (!g_engine->on_frame())
      emscripten_cancel_main_loop();
  }
} // namespace

extern "C"
{
  EMSCRIPTEN_KEEPALIVE auto lb_resize(f32 fb_w, f32 fb_h, f32 dpr) -> void
  {
    if (g_engine)
      g_engine->resize(fb_w, fb_h, dpr);
  }

  EMSCRIPTEN_KEEPALIVE auto lb_pointer_down(f32 sx, f32 sy, u32 shift) -> void
  {
    if (g_engine)
      g_engine->pointer_down(sx, sy, shift != 0u);
  }

  EMSCRIPTEN_KEEPALIVE auto lb_pointer_move(f32 sx, f32 sy) -> void
  {
    if (g_engine)
      g_engine->pointer_move(sx, sy);
  }

  EMSCRIPTEN_KEEPALIVE auto lb_pointer_up(f32 sx, f32 sy) -> void
  {
    if (g_engine)
      g_engine->pointer_up(sx, sy);
  }

  EMSCRIPTEN_KEEPALIVE auto lb_wheel(f32 sx, f32 sy, f32 factor) -> void
  {
    if (g_engine)
      g_engine->wheel(sx, sy, factor);
  }

  EMSCRIPTEN_KEEPALIVE auto lb_double_click(f32 sx, f32 sy) -> u32
  {
    return g_engine ? g_engine->double_click(sx, sy) : INVALID_INDEX;
  }

  EMSCRIPTEN_KEEPALIVE auto lb_add_card(f32 sx, f32 sy) -> void
  {
    if (g_engine)
      (void)g_engine->double_click(sx, sy);
  }

  EMSCRIPTEN_KEEPALIVE auto lb_delete_selected() -> void
  {
    if (g_engine)
      g_engine->delete_selected();
  }

  EMSCRIPTEN_KEEPALIVE auto lb_undo() -> void
  {
    if (g_engine)
      (void)g_engine->undo();
  }

  EMSCRIPTEN_KEEPALIVE auto lb_redo() -> void
  {
    if (g_engine)
      (void)g_engine->redo();
  }

  EMSCRIPTEN_KEEPALIVE auto lb_cancel() -> void
  {
    if (g_engine)
      g_engine->cancel();
  }

  EMSCRIPTEN_KEEPALIVE auto lb_node_value(u32 node, u8 *out, u32 cap) -> u32
  {
    if (!g_engine)
      return 0u;
    const StringView val = g_engine->node_value(node);
    const u32 len = static_cast<u32>(val.size());
    if (out && cap > 0u)
    {
      const u32 copy_len = (len < cap - 1u) ? len : (cap - 1u);
      if (copy_len > 0u)
        std::memcpy(out, val.data(), copy_len);
      out[copy_len] = 0u;
    }
    return len;
  }

  EMSCRIPTEN_KEEPALIVE auto lb_set_value(u32 node, const char *text) -> u32
  {
    if (!g_engine || !text)
      return 0u;
    const StringView sv = text;
    return g_engine->set_value(node, sv) ? 1u : 0u;
  }

  // [status, lod, zoom * 1000, visible cards, glyphs, clusters, selected, cards, pending, text cache hits]
  EMSCRIPTEN_KEEPALIVE auto lb_stats(u32 *out) -> void
  {
    if (!g_engine)
      return;
    const EngineStats st = g_engine->stats();
    out[0] = static_cast<u32>(st.canvas_status + 1);
    out[1] = static_cast<u32>(st.lod);
    out[2] = static_cast<u32>(st.zoom * 1000.0f);
    out[3] = st.visible_cards;
    out[4] = st.glyphs;
    out[5] = st.clusters;
    out[6] = st.selected;
    out[7] = st.cards;
    out[8] = st.pending;
    out[9] = st.text_cache_hits;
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
                                          f32 css_height, f32 dpr) -> void
  {
    if (g_engine)
      return;

    g_canvas_selector = String(canvas_selector);
    const iavis::Canvas2DInitInfo info{
        .app_name = "logicblocks-sandbox-example",
        .framebuffer_width = fb_width,
        .framebuffer_height = fb_height,
        .validation_enabled = true,
        .surface_callback = create_canvas_surface,
        .surface_user_data = g_canvas_selector.data(),
    };

    auto engine = Engine::create(info, css_width, css_height, dpr);
    if (!engine)
    {
      std::printf("LogicBlocks: Engine::create failed\n");
      return;
    }
    g_engine = std::move(*engine);

    emscripten_set_main_loop(frame, 0, 0);
  }
} // extern "C"

int main()
{
  auxid::initialize_main_thread();
  return 0;
}
