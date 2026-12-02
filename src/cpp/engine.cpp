module logicblocks.engine;

namespace lb
{
  constexpr u32 COLS = 60u;
  constexpr u32 ROWS = 50u;

  auto rgba(u32 r, u32 g, u32 b, u32 a = 255u) -> u32
  {
    return r | (g << 8u) | (b << 16u) | (a << 24u);
  }

  auto Engine::create(const String& canvas_selector) -> Result<Box<Engine>>
  {
    Box<Engine> engine(new Engine());

    return engine;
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
    return g_app->scene.pick_card(cam.screen_to_world_x(sx), cam.screen_to_world_y(sy));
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

  auto Engine::on_frame() -> void
  {
    if (m_canvas.status() == -1)
    {
      std::printf("Canvas2D failed: %s\n", m_canvas.last_error());
      emscripten_cancel_main_loop();
      return;
    }
    if (m_canvas.status() != 1)
      return; // still initializing (init_async)

    auto &s = m_scene;
    // Fold added / hidden cards into a fresh BVH once edits settle (never mid-drag).
    s.index.rebuild_if_due(s.card_items(), s.card_count(), m_dragging, au::time::monotonic_ns());

    const LodLevel lod = m_camera.compute_lod();
    const Aabb2D frustum = m_camera.visible_bounds(24.0f);
    m_glyphs.clear();
    m_clusters.clear();
    m_text.begin_frame(m_generation);
    if (lod == LodLevel::Lod0_Full)
    {
      s.index.query_frustum(frustum, 2000u, s.card_items(), m_visible);
      for (u32 idx : m_visible)
        emit_labels(idx);
    }
    else if (lod == LodLevel::Lod2_Cluster)
    {
      s.index.query_lod2_clusters(frustum, m_camerm_zoom, 18.0f, Canvas2D::MAX_CLUSTERS, s.card_items(), m_clusters);
    }

    const Canvas2DSceneData scene{
        .cards = s.cards, .markers = s.markers, .beziers = s.beziers, .primitives = {}, .generation = m_generation};

    Canvas2DFrameParams params{};
    params.camera = m_camera;
    params.lod = lod;
    params.time_sec = static_cast<f32>((emscripten_get_now() - m_start_ms) * 0.001);
    params.selected_card = s.primary;
    params.hovered_card = m_hovered;
    params.dragging_card = m_dragging ? s.primary : INVALID_INDEX;
    params.glyphs = m_glyphs;
    params.clusters = m_clusters;
    // Uploads only the records Scene2D queued in `dirty`, then clears it.
    m_canvas.render_frame(scene, s.dirty, params);
  }
} // namespace lb
