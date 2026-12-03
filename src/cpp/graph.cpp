// LogicBlocks: The Visual Logic Engine
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
// Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
//
// This source code is licensed under the Apache License, Version 2.0.
// A copy of this license is included in the LICENSE file at the root of this project,
// and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.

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
                                        const Vec<PinTypeId> &pin_type, const Vec<PinDirection> &pin_dir, PinId a,
                                        PinId b) -> au::ResultT<au::Pair<PinId, PinId>, GraphError>
    {
      const u32 pc = scene.marker_count();
      if (a >= pc || b >= pc)
        return au::fail(GraphError::InvalidPin);

      const NodeId node_a = iavis::marker_owner(scene.markers[a]);
      const NodeId node_b = iavis::marker_owner(scene.markers[b]);
      if (!scene.is_card_live(node_a) || !scene.is_card_live(node_b))
        return au::fail(GraphError::DeadNode);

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
  } // namespace

  Graph::Graph(const TypeRegistry &types) : m_types(&types)
  {
    // Finalize the empty scene so subsequent node/pin/edge additions link incrementally.
    m_scene.finalize();
  }

  auto Graph::add_node(const NodeDesc &desc) -> au::ResultT<NodeId, GraphError>
  {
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
    }

    const bool has_value = (desc.value_type != ValueType::None);
    const bool has_error = has_value && !validate_value_text(desc.value_type, desc.value);
    u32 card_flags = 0u;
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
    m_node_template.push_back(desc.template_id);
    m_node_kind.push_back(desc.kind);
    m_node_symbol.push_back(desc.symbol);
    m_node_value_type.push_back(desc.value_type);
    m_node_value.push_back(String(desc.value));

    ++m_live_nodes;
    if (has_error)
      ++m_error_nodes;

    return node_id;
  }

  auto Graph::instantiate(const NodeLibrary &library, TemplateId id, f32 x, f32 y) -> au::ResultT<NodeId, GraphError>
  {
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
    return add_node(desc);
  }

  auto Graph::connect(PinId a, PinId b) -> au::ResultT<EdgeId, GraphError>
  {
    auto res = validate_connect(m_scene, *m_types, m_pin_type, m_pin_dir, a, b);
    if (res.is_err())
      return au::fail(res.unwrap_err());

    // Not a structured binding: MSVC in C++23 mode cannot destructure au::Pair (C3312).
    const auto ends = res.unwrap();
    const PinId src = ends.first;
    const PinId dst = ends.second;
    const EdgeId edge_id = m_scene.add_connector(src, dst, m_types->color(m_pin_type[src]));
    ++m_live_edges;
    return edge_id;
  }

  auto Graph::can_connect(PinId a, PinId b) const -> bool
  {
    return validate_connect(m_scene, *m_types, m_pin_type, m_pin_dir, a, b).is_ok();
  }

  auto Graph::can_connect_replacing(PinId a, PinId b) const -> bool
  {
    const auto res = validate_connect(m_scene, *m_types, m_pin_type, m_pin_dir, a, b);
    return res.is_ok() || res.unwrap_err() == GraphError::PinOccupied;
  }

  auto Graph::move_node(NodeId node, f32 x, f32 y) -> bool
  {
    return m_scene.move_card(node, x, y);
  }

  auto Graph::remove_node(NodeId node, Vec<EdgeId> *removed_edges) -> bool
  {
    if (!is_node_live(node))
      return false;

    const usize prev_size = removed_edges ? removed_edges->size() : 0u;
    Vec<EdgeId> scratch;
    Vec<EdgeId> *target = removed_edges ? removed_edges : &scratch;
    if (!m_scene.hide_card(node, target))
      return false;

    const u32 hidden_edges = static_cast<u32>(target->size() - prev_size);
    m_live_edges -= hidden_edges;
    --m_live_nodes;
    if ((m_scene.cards[node].flags & iavis::CARD_FLAG_ERROR) != 0u)
      --m_error_nodes;
    m_scene.prune_selection();
    return true;
  }

  auto Graph::restore_node(NodeId node) -> bool
  {
    if (!m_scene.restore_card(node))
      return false;
    ++m_live_nodes;
    if ((m_scene.cards[node].flags & iavis::CARD_FLAG_ERROR) != 0u)
      ++m_error_nodes;
    return true;
  }

  auto Graph::remove_edge(EdgeId edge) -> bool
  {
    if (!m_scene.hide_connector(edge))
      return false;
    --m_live_edges;
    return true;
  }

  auto Graph::restore_edge(EdgeId edge) -> bool
  {
    if (edge >= edge_count() || is_edge_live(edge))
      return false;

    const PinId src = edge_source(edge);
    const PinId dst = edge_target(edge);
    if (!is_node_live(pin_node(src)) || !is_node_live(pin_node(dst)))
      return false;
    if (is_pin_occupied(m_scene, *m_types, m_pin_type[src], src, m_pin_type[dst], dst))
      return false;

    if (!m_scene.restore_connector(edge))
      return false;
    ++m_live_edges;
    return true;
  }

  auto Graph::set_value(NodeId node, StringView text) -> bool
  {
    if (node >= node_count() || m_node_value_type[node] == ValueType::None)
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
    if (node >= node_count())
      return false;
    m_node_title[node] = String(title);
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
    return m_scene.is_card_live(node);
  }

  auto Graph::node_title(NodeId node) const noexcept -> StringView
  {
    if (node >= node_count())
      return {};
    return m_node_title[node];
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
    return m_scene.is_connector_live(edge);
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

  // --- Groups (stubs: implemented in milestone 7) ---
  auto Graph::add_group(Span<const NodeId>, StringView) -> au::ResultT<GroupId, GroupError>
  {
    return au::fail(GroupError::Empty);
  }
  auto Graph::collapse(GroupId) -> bool { return false; }
  auto Graph::expand(GroupId) -> bool { return false; }
  auto Graph::ungroup(GroupId) -> bool { return false; }
  auto Graph::regroup(GroupId) -> bool { return false; }
  auto Graph::set_group_title(GroupId, StringView) -> bool { return false; }
  auto Graph::replace_group_member(NodeId, NodeId) -> bool { return false; }
  auto Graph::group_count() const noexcept -> u32 { return 0; }
  auto Graph::group_title(GroupId) const noexcept -> StringView { return {}; }
  auto Graph::group_members(GroupId) const noexcept -> Span<const NodeId> { return {}; }
  auto Graph::is_group_collapsed(GroupId) const noexcept -> bool { return false; }
  auto Graph::is_group_dissolved(GroupId) const noexcept -> bool { return true; }
  auto Graph::group_proxy(GroupId) const noexcept -> NodeId { return INVALID_INDEX; }
  auto Graph::node_group(NodeId) const noexcept -> GroupId { return INVALID_GROUP; }
  auto Graph::node_state(NodeId node) const noexcept -> RecordState
  {
    return is_node_live(node) ? RecordState::Live : RecordState::Removed;
  }
  auto Graph::edge_state(EdgeId edge) const noexcept -> RecordState
  {
    return is_edge_live(edge) ? RecordState::Live : RecordState::Removed;
  }
  auto Graph::is_proxy_node(NodeId) const noexcept -> bool { return false; }
  auto Graph::is_proxy_edge(EdgeId) const noexcept -> bool { return false; }
  auto Graph::proxy_pin_source(PinId pin) const noexcept -> PinId { return pin; }
} // namespace lb
