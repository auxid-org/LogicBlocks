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
#include <utility>

#include <emscripten.h>
#include <webgpu/webgpu.h>

import auxid;
import logicblocks;

#include "wasm_entry.hpp"

using namespace au;
using namespace lb;

namespace
{
  memory::Box<Engine> g_engine;
  // Canvas2D reads the selector from the surface callback, after lb_initialize returns.
  String g_canvas_selector{};
  Vec<NodeTemplate> g_host_templates{};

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

  auto copy_string_view(StringView sv, u8 *out, u32 cap) -> u32
  {
    const u32 len = static_cast<u32>(sv.size());
    if (out && cap > 0u)
    {
      const u32 copy_len = (len < cap - 1u) ? len : (cap - 1u);
      if (copy_len > 0u)
        std::memcpy(out, sv.data(), copy_len);
      out[copy_len] = 0u;
    }
    return len;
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

  EMSCRIPTEN_KEEPALIVE auto lb_group_selected() -> u32
  {
    return g_engine && g_engine->group_selected({}) ? 1 : 0;
  }

  EMSCRIPTEN_KEEPALIVE auto lb_ungroup_selected() -> u32
  {
    return g_engine && g_engine->ungroup_selected() ? 1 : 0;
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
    return copy_string_view(g_engine->node_value(node), out, cap);
  }

  EMSCRIPTEN_KEEPALIVE auto lb_set_value(u32 node, const char *text) -> u32
  {
    if (!g_engine || !text)
      return 0u;
    const StringView sv = text;
    return g_engine->set_value(node, sv) ? 1u : 0u;
  }

  EMSCRIPTEN_KEEPALIVE auto lb_graph_count() -> u32
  {
    return g_engine ? g_engine->graph_count() : 0u;
  }

  EMSCRIPTEN_KEEPALIVE auto lb_graph_name(u32 id, u8 *out, u32 cap) -> u32
  {
    if (!g_engine)
      return 0u;
    return copy_string_view(g_engine->graph_name(id), out, cap);
  }

  EMSCRIPTEN_KEEPALIVE auto lb_graph_kind(u32 id) -> u32
  {
    return g_engine ? static_cast<u32>(g_engine->graph_kind(id)) : 0u;
  }

  EMSCRIPTEN_KEEPALIVE auto lb_graph_folder(u32 graph, u8 *out, u32 cap) -> u32
  {
    if (!g_engine)
      return copy_string_view({}, out, cap);
    return copy_string_view(g_engine->project().graph_folder(graph), out, cap);
  }

  EMSCRIPTEN_KEEPALIVE auto lb_graph_key(u32 graph, u8 *out, u32 cap) -> u32
  {
    if (!g_engine)
      return copy_string_view({}, out, cap);
    return copy_string_view(g_engine->project().graph_key(graph), out, cap);
  }

  EMSCRIPTEN_KEEPALIVE auto lb_subfolder_count(const char *folder) -> u32
  {
    if (!g_engine || !folder)
      return 0u;
    const StringView sv = folder;
    return static_cast<u32>(g_engine->project().subfolders(sv).size());
  }

  EMSCRIPTEN_KEEPALIVE auto lb_subfolder_name(const char *folder, u32 i, u8 *out, u32 cap) -> u32
  {
    if (!g_engine || !folder)
      return copy_string_view({}, out, cap);
    const StringView sv = folder;
    return copy_string_view(subfolder_at(g_engine->project(), sv, i), out, cap);
  }

  EMSCRIPTEN_KEEPALIVE auto lb_folder_graph_count(const char *folder) -> u32
  {
    if (!g_engine || !folder)
      return 0u;
    const StringView sv = folder;
    return static_cast<u32>(g_engine->project().graphs_in_folder(sv).size());
  }

  EMSCRIPTEN_KEEPALIVE auto lb_folder_graph(const char *folder, u32 i) -> u32
  {
    if (!g_engine || !folder)
      return INVALID_GRAPH;
    const StringView sv = folder;
    return folder_graph_at(g_engine->project(), sv, i);
  }

  EMSCRIPTEN_KEEPALIVE auto lb_set_read_only(u32 on) -> void
  {
    if (g_engine)
      g_engine->set_read_only(on != 0u);
  }

  EMSCRIPTEN_KEEPALIVE auto lb_is_read_only() -> u32
  {
    return (g_engine && g_engine->is_read_only()) ? 1u : 0u;
  }

  EMSCRIPTEN_KEEPALIVE auto lb_active_graph() -> u32
  {
    return g_engine ? g_engine->active_graph() : INVALID_GRAPH;
  }

  EMSCRIPTEN_KEEPALIVE auto lb_open_graph(u32 id) -> u32
  {
    return (g_engine && g_engine->open_graph(id)) ? 1u : 0u;
  }

  EMSCRIPTEN_KEEPALIVE auto lb_back() -> u32
  {
    return (g_engine && g_engine->back()) ? 1u : 0u;
  }

  EMSCRIPTEN_KEEPALIVE auto lb_forward() -> u32
  {
    return (g_engine && g_engine->forward()) ? 1u : 0u;
  }

  EMSCRIPTEN_KEEPALIVE auto lb_can_back() -> u32
  {
    return (g_engine && g_engine->can_back()) ? 1u : 0u;
  }

  EMSCRIPTEN_KEEPALIVE auto lb_can_forward() -> u32
  {
    return (g_engine && g_engine->can_forward()) ? 1u : 0u;
  }

  EMSCRIPTEN_KEEPALIVE auto lb_breadcrumb(u32 *out, u32 cap) -> u32
  {
    if (!g_engine)
      return 0u;
    const Span<const GraphId> crumb = g_engine->breadcrumb();
    const u32 count = static_cast<u32>(crumb.size());
    if (out && cap > 0u)
    {
      const u32 write_count = (count < cap) ? count : cap;
      for (u32 i = 0u; i < write_count; ++i)
        out[i] = crumb[i];
    }
    return count;
  }

  EMSCRIPTEN_KEEPALIVE auto lb_usage_count() -> u32
  {
    return g_engine ? static_cast<u32>(g_engine->usages().size()) : 0u;
  }

  EMSCRIPTEN_KEEPALIVE auto lb_usage_label(u32 i, u8 *out, u32 cap) -> u32
  {
    if (!g_engine)
      return 0u;
    const Span<const CallSite> usages = g_engine->usages();
    if (i >= usages.size())
      return copy_string_view({}, out, cap);
    const CallSite site = usages[i];
    String label(g_engine->graph_name(site.graph));
    label.append(" / ");
    label.append(g_engine->node_title(site.graph, site.node));
    const StringView sv = label;
    return copy_string_view(sv, out, cap);
  }

  EMSCRIPTEN_KEEPALIVE auto lb_open_usage(u32 i) -> u32
  {
    return (g_engine && g_engine->open_usage(i)) ? 1u : 0u;
  }

  EMSCRIPTEN_KEEPALIVE auto lb_ui_version() -> u32
  {
    return g_engine ? g_engine->ui_version() : 0u;
  }

  EMSCRIPTEN_KEEPALIVE auto lb_save_project(u32 *out_len) -> u8 *
  {
    if (!g_engine)
    {
      if (out_len)
        *out_len = 0u;
      return nullptr;
    }
    Vec<u8> bytes;
    g_engine->save_project(bytes);
    const u32 len = static_cast<u32>(bytes.size());
    if (out_len)
      *out_len = len;
    if (len == 0u)
      return nullptr;
    // SAFETY: matched by lb_free.
    auto *ptr = static_cast<u8 *>(memory::HeapAllocator::alloc(len));
    if (!ptr)
    {
      if (out_len)
        *out_len = 0u;
      return nullptr;
    }
    std::memcpy(ptr, bytes.data(), len);
    return ptr;
  }

  EMSCRIPTEN_KEEPALIVE auto lb_load_project(const u8 *bytes, u32 len) -> u32
  {
    if (!g_engine || (!bytes && len > 0u))
      return 1u;
    const Span<const NodeTemplate> host_templates(g_host_templates.data(), g_host_templates.size());
    return g_engine->load_project(Span<const u8>(bytes, len), host_templates);
  }

  EMSCRIPTEN_KEEPALIVE auto lb_import_lbg(const u8 *bytes, u32 len, const char *name) -> u32
  {
    if (!g_engine || (!bytes && len > 0u) || !name)
      return 1u;
    const StringView sv = name;
    return g_engine->import_lbg(Span<const u8>(bytes, len), sv);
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

namespace lb::wasm
{
  auto set_host_templates(au::Vec<NodeTemplate> templates) -> void
  {
    g_host_templates = std::move(templates);
  }
} // namespace lb::wasm
