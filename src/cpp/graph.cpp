// LogicBlocks: The Visual Logic Engine
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
// Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
//
// This source code is licensed under the Apache License, Version 2.0.
// A copy of this license is included in the LICENSE file at the root of this project,
// and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.

module;

#include <algorithm>
#include <utility>

module logicblocks.graph;

namespace lb
{
  namespace
  {
    [[nodiscard]] auto find_pin_by_row(const Scene2D &scene, const Vec<PinDirection> &pin_dir,
                                       const Vec<u32> &pin_row, NodeId node, PinDirection dir, u32 index) noexcept
        -> PinId
    {
      if (node >= scene.card_count())
        return INVALID_INDEX;
      const Card2D &card = scene.cards[node];
      for (u32 k = 0u; k < card.marker_count; ++k)
      {
        const PinId pid = card.marker_start + k;
        if (pin_dir[pid] == dir && pin_row[pid] == index)
          return pid;
      }
      return INVALID_INDEX;
    }

    template<typename Fn>
    auto for_each_card_edge(const Scene2D &scene, NodeId card, Fn &&fn) -> void
    {
      if (static_cast<usize>(card) + 1u < scene.card_adj_offset.size())
      {
        for (u32 k = scene.card_adj_offset[card]; k < scene.card_adj_offset[card + 1u]; ++k)
          fn(scene.card_adj[k]);
      }
      if (const auto *extra = scene.card_adj_extra.find(card))
      {
        for (u32 b : *extra)
          fn(b);
      }
    }

    [[nodiscard]] auto is_pin_occupied(const Scene2D &scene, const TypeRegistry &types, PinTypeId src_type, PinId src,
                                       PinTypeId dst_type, PinId dst) noexcept -> bool
    {
      // A data input may only receive one live edge, and an exec output may only emit one live edge.
      if (!types.is_exec(dst_type) && scene.marker_links[dst] > 0u)
        return true;
      if (types.is_exec(src_type) && scene.marker_links[src] > 0u)
        return true;
      return false;
    }

    [[nodiscard]] auto validate_connect(const Scene2D &scene, const TypeRegistry &types,
                                        const Vec<PinTypeId> &pin_type, const Vec<PinDirection> &pin_dir,
                                        const Vec<u8> &node_is_proxy, PinId a, PinId b)
        -> au::ResultT<au::Pair<PinId, PinId>, GraphError>
    {
      const u32 pc = scene.marker_count();
      if (a >= pc || b >= pc)
        return au::fail(GraphError::InvalidPin);

      const NodeId node_a = iavis::marker_owner(scene.markers[a]);
      const NodeId node_b = iavis::marker_owner(scene.markers[b]);
      if (!scene.is_card_live(node_a) || !scene.is_card_live(node_b))
        return au::fail(GraphError::DeadNode);

      if (node_is_proxy[node_a] != 0u || node_is_proxy[node_b] != 0u)
        return au::fail(GraphError::GroupPin);

      if (node_a == node_b)
        return au::fail(GraphError::SameNode);

      const PinDirection dir_a = pin_dir[a];
      const PinDirection dir_b = pin_dir[b];
      if (dir_a == dir_b)
        return au::fail(GraphError::SameDirection);

      const PinId src = (dir_a == PinDirection::Output) ? a : b;
      const PinId dst = (dir_a == PinDirection::Input) ? a : b;
      const PinTypeId src_type = pin_type[src];
      const PinTypeId dst_type = pin_type[dst];

      if (!types.compatible(src_type, dst_type))
        return au::fail(GraphError::IncompatibleTypes);

      const NodeId src_node = iavis::marker_owner(scene.markers[src]);
      bool duplicate = false;
      scene.for_each_connector(src_node, [&](u32 edge) {
        if (scene.bezier_src_marker[edge] == src && scene.bezier_dst_marker[edge] == dst)
          duplicate = true;
      });
      if (duplicate)
        return au::fail(GraphError::DuplicateEdge);

      if (is_pin_occupied(scene, types, src_type, src, dst_type, dst))
        return au::fail(GraphError::PinOccupied);

      return au::Pair<PinId, PinId>{src, dst};
    }

    [[nodiscard]] auto find_active_real_edge(const Scene2D &scene, const Vec<u8> &edge_is_proxy,
                                             const Vec<RecordState> &edge_state, PinId src, PinId dst) noexcept
        -> EdgeId
    {
      if (src >= scene.marker_count() || dst >= scene.marker_count())
        return INVALID_INDEX;
      const NodeId src_node = iavis::marker_owner(scene.markers[src]);
      EdgeId found = INVALID_INDEX;
      for_each_card_edge(scene, src_node, [&](EdgeId e) {
        if (found == INVALID_INDEX && edge_is_proxy[e] == 0u && edge_state[e] != RecordState::Removed &&
            scene.bezier_src_marker[e] == src && scene.bezier_dst_marker[e] == dst)
        {
          found = e;
        }
      });
      return found;
    }

    [[nodiscard]] auto has_active_real_edge(const Scene2D &scene, const Vec<u8> &edge_is_proxy,
                                            const Vec<RecordState> &edge_state, PinId pin) noexcept -> bool
    {
      if (pin >= scene.marker_count())
        return false;
      const NodeId node = iavis::marker_owner(scene.markers[pin]);
      bool found = false;
      for_each_card_edge(scene, node, [&](EdgeId e) {
        if (!found && edge_is_proxy[e] == 0u && edge_state[e] != RecordState::Removed &&
            (scene.bezier_src_marker[e] == pin || scene.bezier_dst_marker[e] == pin))
        {
          found = true;
        }
      });
      return found;
    }

    [[nodiscard]] auto find_proxy_edge(const Scene2D &scene, const Vec<u8> &edge_is_proxy, PinId vis_src,
                                       PinId vis_dst) noexcept -> EdgeId
    {
      const NodeId src_node = iavis::marker_owner(scene.markers[vis_src]);
      EdgeId found = INVALID_INDEX;
      for_each_card_edge(scene, src_node, [&](EdgeId e) {
        if (found == INVALID_INDEX && edge_is_proxy[e] != 0u && scene.bezier_src_marker[e] == vis_src &&
            scene.bezier_dst_marker[e] == vis_dst)
        {
          found = e;
        }
      });
      return found;
    }

    template<typename GroupVec>
    [[nodiscard]] auto resolve_visible_pin(const Scene2D &scene, const Vec<RecordState> &node_state,
                                           const Vec<GroupId> &node_group_of, const GroupVec &groups, PinId pin) noexcept
        -> PinId
    {
      if (pin >= scene.marker_count())
        return INVALID_INDEX;
      const NodeId node = iavis::marker_owner(scene.markers[pin]);
      if (node_state[node] == RecordState::Live)
        return pin;
      if (node_state[node] == RecordState::Collapsed)
      {
        const GroupId g = node_group_of[node];
        const auto &gr = groups[g];
        for (usize i = 0u; i < gr.proxy_sources.size(); ++i)
        {
          if (gr.proxy_sources[i] == pin)
            return scene.cards[gr.proxy].marker_start + static_cast<u32>(i);
        }
      }
      return INVALID_INDEX;
    }

    template<typename GroupVec>
    auto show_proxy_edge_if_visible(Scene2D &scene, const TypeRegistry &types, const Vec<PinTypeId> &pin_type,
                                    const Vec<RecordState> &node_state, const Vec<GroupId> &node_group_of,
                                    const GroupVec &groups, Vec<RecordState> &edge_state, Vec<u8> &edge_is_proxy,
                                    EdgeId real_edge) -> void
    {
      const PinId src = scene.bezier_src_marker[real_edge];
      const PinId dst = scene.bezier_dst_marker[real_edge];
      const PinId vis_src = resolve_visible_pin(scene, node_state, node_group_of, groups, src);
      const PinId vis_dst = resolve_visible_pin(scene, node_state, node_group_of, groups, dst);
      if (vis_src == INVALID_INDEX || vis_dst == INVALID_INDEX)
        return;
      if (iavis::marker_owner(scene.markers[vis_src]) == iavis::marker_owner(scene.markers[vis_dst]))
        return;

      const EdgeId existing = find_proxy_edge(scene, edge_is_proxy, vis_src, vis_dst);
      if (existing != INVALID_INDEX)
      {
        if (!scene.is_connector_live(existing))
          (void)scene.restore_connector(existing);
        edge_state[existing] = RecordState::Live;
      }
      else
      {
        (void)scene.add_connector(vis_src, vis_dst, types.color(pin_type[src]),
                                  types.is_exec(pin_type[src]) ? iavis::BEZIER_FLAG_RAIL : 0u);
        edge_state.push_back(RecordState::Live);
        edge_is_proxy.push_back(1u);
      }
    }

    [[nodiscard]] auto format_proxy_pin_name(StringView member_title, StringView pin_name) -> String
    {
      String out(member_title);
      if (!pin_name.empty())
      {
        out.append(": ");
        out.append(pin_name);
      }
      return out;
    }

    auto shift_hidden_card(Scene2D &scene, NodeId card, f32 dx, f32 dy) -> void
    {
      if (dx == 0.0f && dy == 0.0f)
        return;
      Card2D &c = scene.cards[card];
      c.x += dx;
      c.y += dy;
      scene.dirty.cards.push_back(card);
      for (u32 k = 0u; k < c.marker_count; ++k)
      {
        const u32 mid = c.marker_start + k;
        scene.markers[mid].world_x += dx;
        scene.markers[mid].world_y += dy;
        scene.dirty.markers.push_back(mid);
      }
      scene.index.update_item(card, scene.card_items(), false, 0);
    }
  } // namespace

  Graph::Graph(const TypeRegistry &types) : m_types(&types)
  {
    // Finalize the empty scene so subsequent node/pin/edge additions link incrementally.
    m_scene.finalize();
  }

  auto Graph::set_read_only(bool on) -> void
  {
    m_read_only = on;
  }

  auto Graph::is_read_only() const noexcept -> bool
  {
    return m_read_only;
  }

  auto Graph::add_node(const NodeDesc &desc) -> au::ResultT<NodeId, GraphError>
  {
    if (m_read_only)
      return au::fail(GraphError::ReadOnly);

    u32 input_count = 0u;
    u32 output_count = 0u;
    for (const PinSpec &pin : desc.pins)
    {
      if (!m_types->is_valid(pin.type))
        return au::fail(GraphError::InvalidPinType);
      if (pin.direction == PinDirection::Input)
        ++input_count;
      else
        ++output_count;
    }
    if (input_count > MAX_PINS_PER_SIDE || output_count > MAX_PINS_PER_SIDE)
      return au::fail(GraphError::TooManyPins);

    const NodeId node_id = m_scene.card_count();
    const u32 marker_start = m_scene.marker_count();
    const u32 marker_count = static_cast<u32>(desc.pins.size());

    u32 next_in_row = 0u;
    u32 next_out_row = 0u;
    for (const PinSpec &pin : desc.pins)
    {
      const bool is_out = (pin.direction == PinDirection::Output);
      const u32 row = is_out ? next_out_row++ : next_in_row++;
      const f32 mx = is_out ? (desc.x + NODE_WIDTH - PIN_MARGIN_X) : (desc.x + PIN_MARGIN_X);
      const f32 my = desc.y + NODE_HEADER_HEIGHT + (static_cast<f32>(row) + 0.5f) * PIN_ROW_HEIGHT;
      const u32 marker_flags = iavis::pack_marker_flags(node_id, is_out, m_types->is_exec(pin.type), false);

      m_scene.add_marker(Marker2D{
          .world_x = mx,
          .world_y = my,
          .rgba = m_types->color(pin.type),
          .marker_flags = marker_flags,
      });
      m_pin_type.push_back(pin.type);
      m_pin_dir.push_back(pin.direction);
      m_pin_row.push_back(row);
      m_pin_name.push_back(String(pin.name));
      m_proxy_pin_source.push_back(INVALID_INDEX);
    }

    const bool has_value = (desc.value_type != ValueType::None);
    const bool has_error = has_value && !validate_value_text(desc.value_type, desc.value);
    bool has_exec = false;
    for (const PinSpec &pin : desc.pins)
      has_exec = has_exec || m_types->is_exec(pin.type);
    const NodeStyle style = resolve_node_style(desc.style, desc.kind, desc.value_type, input_count > 0u, has_exec);
    u32 card_flags = iavis::with_card_shape(0u, static_cast<iavis::CardShape2D>(style));
    if (has_value)
      card_flags |= iavis::CARD_FLAG_RECESSED_SLOT;
    if (has_error)
      card_flags |= iavis::CARD_FLAG_ERROR;

    m_scene.add_card(Card2D{
        .x = desc.x,
        .y = desc.y,
        .w = NODE_WIDTH,
        .h = compute_node_height(input_count, output_count, has_value),
        .header_rgba = desc.header_rgba,
        .flags = card_flags,
        .marker_start = marker_start,
        .marker_count = marker_count,
    });

    m_node_title.push_back(String(desc.title));
    m_node_key.push_back(String{});
    m_node_template.push_back(desc.template_id);
    m_node_kind.push_back(desc.kind);
    m_node_symbol.push_back(desc.symbol);
    m_node_value_type.push_back(desc.value_type);
    m_node_value.push_back(String(desc.value));
    m_node_group_of.push_back(INVALID_GROUP);
    m_node_state.push_back(RecordState::Live);
    m_node_is_proxy.push_back(0u);

    ++m_live_nodes;
    if (has_error)
      ++m_error_nodes;

    return node_id;
  }

  auto resolve_node_style(NodeStyle style, NodeKind kind, ValueType value_type, bool has_inputs,
                          bool has_exec) noexcept -> NodeStyle
  {
    if (style != NodeStyle::Auto)
      return style;
    switch (kind)
    {
    case NodeKind::Call:
      return NodeStyle::Call;
    case NodeKind::Entry:
      return NodeStyle::Entry;
    case NodeKind::Return:
      return NodeStyle::Return;
    case NodeKind::Group:
      return NodeStyle::Group;
    case NodeKind::Builtin:
      break;
    }
    if (value_type != ValueType::None && !has_inputs)
      return NodeStyle::Value;
    return has_exec ? NodeStyle::Action : NodeStyle::Pure;
  }

  auto Graph::instantiate(const NodeLibrary &library, TemplateId id, f32 x, f32 y) -> au::ResultT<NodeId, GraphError>
  {
    if (m_read_only)
      return au::fail(GraphError::ReadOnly);

    const NodeTemplate *tmpl = library.get(id);
    if (!tmpl)
      return au::fail(GraphError::InvalidTemplate);

    NodeDesc desc;
    desc.title = tmpl->name;
    desc.header_rgba = tmpl->header_rgba;
    desc.pins = Span<const PinSpec>(tmpl->pins.data(), tmpl->pins.size());
    desc.value_type = tmpl->value_type;
    desc.value = tmpl->default_value;
    desc.x = x;
    desc.y = y;
    desc.template_id = id;
    desc.style = tmpl->style;
    return add_node(desc);
  }

  auto Graph::connect(PinId a, PinId b) -> au::ResultT<EdgeId, GraphError>
  {
    if (m_read_only)
      return au::fail(GraphError::ReadOnly);

    auto res = validate_connect(m_scene, *m_types, m_pin_type, m_pin_dir, m_node_is_proxy, a, b);
    if (res.is_err())
      return au::fail(res.unwrap_err());

    // Not a structured binding: MSVC in C++23 mode cannot destructure au::Pair (C3312).
    const auto ends = res.unwrap();
    const PinId src = ends.first;
    const PinId dst = ends.second;
    const EdgeId edge_id = m_scene.add_connector(src, dst, m_types->color(m_pin_type[src]),
                                                 m_types->is_exec(m_pin_type[src]) ? iavis::BEZIER_FLAG_RAIL : 0u);
    m_edge_state.push_back(RecordState::Live);
    m_edge_is_proxy.push_back(0u);
    ++m_live_edges;
    return edge_id;
  }

  auto Graph::can_connect(PinId a, PinId b) const -> bool
  {
    return validate_connect(m_scene, *m_types, m_pin_type, m_pin_dir, m_node_is_proxy, a, b).is_ok();
  }

  auto Graph::can_connect_replacing(PinId a, PinId b) const -> bool
  {
    const auto res = validate_connect(m_scene, *m_types, m_pin_type, m_pin_dir, m_node_is_proxy, a, b);
    return res.is_ok() || res.unwrap_err() == GraphError::PinOccupied;
  }

  auto Graph::move_node(NodeId node, f32 x, f32 y) -> bool
  {
    if (m_read_only || !is_node_live(node))
      return false;

    const f32 old_x = m_scene.cards[node].x;
    const f32 old_y = m_scene.cards[node].y;
    if (!m_scene.move_card(node, x, y))
      return false;

    if (is_proxy_node(node))
    {
      const f32 dx = x - old_x;
      const f32 dy = y - old_y;
      const GroupId g = m_node_group_of[node];
      if (g < m_groups.size())
      {
        const Vec<NodeId> members = m_groups[g].members;
        for (NodeId member : members)
        {
          if (is_node_live(member))
          {
            const Aabb2D r = node_rect(member);
            (void)m_scene.move_card(member, r.min_x + dx, r.min_y + dy);
          }
          else if (member < node_count())
          {
            shift_hidden_card(m_scene, member, dx, dy);
          }
        }
      }
    }
    return true;
  }

  auto Graph::remove_node(NodeId node, Vec<EdgeId> *removed_edges) -> bool
  {
    if (m_read_only || !is_node_live(node) || is_proxy_node(node))
      return false;

    Vec<EdgeId> hidden;
    if (!m_scene.hide_card(node, &hidden))
      return false;

    m_node_state[node] = RecordState::Removed;
    --m_live_nodes;
    if ((m_scene.cards[node].flags & iavis::CARD_FLAG_ERROR) != 0u)
      --m_error_nodes;

    for (EdgeId c : hidden)
    {
      m_edge_state[c] = RecordState::Removed;
      if (is_proxy_edge(c))
      {
        const PinId real_src = proxy_pin_source(m_scene.bezier_src_marker[c]);
        const PinId real_dst = proxy_pin_source(m_scene.bezier_dst_marker[c]);
        const EdgeId real_e = find_active_real_edge(m_scene, m_edge_is_proxy, m_edge_state, real_src, real_dst);
        if (real_e != INVALID_INDEX)
        {
          m_edge_state[real_e] = RecordState::Removed;
          if (removed_edges)
            removed_edges->push_back(real_e);
        }
      }
      else
      {
        --m_live_edges;
        if (removed_edges)
          removed_edges->push_back(c);
      }
    }

    m_scene.prune_selection();
    return true;
  }

  auto Graph::restore_node(NodeId node) -> bool
  {
    if (m_read_only || node >= node_count() || is_proxy_node(node))
      return false;
    if (m_node_state[node] != RecordState::Removed)
      return false;
    const GroupId g = m_node_group_of[node];
    if (g != INVALID_GROUP && m_groups[g].collapsed)
      return false;
    if (!m_scene.restore_card(node))
      return false;

    m_node_state[node] = RecordState::Live;
    ++m_live_nodes;
    if ((m_scene.cards[node].flags & iavis::CARD_FLAG_ERROR) != 0u)
      ++m_error_nodes;
    return true;
  }

  auto Graph::remove_edge(EdgeId edge) -> bool
  {
    if (m_read_only || edge >= edge_count() || is_proxy_edge(edge) || m_edge_state[edge] != RecordState::Live)
      return false;
    if (!m_scene.hide_connector(edge))
      return false;
    m_edge_state[edge] = RecordState::Removed;
    --m_live_edges;
    return true;
  }

  auto Graph::restore_edge(EdgeId edge) -> bool
  {
    if (m_read_only || edge >= edge_count() || is_proxy_edge(edge) || m_edge_state[edge] != RecordState::Removed)
      return false;

    const PinId src = edge_source(edge);
    const PinId dst = edge_target(edge);
    const NodeId u = pin_node(src);
    const NodeId v = pin_node(dst);
    if (m_node_state[u] == RecordState::Removed || m_node_state[v] == RecordState::Removed)
      return false;

    if (find_active_real_edge(m_scene, m_edge_is_proxy, m_edge_state, src, dst) != INVALID_INDEX)
      return false;
    if (!m_types->is_exec(m_pin_type[dst]) && has_active_real_edge(m_scene, m_edge_is_proxy, m_edge_state, dst))
      return false;
    if (m_types->is_exec(m_pin_type[src]) && has_active_real_edge(m_scene, m_edge_is_proxy, m_edge_state, src))
      return false;

    if (m_node_state[u] == RecordState::Live && m_node_state[v] == RecordState::Live)
    {
      if (!m_scene.restore_connector(edge))
        return false;
      m_edge_state[edge] = RecordState::Live;
      ++m_live_edges;
      return true;
    }

    // At least one end is Collapsed: bring the edge back as Collapsed and show its proxy edge if visible.
    m_edge_state[edge] = RecordState::Collapsed;
    const GroupId gu = m_node_group_of[u];
    const GroupId gv = m_node_group_of[v];
    if (gu != INVALID_GROUP && m_groups[gu].collapsed)
    {
      Vec<EdgeId> &ce = m_groups[gu].collapsed_edges;
      if (std::find(ce.begin(), ce.end(), edge) == ce.end())
        ce.push_back(edge);
    }
    if (gv != INVALID_GROUP && gv != gu && m_groups[gv].collapsed)
    {
      Vec<EdgeId> &ce = m_groups[gv].collapsed_edges;
      if (std::find(ce.begin(), ce.end(), edge) == ce.end())
        ce.push_back(edge);
    }

    show_proxy_edge_if_visible(m_scene, *m_types, m_pin_type, m_node_state, m_node_group_of, m_groups, m_edge_state,
                               m_edge_is_proxy, edge);
    return true;
  }

  auto Graph::set_value(NodeId node, StringView text) -> bool
  {
    if (m_read_only || node >= node_count() || is_proxy_node(node) || m_node_value_type[node] == ValueType::None)
      return false;

    m_node_value[node] = String(text);
    const bool valid = validate_value_text(m_node_value_type[node], text);
    const bool was_error = (m_scene.cards[node].flags & iavis::CARD_FLAG_ERROR) != 0u;
    const bool is_error = !valid;

    if (was_error != is_error)
    {
      if (is_error)
        m_scene.cards[node].flags |= iavis::CARD_FLAG_ERROR;
      else
        m_scene.cards[node].flags &= ~iavis::CARD_FLAG_ERROR;
      m_scene.dirty.cards.push_back(node);

      if (is_node_live(node))
      {
        if (is_error)
          ++m_error_nodes;
        else
          --m_error_nodes;
      }
    }

    return valid;
  }

  auto Graph::set_node_title(NodeId node, StringView title) -> bool
  {
    if (m_read_only || node >= node_count() || is_proxy_node(node))
      return false;
    m_node_title[node] = String(title);
    return true;
  }

  auto Graph::set_node_key(NodeId node, StringView key) -> bool
  {
    if (m_read_only || node >= node_count() || is_proxy_node(node))
      return false;
    m_node_key[node] = String(key);
    return true;
  }

  auto Graph::node_count() const noexcept -> u32
  {
    return m_scene.card_count();
  }

  auto Graph::pin_count() const noexcept -> u32
  {
    return m_scene.marker_count();
  }

  auto Graph::edge_count() const noexcept -> u32
  {
    return m_scene.connector_count();
  }

  auto Graph::live_node_count() const noexcept -> u32
  {
    return m_live_nodes;
  }

  auto Graph::live_edge_count() const noexcept -> u32
  {
    return m_live_edges;
  }

  auto Graph::error_node_count() const noexcept -> u32
  {
    return m_error_nodes;
  }

  auto Graph::is_node_live(NodeId node) const noexcept -> bool
  {
    return node < m_node_state.size() && m_node_state[node] == RecordState::Live;
  }

  auto Graph::node_title(NodeId node) const noexcept -> StringView
  {
    if (node >= node_count())
      return {};
    return m_node_title[node];
  }

  auto Graph::node_key(NodeId node) const noexcept -> StringView
  {
    if (node >= node_count())
      return {};
    return m_node_key[node];
  }

  auto Graph::node_template(NodeId node) const noexcept -> TemplateId
  {
    if (node >= node_count())
      return INVALID_TEMPLATE;
    return m_node_template[node];
  }

  auto Graph::node_kind(NodeId node) const noexcept -> NodeKind
  {
    if (node >= node_count())
      return NodeKind::Builtin;
    return m_node_kind[node];
  }

  auto Graph::node_symbol(NodeId node) const noexcept -> SymbolId
  {
    if (node >= node_count())
      return INVALID_SYMBOL;
    return m_node_symbol[node];
  }

  auto Graph::node_value_type(NodeId node) const noexcept -> ValueType
  {
    if (node >= node_count())
      return ValueType::None;
    return m_node_value_type[node];
  }

  auto Graph::node_value(NodeId node) const noexcept -> StringView
  {
    if (node >= node_count())
      return {};
    return m_node_value[node];
  }

  auto Graph::node_has_error(NodeId node) const noexcept -> bool
  {
    if (node >= node_count())
      return false;
    return (m_scene.cards[node].flags & iavis::CARD_FLAG_ERROR) != 0u;
  }

  auto Graph::node_rect(NodeId node) const noexcept -> Aabb2D
  {
    if (node >= node_count())
      return {};
    const Card2D &c = m_scene.cards[node];
    return Aabb2D{c.x, c.y, c.x + c.w, c.y + c.h};
  }

  auto Graph::node_pin_count(NodeId node) const noexcept -> u32
  {
    if (node >= node_count())
      return 0u;
    return m_scene.cards[node].marker_count;
  }

  auto Graph::node_pin(NodeId node, u32 index) const noexcept -> PinId
  {
    if (node >= node_count())
      return INVALID_INDEX;
    const Card2D &c = m_scene.cards[node];
    if (index >= c.marker_count)
      return INVALID_INDEX;
    return c.marker_start + index;
  }

  auto Graph::node_input(NodeId node, u32 index) const noexcept -> PinId
  {
    return find_pin_by_row(m_scene, m_pin_dir, m_pin_row, node, PinDirection::Input, index);
  }

  auto Graph::node_output(NodeId node, u32 index) const noexcept -> PinId
  {
    return find_pin_by_row(m_scene, m_pin_dir, m_pin_row, node, PinDirection::Output, index);
  }

  auto Graph::pin_node(PinId pin) const noexcept -> NodeId
  {
    if (pin >= pin_count())
      return INVALID_INDEX;
    return iavis::marker_owner(m_scene.markers[pin]);
  }

  auto Graph::pin_direction(PinId pin) const noexcept -> PinDirection
  {
    if (pin >= pin_count())
      return PinDirection::Input;
    return m_pin_dir[pin];
  }

  auto Graph::pin_type(PinId pin) const noexcept -> PinTypeId
  {
    if (pin >= pin_count())
      return INVALID_PIN_TYPE;
    return m_pin_type[pin];
  }

  auto Graph::pin_name(PinId pin) const noexcept -> StringView
  {
    if (pin >= pin_count())
      return {};
    return m_pin_name[pin];
  }

  auto Graph::pin_row(PinId pin) const noexcept -> u32
  {
    if (pin >= pin_count())
      return 0u;
    return m_pin_row[pin];
  }

  auto Graph::pin_edge_count(PinId pin) const noexcept -> u32
  {
    if (pin >= pin_count())
      return 0u;
    return m_scene.marker_links[pin];
  }

  auto Graph::pin_edges(PinId pin, Vec<EdgeId> &out) const -> void
  {
    if (pin >= pin_count())
      return;
    const NodeId node = pin_node(pin);
    if (!is_node_live(node))
      return;
    m_scene.for_each_connector(node, [&](u32 edge) {
      if (m_scene.bezier_src_marker[edge] == pin || m_scene.bezier_dst_marker[edge] == pin)
        out.push_back(edge);
    });
  }

  auto Graph::is_edge_live(EdgeId edge) const noexcept -> bool
  {
    return edge < m_edge_state.size() && m_edge_state[edge] == RecordState::Live;
  }

  auto Graph::edge_source(EdgeId edge) const noexcept -> PinId
  {
    if (edge >= edge_count())
      return INVALID_INDEX;
    return m_scene.bezier_src_marker[edge];
  }

  auto Graph::edge_target(EdgeId edge) const noexcept -> PinId
  {
    if (edge >= edge_count())
      return INVALID_INDEX;
    return m_scene.bezier_dst_marker[edge];
  }

  // --- Groups ---

  auto Graph::add_group(Span<const NodeId> members, StringView title) -> au::ResultT<GroupId, GroupError>
  {
    if (m_read_only)
      return au::fail(GroupError::ReadOnly);

    if (members.empty())
      return au::fail(GroupError::Empty);

    for (NodeId m : members)
    {
      if (m >= node_count() || !is_node_live(m) || is_proxy_node(m))
        return au::fail(GroupError::InvalidNode);
    }

    if (members.size() > 1u)
    {
      if (members.size() <= 32u)
      {
        for (usize i = 0u; i < members.size(); ++i)
        {
          for (usize j = i + 1u; j < members.size(); ++j)
          {
            if (members[i] == members[j])
              return au::fail(GroupError::InvalidNode);
          }
        }
      }
      else
      {
        Vec<NodeId> sorted(members.begin(), members.end());
        std::sort(sorted.begin(), sorted.end());
        for (usize i = 1u; i < sorted.size(); ++i)
        {
          if (sorted[i] == sorted[i - 1u])
            return au::fail(GroupError::InvalidNode);
        }
      }
    }

    for (NodeId m : members)
    {
      if (m_node_group_of[m] != INVALID_GROUP)
        return au::fail(GroupError::AlreadyGrouped);
    }

    const GroupId gid = static_cast<GroupId>(m_groups.size());
    GroupRecord rec;
    rec.title = String(title);
    rec.members.assign(members.begin(), members.end());
    m_groups.push_back(std::move(rec));

    for (NodeId m : m_groups[gid].members)
      m_node_group_of[m] = gid;

    return gid;
  }

  auto Graph::collapse(GroupId group) -> bool
  {
    if (group >= m_groups.size())
      return false;
    if (m_groups[group].dissolved || m_groups[group].collapsed)
      return false;

    bool has_live = false;
    f32 min_x = 0.0f;
    f32 min_y = 0.0f;
    const Vec<NodeId> members = m_groups[group].members;
    for (NodeId m : members)
    {
      if (m_node_state[m] != RecordState::Live)
        continue;
      const Card2D &c = m_scene.cards[m];
      if (!has_live)
      {
        min_x = c.x;
        min_y = c.y;
        has_live = true;
      }
      else
      {
        min_x = std::min(min_x, c.x);
        min_y = std::min(min_y, c.y);
      }
    }
    if (!has_live)
      return false;

    Vec<PinId> boundary_pins;
    Vec<EdgeId> touching_edges;
    for (NodeId m : members)
    {
      if (m_node_state[m] != RecordState::Live)
        continue;
      const Card2D &c = m_scene.cards[m];
      const u32 mstart = c.marker_start;
      const u32 mcnt = c.marker_count;
      Vec<u8> pin_is_boundary(mcnt, 0u);

      for_each_card_edge(m_scene, m, [&](EdgeId e) {
        if (is_proxy_edge(e))
          return;
        if (m_edge_state[e] != RecordState::Live && m_edge_state[e] != RecordState::Collapsed)
          return;
        touching_edges.push_back(e);

        const PinId s = edge_source(e);
        const PinId t = edge_target(e);
        const NodeId u = pin_node(s);
        const NodeId v = pin_node(t);
        const PinId m_pin = (u == m) ? s : t;
        const NodeId other = (u == m) ? v : u;
        if (m_node_group_of[other] != group)
          pin_is_boundary[m_pin - mstart] = 1u;
      });

      for (u32 k = 0u; k < mcnt; ++k)
      {
        if (pin_is_boundary[k] != 0u)
          boundary_pins.push_back(mstart + k);
      }
    }

    std::sort(touching_edges.begin(), touching_edges.end());
    touching_edges.erase(std::unique(touching_edges.begin(), touching_edges.end()), touching_edges.end());

    const bool reuse_proxy = (m_groups[group].proxy != INVALID_INDEX && m_groups[group].proxy_sources == boundary_pins);
    if (reuse_proxy)
    {
      const NodeId proxy = m_groups[group].proxy;
      (void)m_scene.restore_card(proxy);
      m_node_state[proxy] = RecordState::Live;
      m_node_title[proxy] = m_groups[group].title;
      const u32 pstart = m_scene.cards[proxy].marker_start;
      for (usize i = 0u; i < boundary_pins.size(); ++i)
      {
        const PinId sp = boundary_pins[i];
        const NodeId mn = pin_node(sp);
        m_pin_name[pstart + static_cast<u32>(i)] = format_proxy_pin_name(m_node_title[mn], m_pin_name[sp]);
      }
      (void)m_scene.move_card(proxy, min_x, min_y);
    }
    else
    {
      const NodeId proxy_id = m_scene.card_count();
      const u32 marker_start = m_scene.marker_count();
      const u32 marker_count = static_cast<u32>(boundary_pins.size());

      u32 input_count = 0u;
      u32 output_count = 0u;
      for (PinId sp : boundary_pins)
      {
        const PinDirection dir = m_pin_dir[sp];
        const PinTypeId type = m_pin_type[sp];
        const bool is_out = (dir == PinDirection::Output);
        const u32 row = is_out ? output_count++ : input_count++;
        const f32 mx = is_out ? (min_x + NODE_WIDTH - PIN_MARGIN_X) : (min_x + PIN_MARGIN_X);
        const f32 my = min_y + NODE_HEADER_HEIGHT + (static_cast<f32>(row) + 0.5f) * PIN_ROW_HEIGHT;
        const u32 marker_flags = iavis::pack_marker_flags(proxy_id, is_out, m_types->is_exec(type), false);
        const NodeId mn = pin_node(sp);
        String pname = format_proxy_pin_name(m_node_title[mn], m_pin_name[sp]);

        m_scene.add_marker(Marker2D{
            .world_x = mx,
            .world_y = my,
            .rgba = m_types->color(type),
            .marker_flags = marker_flags,
        });
        m_pin_type.push_back(type);
        m_pin_dir.push_back(dir);
        m_pin_row.push_back(row);
        m_pin_name.push_back(std::move(pname));
        m_proxy_pin_source.push_back(sp);
      }

      m_scene.add_card(Card2D{
          .x = min_x,
          .y = min_y,
          .w = NODE_WIDTH,
          .h = compute_node_height(input_count, output_count, false),
          .header_rgba = GROUP_HEADER_RGBA,
          .flags = iavis::with_card_shape(0u, iavis::CardShape2D::Folder),
          .marker_start = marker_start,
          .marker_count = marker_count,
      });

      m_node_title.push_back(m_groups[group].title);
      m_node_key.push_back(String{});
      m_node_template.push_back(INVALID_TEMPLATE);
      m_node_kind.push_back(NodeKind::Group);
      m_node_symbol.push_back(INVALID_SYMBOL);
      m_node_value_type.push_back(ValueType::None);
      m_node_value.push_back(String{});
      m_node_group_of.push_back(group);
      m_node_state.push_back(RecordState::Live);
      m_node_is_proxy.push_back(1u);

      m_groups[group].proxy = proxy_id;
      m_groups[group].proxy_sources = std::move(boundary_pins);
    }

    for (NodeId m : members)
    {
      if (m_node_state[m] != RecordState::Live)
        continue;
      Vec<EdgeId> hidden_conns;
      (void)m_scene.hide_card(m, &hidden_conns);
      m_node_state[m] = RecordState::Collapsed;
      --m_live_nodes;
      if ((m_scene.cards[m].flags & iavis::CARD_FLAG_ERROR) != 0u)
        --m_error_nodes;

      for (EdgeId c : hidden_conns)
      {
        if (is_proxy_edge(c))
        {
          m_edge_state[c] = RecordState::Removed;
        }
        else
        {
          m_edge_state[c] = RecordState::Collapsed;
          --m_live_edges;
        }
      }
    }

    m_groups[group].collapsed = true;
    m_groups[group].collapsed_edges = touching_edges;

    for (EdgeId e : touching_edges)
    {
      show_proxy_edge_if_visible(m_scene, *m_types, m_pin_type, m_node_state, m_node_group_of, m_groups, m_edge_state,
                                 m_edge_is_proxy, e);
    }

    m_scene.prune_selection();
    return true;
  }

  auto Graph::expand(GroupId group) -> bool
  {
    if (group >= m_groups.size())
      return false;
    if (m_groups[group].dissolved || !m_groups[group].collapsed)
      return false;

    const NodeId proxy = m_groups[group].proxy;
    if (proxy != INVALID_INDEX && is_node_live(proxy))
    {
      Vec<EdgeId> hidden_proxy_conns;
      (void)m_scene.hide_card(proxy, &hidden_proxy_conns);
      m_node_state[proxy] = RecordState::Removed;
      for (EdgeId c : hidden_proxy_conns)
        m_edge_state[c] = RecordState::Removed;
    }

    m_groups[group].collapsed = false;

    const Vec<NodeId> members = m_groups[group].members;
    for (NodeId m : members)
    {
      if (m_node_state[m] == RecordState::Collapsed)
      {
        (void)m_scene.restore_card(m);
        m_node_state[m] = RecordState::Live;
        ++m_live_nodes;
        if ((m_scene.cards[m].flags & iavis::CARD_FLAG_ERROR) != 0u)
          ++m_error_nodes;
      }
    }

    const Vec<EdgeId> edges_to_sync = m_groups[group].collapsed_edges;
    for (EdgeId e : edges_to_sync)
    {
      if (m_edge_state[e] == RecordState::Removed)
        continue;
      const PinId src = edge_source(e);
      const PinId dst = edge_target(e);
      const NodeId u = pin_node(src);
      const NodeId v = pin_node(dst);
      if (m_node_state[u] == RecordState::Live && m_node_state[v] == RecordState::Live)
      {
        if (m_edge_state[e] != RecordState::Live)
        {
          if (m_scene.restore_connector(e))
          {
            m_edge_state[e] = RecordState::Live;
            ++m_live_edges;
          }
        }
      }
      else
      {
        show_proxy_edge_if_visible(m_scene, *m_types, m_pin_type, m_node_state, m_node_group_of, m_groups, m_edge_state,
                                   m_edge_is_proxy, e);
      }
    }

    m_scene.prune_selection();
    return true;
  }

  auto Graph::ungroup(GroupId group) -> bool
  {
    if (m_read_only || group >= m_groups.size() || m_groups[group].dissolved)
      return false;
    if (m_groups[group].collapsed)
      (void)expand(group);

    m_groups[group].dissolved = true;
    for (NodeId m : m_groups[group].members)
    {
      if (m < m_node_group_of.size() && m_node_group_of[m] == group)
        m_node_group_of[m] = INVALID_GROUP;
    }
    return true;
  }

  auto Graph::regroup(GroupId group) -> bool
  {
    if (m_read_only || group >= m_groups.size() || !m_groups[group].dissolved)
      return false;
    for (NodeId m : m_groups[group].members)
    {
      if (m >= node_count() || m_node_group_of[m] != INVALID_GROUP)
        return false;
    }

    m_groups[group].dissolved = false;
    m_groups[group].collapsed = false;
    for (NodeId m : m_groups[group].members)
      m_node_group_of[m] = group;
    return true;
  }

  auto Graph::set_group_title(GroupId group, StringView title) -> bool
  {
    if (m_read_only || group >= m_groups.size() || m_groups[group].dissolved)
      return false;
    m_groups[group].title = String(title);
    const NodeId proxy = m_groups[group].proxy;
    if (proxy != INVALID_INDEX)
      m_node_title[proxy] = m_groups[group].title;
    return true;
  }

  auto Graph::replace_group_member(NodeId old_member, NodeId replacement) -> bool
  {
    if (m_read_only || old_member >= node_count() || replacement >= node_count())
      return false;
    const GroupId g = m_node_group_of[old_member];
    if (g == INVALID_GROUP || is_proxy_node(old_member))
      return false;
    GroupRecord &gr = m_groups[g];
    if (gr.dissolved || gr.collapsed)
      return false;
    if (!is_node_live(replacement) || is_proxy_node(replacement) || m_node_group_of[replacement] != INVALID_GROUP)
      return false;

    for (NodeId &m : gr.members)
    {
      if (m == old_member)
      {
        m = replacement;
        m_node_group_of[old_member] = INVALID_GROUP;
        m_node_group_of[replacement] = g;
        return true;
      }
    }
    return false;
  }

  auto Graph::group_count() const noexcept -> u32
  {
    return static_cast<u32>(m_groups.size());
  }

  auto Graph::group_title(GroupId group) const noexcept -> StringView
  {
    if (group >= m_groups.size())
      return {};
    return m_groups[group].title;
  }

  auto Graph::group_members(GroupId group) const noexcept -> Span<const NodeId>
  {
    if (group >= m_groups.size())
      return {};
    const Vec<NodeId> &m = m_groups[group].members;
    return Span<const NodeId>(m.data(), m.size());
  }

  auto Graph::is_group_collapsed(GroupId group) const noexcept -> bool
  {
    if (group >= m_groups.size())
      return false;
    return m_groups[group].collapsed;
  }

  auto Graph::is_group_dissolved(GroupId group) const noexcept -> bool
  {
    if (group >= m_groups.size())
      return true;
    return m_groups[group].dissolved;
  }

  auto Graph::group_proxy(GroupId group) const noexcept -> NodeId
  {
    if (group >= m_groups.size() || !m_groups[group].collapsed)
      return INVALID_INDEX;
    return m_groups[group].proxy;
  }

  auto Graph::node_group(NodeId node) const noexcept -> GroupId
  {
    if (node >= node_count())
      return INVALID_GROUP;
    return m_node_group_of[node];
  }

  auto Graph::node_state(NodeId node) const noexcept -> RecordState
  {
    if (node >= m_node_state.size())
      return RecordState::Removed;
    return m_node_state[node];
  }

  auto Graph::edge_state(EdgeId edge) const noexcept -> RecordState
  {
    if (edge >= m_edge_state.size())
      return RecordState::Removed;
    return m_edge_state[edge];
  }

  auto Graph::is_proxy_node(NodeId node) const noexcept -> bool
  {
    return node < m_node_is_proxy.size() && m_node_is_proxy[node] != 0u;
  }

  auto Graph::is_proxy_edge(EdgeId edge) const noexcept -> bool
  {
    return edge < m_edge_is_proxy.size() && m_edge_is_proxy[edge] != 0u;
  }

  auto Graph::proxy_pin_source(PinId pin) const noexcept -> PinId
  {
    if (pin >= m_proxy_pin_source.size() || m_proxy_pin_source[pin] == INVALID_INDEX)
      return pin;
    return m_proxy_pin_source[pin];
  }
} // namespace lb
