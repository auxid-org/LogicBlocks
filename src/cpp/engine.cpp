// LogicBlocks: The Visual Logic Engine
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
// Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
//
// This source code is licensed under the Apache License, Version 2.0.
// A copy of this license is included in the LICENSE file at the root of this project,
// and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.

module;

#include <cstdio>

module logicblocks.engine;

using namespace au;
using namespace iavis;

namespace lb
{
  namespace
  {
    auto rgba(u32 r, u32 g, u32 b, u32 a = 255u) -> u32
    {
      return r | (g << 8u) | (b << 16u) | (a << 24u);
    }

    [[nodiscard]] auto fnv1a32(StringView s) noexcept -> u32
    {
      u32 hash = 2166136261u;
      for (const char c : s)
      {
        hash ^= static_cast<u8>(c);
        hash *= 16777619u;
      }
      return hash;
    }
  } // namespace

  auto Engine::create(const Canvas2DInitInfo &info, f32 css_width, f32 css_height, f32 dpr)
      -> Result<memory::Box<Engine>>
  {
    memory::Box<Engine> engine = memory::make_box_protected<Engine>();
    engine->m_start_ns = time::monotonic_ns();
    engine->m_camera.set_viewport(css_width, css_height, dpr);
    // Start close in on the top-left corner so the labels are readable; zoom out for LOD 1 / 2.
    engine->m_camera.zoom = 0.8f;
    engine->m_camera.origin_x = -60.0;
    engine->m_camera.origin_y = -90.0;

    add_builtin_templates(engine->m_library, engine->m_types);
    if (auto res = build_demo_graph(engine->m_graph, engine->m_library, DemoLayout{}); res.is_err())
      return au::fail("Failed to build demo graph");
    // Builds the BVH over the seeded nodes in one pass instead of waiting for rebuild_if_due.
    engine->m_graph.scene().finalize();

    engine->m_canvas.init_async(info);
    return engine;
  }

  auto Engine::resize(f32 fb_width, f32 fb_height, f32 dpr) -> void
  {
    m_camera.set_viewport(fb_width / dpr, fb_height / dpr, dpr);
    m_canvas.resize(static_cast<u32>(fb_width), static_cast<u32>(fb_height));
  }

  auto Engine::pointer_down(f32 sx, f32 sy, bool shift) -> void
  {
    m_last_x = sx;
    m_last_y = sy;
    // Nodes are drawn as clusters at LOD 2, so there is nothing to pick: every press pans.
    if (m_camera.compute_lod() == LodLevel::Lod2_Cluster)
    {
      m_panning = true;
      return;
    }
    m_editor.set_zoom(m_camera.zoom);
    const f32 wx = m_camera.screen_to_world_x(sx);
    const f32 wy = m_camera.screen_to_world_y(sy);
    const Pick hit = m_editor.pick(wx, wy);
    const PointerTarget target = m_editor.pointer_down(wx, wy, shift);
    if (target == PointerTarget::Empty)
    {
      m_panning = true;
      return;
    }
    if (target == PointerTarget::Node || target == PointerTarget::Pin)
      m_last_clicked = hit.node;
  }

  auto Engine::pointer_move(f32 sx, f32 sy) -> void
  {
    const f32 dx = sx - m_last_x;
    const f32 dy = sy - m_last_y;
    m_last_x = sx;
    m_last_y = sy;
    if (m_panning)
    {
      m_camera.pan_screen_delta(dx, dy);
      return;
    }
    if (m_camera.compute_lod() == LodLevel::Lod2_Cluster && !m_editor.is_dragging_nodes() && !m_editor.wire().active)
      return;
    m_editor.set_zoom(m_camera.zoom);
    m_editor.pointer_move(m_camera.screen_to_world_x(sx), m_camera.screen_to_world_y(sy));
  }

  auto Engine::pointer_up(f32 sx, f32 sy) -> void
  {
    m_panning = false;
    m_editor.set_zoom(m_camera.zoom);
    m_editor.pointer_up(m_camera.screen_to_world_x(sx), m_camera.screen_to_world_y(sy));
  }

  auto Engine::wheel(f32 sx, f32 sy, f32 factor) -> void
  {
    m_camera.zoom_at_screen(sx, sy, factor);
  }

  auto Engine::double_click(f32 sx, f32 sy) -> NodeId
  {
    m_editor.set_zoom(m_camera.zoom);
    const f32 wx = m_camera.screen_to_world_x(sx);
    const f32 wy = m_camera.screen_to_world_y(sy);
    if (m_camera.compute_lod() == LodLevel::Lod2_Cluster)
      return INVALID_INDEX;
    const Pick hit = m_editor.pick(wx, wy);
    if (hit.target == PointerTarget::Node || hit.target == PointerTarget::Pin)
    {
      if (m_graph.node_value_type(hit.node) != ValueType::None)
        return hit.node;
      return INVALID_INDEX;
    }
    if (hit.target == PointerTarget::Empty)
      add_node_at(wx, wy);
    return INVALID_INDEX;
  }

  auto Engine::add_node_at(f32 wx, f32 wy) -> void
  {
    const u32 tmpl_count = m_library.count();
    if (tmpl_count == 0u)
      return;

    const TemplateId tid = m_next_template % tmpl_count;
    m_next_template = (tid + 1u) % tmpl_count;

    const f32 x = wx - NODE_WIDTH * 0.5f;
    const f32 y = wy - NODE_HEADER_HEIGHT * 0.5f;
    const NodeId node = m_editor.add_node(tid, x, y, m_last_clicked);
    if (node == INVALID_INDEX)
      return;

    m_graph.scene().select_only(node);
    m_last_clicked = node; // double-click again to grow a chain
  }

  auto Engine::delete_selected() -> void
  {
    (void)m_editor.delete_selection();
  }

  auto Engine::undo() -> bool
  {
    return m_editor.undo();
  }

  auto Engine::redo() -> bool
  {
    return m_editor.redo();
  }

  auto Engine::cancel() -> void
  {
    m_panning = false;
    m_editor.cancel();
  }

  auto Engine::node_value(NodeId node) const noexcept -> StringView
  {
    return m_graph.node_value(node);
  }

  auto Engine::set_value(NodeId node, StringView text) -> bool
  {
    return m_editor.set_value(node, text);
  }

  auto Engine::stats() const -> EngineStats
  {
    const auto &s = m_graph.scene();
    const LodLevel lod = m_camera.compute_lod();
    return EngineStats{
        .canvas_status = m_canvas.status(),
        .lod = lod,
        .zoom = m_camera.zoom,
        .visible_cards = lod == LodLevel::Lod0_Full ? static_cast<u32>(m_visible.size()) : 0u,
        .glyphs = static_cast<u32>(m_glyphs.size()),
        .clusters = static_cast<u32>(m_clusters.size()),
        .selected = static_cast<u32>(s.selection.size()),
        .cards = m_graph.live_node_count(),
        .pending = static_cast<u32>(s.index.pending_items().size()),
        .text_cache_hits = m_trc.last_hits,
    };
  }

  auto Engine::emit_labels(NodeId node) -> void
  {
    const Aabb2D rect = m_graph.node_rect(node);
    const bool has_error = m_graph.node_has_error(node);
    const StringView value = m_graph.node_value(node);
    const u64 error_bit = has_error ? 1ull : 0ull;
    // The cache key encodes node id, value text hash, and error flag so edits invalidate cached glyphs.
    const u64 key = (static_cast<u64>(node) << 32u) | (static_cast<u64>(fnv1a32(value) & 0x7FFFFFFFu) << 1u) | error_bit;
    m_trc.emit(node, key, rect.min_x, rect.min_y, MAX_GLYPHS, m_glyphs, [&](f32 ox, f32 oy, Vec<GlyphQuad> &out) {
      emit_text(m_graph.node_title(node), ox + 12.0f, oy + NODE_HEADER_HEIGHT * 0.5f, 13.0f, NODE_WIDTH - 24.0f,
                rgba(255u, 255u, 255u), TextAlign::Left, node, MAX_GLYPHS, out);

      const u32 pin_cnt = m_graph.node_pin_count(node);
      const f32 pin_max_w = NODE_WIDTH * 0.5f - PIN_MARGIN_X - 11.0f;
      for (u32 i = 0u; i < pin_cnt; ++i)
      {
        const PinId pin = m_graph.node_pin(node, i);
        const StringView name = m_graph.pin_name(pin);
        if (name.empty())
          continue;
        const f32 y = oy + NODE_HEADER_HEIGHT + (static_cast<f32>(m_graph.pin_row(pin)) + 0.5f) * PIN_ROW_HEIGHT;
        const bool is_out = (m_graph.pin_direction(pin) == PinDirection::Output);
        const f32 x = is_out ? (ox + NODE_WIDTH - PIN_MARGIN_X - 11.0f) : (ox + PIN_MARGIN_X + 11.0f);
        const TextAlign align = is_out ? TextAlign::Right : TextAlign::Left;
        emit_text(name, x, y, 10.5f, pin_max_w, rgba(220u, 220u, 220u), align, node, MAX_GLYPHS, out);
      }

      const ValueType vt = m_graph.node_value_type(node);
      if (vt != ValueType::None)
      {
        StringView val = value;
        if (vt == ValueType::String && val.empty())
          val = "\"\"";
        const u32 color = has_error ? rgba(255u, 120u, 120u) : rgba(255u, 255u, 255u);
        const f32 val_y = oy + (rect.max_y - rect.min_y) - NODE_BOTTOM_PAD - VALUE_ROW_HEIGHT * 0.5f;
        emit_text(val, ox + 12.0f, val_y, 11.0f, NODE_WIDTH - 24.0f, color, TextAlign::Left, node, MAX_GLYPHS, out);
      }
    });
  }

  auto Engine::on_frame() -> bool
  {
    if (m_canvas.status() == -1)
    {
      std::printf("Canvas2D failed: %s\n", m_canvas.last_error());
      return false;
    }
    if (m_canvas.status() != 1)
      return true; // still initializing (init_async)

    auto &s = m_graph.scene();
    const bool dragging = m_editor.is_dragging_nodes();
    // Fold added / hidden cards into a fresh BVH once edits settle (never mid-drag).
    s.index.rebuild_if_due(s.card_items(), s.card_count(), dragging, time::monotonic_ns());

    const LodLevel lod = m_camera.compute_lod();
    const Aabb2D frustum = m_camera.visible_bounds(24.0f);
    m_glyphs.clear();
    m_clusters.clear();
    m_trc.begin_frame(m_generation);
    if (lod == LodLevel::Lod0_Full)
    {
      s.index.query_frustum(frustum, 2000u, s.card_items(), m_visible);
      for (u32 idx : m_visible)
        emit_labels(idx);
    }
    else if (lod == LodLevel::Lod2_Cluster)
    {
      s.index.query_lod2_clusters(frustum, m_camera.zoom, 18.0f, Canvas2D::MAX_CLUSTERS, s.card_items(), m_clusters);
    }

    const Canvas2DSceneData scene{
        .cards = s.cards, .markers = s.markers, .beziers = s.beziers, .primitives = {}, .generation = m_generation};

    const WirePreview &wire = m_editor.wire();
    Canvas2DFrameParams params{};
    params.camera = m_camera;
    params.lod = lod;
    params.time_sec = static_cast<f32>(static_cast<f64>(time::monotonic_ns() - m_start_ns) * 1e-9);
    params.selected_card = s.primary;
    params.hovered_card = m_editor.hovered_node();
    params.dragging_card = dragging ? s.primary : INVALID_INDEX;
    params.selected_bezier = m_editor.selected_edge();
    params.hovered_marker = m_editor.hovered_pin();
    params.snap_marker = wire.snapped ? wire.snap_pin : INVALID_INDEX;
    params.glyphs = m_glyphs;
    params.clusters = m_clusters;
    params.overlay_wire = OverlayWire2D{
        .active = wire.active,
        .snapped = wire.snapped,
        .x0 = wire.x0,
        .y0 = wire.y0,
        .x1 = wire.x1,
        .y1 = wire.y1,
        .rgba = wire.rgba,
    };
    // Uploads only the records Scene2D queued in `dirty`, then clears it.
    m_canvas.render_frame(scene, s.dirty, params);
    return true;
  }
} // namespace lb
