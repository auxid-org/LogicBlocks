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
    constexpr u32 COLS = 60u;
    constexpr u32 ROWS = 50u;

    auto rgba(u32 r, u32 g, u32 b, u32 a = 255u) -> u32
    {
      return r | (g << 8u) | (b << 16u) | (a << 24u);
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
    engine->build_scene();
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
    auto &s = m_scene;
    m_last_x = sx;
    m_last_y = sy;
    const u32 hit = card_at(sx, sy);
    if (hit == INVALID_INDEX)
    {
      if (!shift)
        s.clear_selection();
      m_panning = true;
      return;
    }
    m_last_clicked = hit;
    if (shift)
    {
      s.toggle_selected(hit);
      return;
    }
    if (!s.is_selected(hit))
      s.select_only(hit);
    s.primary = hit;
    m_dragging = true;
  }

  auto Engine::pointer_move(f32 sx, f32 sy) -> void
  {
    auto &s = m_scene;
    const f32 dx = sx - m_last_x;
    const f32 dy = sy - m_last_y;
    m_last_x = sx;
    m_last_y = sy;
    if (m_dragging)
    {
      const f32 wdx = dx / m_camera.zoom;
      const f32 wdy = dy / m_camera.zoom;
      for (u32 card : s.selection)
        s.move_card(card, s.cards[card].x + wdx, s.cards[card].y + wdy);
      return;
    }
    if (m_panning)
    {
      m_camera.pan_screen_delta(dx, dy);
      return;
    }
    m_hovered = card_at(sx, sy);
  }

  auto Engine::pointer_up() -> void
  {
    m_dragging = false;
    m_panning = false;
  }

  auto Engine::wheel(f32 sx, f32 sy, f32 factor) -> void
  {
    m_camera.zoom_at_screen(sx, sy, factor);
  }

  auto Engine::add_card_at(f32 sx, f32 sy) -> void
  {
    auto &s = m_scene;
    if (card_at(sx, sy) != INVALID_INDEX)
      return; // double-click on a card: nothing to add
    const u32 from = m_last_clicked;
    const f32 wx = m_camera.screen_to_world_x(sx) - CARD_W * 0.5f;
    const f32 wy = m_camera.screen_to_world_y(sy) - CARD_H * 0.5f;
    const u32 card = add_card(wx, wy, rgba(26, 188, 156), 0u);
    if (s.is_card_live(from))
      s.add_connector(s.cards[from].marker_start + 1u, s.cards[card].marker_start, rgba(255, 200, 90));
    s.select_only(card);
    m_last_clicked = card; // double-click again to grow a chain
  }

  auto Engine::delete_selected() -> void
  {
    auto &s = m_scene;
    const Vec<u32> doomed = s.selection;
    for (u32 card : doomed)
      s.hide_card(card);
    m_hovered = INVALID_INDEX;
  }

  auto Engine::stats() const -> EngineStats
  {
    const LodLevel lod = m_camera.compute_lod();
    return EngineStats{
        .canvas_status = m_canvas.status(),
        .lod = lod,
        .zoom = m_camera.zoom,
        .visible_cards = lod == LodLevel::Lod0_Full ? static_cast<u32>(m_visible.size()) : 0u,
        .glyphs = static_cast<u32>(m_glyphs.size()),
        .clusters = static_cast<u32>(m_clusters.size()),
        .selected = static_cast<u32>(m_scene.selection.size()),
        .cards = m_scene.card_count(),
        .pending = static_cast<u32>(m_scene.index.pending_items().size()),
        .text_cache_hits = m_trc.last_hits,
    };
  }

  // A card with an input marker on the left and an output chevron on the right.
  auto Engine::add_card(f32 x, f32 y, u32 header, u32 flags) -> u32
  {
    auto &s = m_scene;
    const u32 id = s.card_count();
    const u32 m0 =
        s.add_marker(Marker2D{x + 14.0f, y + PORT_Y, rgba(210, 210, 210), pack_marker_flags(id, false, false)});
    s.add_marker(Marker2D{x + CARD_W - 14.0f, y + PORT_Y, rgba(255, 255, 255), pack_marker_flags(id, true, true)});
    return s.add_card(Card2D{x, y, CARD_W, CARD_H, header, flags, m0, 2u});
  }

  auto Engine::build_scene() -> void
  {
    auto &s = m_scene;
    const u32 header_colors[5] = {rgba(64, 132, 255), rgba(46, 204, 113), rgba(241, 196, 15), rgba(231, 76, 60),
                                  rgba(155, 89, 182)};
    for (u32 i = 0; i < COLS * ROWS; ++i)
    {
      const u32 flags = ((i % 7u) == 0u ? CARD_FLAG_ERROR : 0u) | ((i % 3u) == 0u ? CARD_FLAG_RECESSED_SLOT : 0u);
      add_card(static_cast<f32>(i % COLS) * (CARD_W + GAP_X), static_cast<f32>(i / COLS) * (CARD_H + GAP_Y),
               header_colors[(i / COLS + i) % 5u], flags);
    }

    // Each card's output to its right neighbour's input, plus every fifth card to the one below-right.
    auto out_marker = [&](u32 card) { return s.cards[card].marker_start + 1u; };
    auto in_marker = [&](u32 card) { return s.cards[card].marker_start; };
    for (u32 i = 0; i < COLS * ROWS; ++i)
    {
      const u32 col = i % COLS;
      const u32 row = i / COLS;
      if (col + 1u < COLS)
        s.add_connector(out_marker(i), in_marker(i + 1u), rgba(110, 170, 255));
      if ((i % 5u) == 0u && col + 1u < COLS && row + 1u < ROWS)
        s.add_connector(out_marker(i), in_marker(i + COLS + 1u), rgba(110, 170, 255));
    }

    // Links markers (MARKER_FLAG_CONNECTED), builds card -> connector incidence and the BVH.
    s.finalize();
  }

  auto Engine::card_at(f32 sx, f32 sy) -> u32
  {
    const auto &cam = m_camera;
    if (cam.compute_lod() == LodLevel::Lod2_Cluster)
      return INVALID_INDEX;
    return m_scene.pick_card(cam.screen_to_world_x(sx), cam.screen_to_world_y(sy));
  }

  auto Engine::emit_labels(u32 idx) -> void
  {
    const auto &c = m_scene.cards[idx];
    // The label only depends on the index and the error flag, so that is the cache key.
    const u64 key = (static_cast<u64>(idx) << 1u) | ((c.flags & CARD_FLAG_ERROR) != 0u ? 1u : 0u);
    m_trc.emit(idx, key, c.x, c.y, MAX_GLYPHS, m_glyphs, [&](f32 ox, f32 oy, Vec<GlyphQuad> &out) {
      char label[32];
      std::snprintf(label, sizeof(label), "Card %u", idx);
      emit_text(StringView(label), ox + 12.0f, oy + 14.0f, 13.0f, CARD_W - 24.0f, rgba(255, 255, 255), TextAlign::Left,
                idx, MAX_GLYPHS, out);
      emit_text("in", ox + 26.0f, oy + PORT_Y, 10.5f, 60.0f, rgba(220, 220, 220), TextAlign::Left, idx, MAX_GLYPHS,
                out);
      emit_text("out", ox + CARD_W - 26.0f, oy + PORT_Y, 10.5f, 60.0f, rgba(220, 220, 220), TextAlign::Right, idx,
                MAX_GLYPHS, out);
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

    auto &s = m_scene;
    // Fold added / hidden cards into a fresh BVH once edits settle (never mid-drag).
    s.index.rebuild_if_due(s.card_items(), s.card_count(), m_dragging, time::monotonic_ns());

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

    Canvas2DFrameParams params{};
    params.camera = m_camera;
    params.lod = lod;
    params.time_sec = static_cast<f32>(static_cast<f64>(time::monotonic_ns() - m_start_ns) * 1e-9);
    params.selected_card = s.primary;
    params.hovered_card = m_hovered;
    params.dragging_card = m_dragging ? s.primary : INVALID_INDEX;
    params.glyphs = m_glyphs;
    params.clusters = m_clusters;
    // Uploads only the records Scene2D queued in `dirty`, then clears it.
    m_canvas.render_frame(scene, s.dirty, params);
    return true;
  }
} // namespace lb
