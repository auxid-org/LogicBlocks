// LogicBlocks: The Visual Logic Engine
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
// Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
//
// This source code is licensed under the Apache License, Version 2.0.
// A copy of this license is included in the LICENSE file at the root of this project,
// and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.

module;

#include <utility>

module logicblocks.editor;

namespace lb
{
  namespace
  {
    auto clear_dead_state(const Graph &graph, EdgeId &selected_edge, NodeId &hovered_node, PinId &hovered_pin) -> void
    {
      if (selected_edge != INVALID_INDEX && !graph.is_edge_live(selected_edge))
        selected_edge = INVALID_INDEX;
      if (hovered_node != INVALID_INDEX && !graph.is_node_live(hovered_node))
      {
        hovered_node = INVALID_INDEX;
        hovered_pin = INVALID_INDEX;
      }
      if (hovered_pin != INVALID_INDEX && !graph.is_node_live(graph.pin_node(hovered_pin)))
        hovered_pin = INVALID_INDEX;
    }
  } // namespace
  Editor::Editor(Graph &graph, History &history, const NodeLibrary &library)
      : m_graph(&graph), m_history(&history), m_library(&library)
  {
  }

  auto Editor::bind(Graph &graph, History &history) -> void
  {
    cancel();
    m_graph = &graph;
    m_history = &history;
    m_hovered_pin = INVALID_INDEX;
    m_hovered_node = INVALID_INDEX;
    m_selected_edge = INVALID_INDEX;
  }

  auto Editor::set_zoom(f32 zoom) -> void
  {
    if (zoom > 0.0f)
      m_zoom = zoom;
  }

  auto Editor::pick(f32 wx, f32 wy) const -> Pick
  {
    const auto &sc = m_graph->scene();

    const PinId pin = sc.pick_marker(wx, wy, PIN_PICK_RADIUS_PX / m_zoom);
    if (pin != INVALID_INDEX)
    {
      const NodeId owner = m_graph->pin_node(pin);
      if (m_graph->is_proxy_node(owner))
      {
        return Pick{
            .target = PointerTarget::Node,
            .node = owner,
            .pin = INVALID_INDEX,
            .edge = INVALID_INDEX,
        };
      }
      return Pick{
          .target = PointerTarget::Pin,
          .node = owner,
          .pin = pin,
          .edge = INVALID_INDEX,
      };
    }

    const NodeId node = sc.pick_card(wx, wy);
    if (node != INVALID_INDEX)
    {
      return Pick{
          .target = PointerTarget::Node,
          .node = node,
          .pin = INVALID_INDEX,
          .edge = INVALID_INDEX,
      };
    }

    const Aabb2D search_box{
        wx - EDGE_SEARCH_HALF_SIZE,
        wy - EDGE_SEARCH_HALF_SIZE,
        wx + EDGE_SEARCH_HALF_SIZE,
        wy + EDGE_SEARCH_HALF_SIZE,
    };
    const EdgeId edge = sc.pick_connector(wx, wy, EDGE_PICK_DISTANCE_PX / m_zoom, search_box);
    if (edge != INVALID_INDEX)
    {
      return Pick{
          .target = PointerTarget::Edge,
          .node = INVALID_INDEX,
          .pin = INVALID_INDEX,
          .edge = edge,
      };
    }

    return Pick{};
  }

  auto Editor::pointer_down(f32 wx, f32 wy, bool shift) -> PointerTarget
  {
    cancel();

    auto &sc = m_graph->scene();
    const Pick hit = pick(wx, wy);

    switch (hit.target)
    {
    case PointerTarget::Pin:
    {
      if (m_graph->is_proxy_node(hit.node))
        return PointerTarget::Empty;
      if (m_graph->is_read_only())
        return PointerTarget::Pin;
      const Marker2D &m = sc.markers[hit.pin];
      m_wire = WirePreview{};
      m_wire.active = true;
      m_wire.from = hit.pin;
      m_wire.rgba = m.rgba;
      if (m_graph->pin_direction(hit.pin) == PinDirection::Output)
      {
        m_wire.x0 = m.world_x;
        m_wire.y0 = m.world_y;
        m_wire.x1 = wx;
        m_wire.y1 = wy;
      }
      else
      {
        m_wire.x0 = wx;
        m_wire.y0 = wy;
        m_wire.x1 = m.world_x;
        m_wire.y1 = m.world_y;
      }
      return PointerTarget::Pin;
    }

    case PointerTarget::Node:
      m_selected_edge = INVALID_INDEX;
      if (shift)
      {
        sc.toggle_selected(hit.node);
        return PointerTarget::Node;
      }
      if (!sc.is_selected(hit.node))
        sc.select_only(hit.node);
      sc.primary = hit.node;
      if (!m_graph->is_read_only())
      {
        m_dragging = true;
        m_drag_nodes = sc.selection;
        m_drag_dx = 0.0f;
        m_drag_dy = 0.0f;
        m_last_x = wx;
        m_last_y = wy;
      }
      return PointerTarget::Node;

    case PointerTarget::Edge:
      sc.clear_selection();
      m_selected_edge = hit.edge;
      return PointerTarget::Edge;

    case PointerTarget::Empty:
      if (!shift)
      {
        sc.clear_selection();
        m_selected_edge = INVALID_INDEX;
      }
      return PointerTarget::Empty;
    }

    return PointerTarget::Empty;
  }

  auto Editor::pointer_move(f32 wx, f32 wy) -> void
  {
    if (m_dragging)
    {
      const f32 dx = wx - m_last_x;
      const f32 dy = wy - m_last_y;
      m_last_x = wx;
      m_last_y = wy;
      if (dx != 0.0f || dy != 0.0f)
      {
        m_drag_dx += dx;
        m_drag_dy += dy;
        for (NodeId n : m_drag_nodes)
        {
          const Aabb2D r = m_graph->node_rect(n);
          m_graph->move_node(n, r.min_x + dx, r.min_y + dy);
        }
      }
      return;
    }

    if (m_wire.active)
    {
      const auto &sc = m_graph->scene();
      const PinId snap = sc.pick_marker(wx, wy, WIRE_SNAP_RADIUS_PX / m_zoom, [&](u32 m) {
        return m_graph->can_connect_replacing(m_wire.from, m);
      });
      m_wire.snapped = (snap != INVALID_INDEX);
      m_wire.snap_pin = snap;
      const f32 end_x = m_wire.snapped ? sc.markers[snap].world_x : wx;
      const f32 end_y = m_wire.snapped ? sc.markers[snap].world_y : wy;
      if (m_graph->pin_direction(m_wire.from) == PinDirection::Output)
      {
        m_wire.x1 = end_x;
        m_wire.y1 = end_y;
      }
      else
      {
        m_wire.x0 = end_x;
        m_wire.y0 = end_y;
      }
      return;
    }

    const Pick hit = pick(wx, wy);
    m_hovered_pin = hit.pin;
    m_hovered_node = hit.node;
  }

  auto Editor::pointer_up(f32 wx, f32 wy) -> void
  {
    if (m_dragging)
    {
      pointer_move(wx, wy);
      m_dragging = false;
      if ((m_drag_dx != 0.0f || m_drag_dy != 0.0f) && !m_drag_nodes.empty() && !m_graph->is_read_only())
      {
        Edit edit;
        edit.kind = EditKind::MoveNodes;
        edit.nodes = std::move(m_drag_nodes);
        edit.dx = m_drag_dx;
        edit.dy = m_drag_dy;
        m_history->push(std::move(edit));
      }
      m_drag_nodes.clear();
      m_drag_dx = 0.0f;
      m_drag_dy = 0.0f;
      return;
    }

    if (m_wire.active)
    {
      pointer_move(wx, wy);
      const PinId from = m_wire.from;
      const bool snapped = m_wire.snapped;
      const PinId snap_pin = m_wire.snap_pin;
      m_wire = WirePreview{};
      if (snapped)
        (void)connect(from, snap_pin);
      return;
    }

    pointer_move(wx, wy);
  }

  auto Editor::cancel() -> void
  {
    if (m_dragging)
    {
      for (NodeId n : m_drag_nodes)
      {
        const Aabb2D r = m_graph->node_rect(n);
        m_graph->move_node(n, r.min_x - m_drag_dx, r.min_y - m_drag_dy);
      }
      m_dragging = false;
      m_drag_nodes.clear();
      m_drag_dx = 0.0f;
      m_drag_dy = 0.0f;
    }
    m_wire = WirePreview{};
  }

  auto Editor::add_node(TemplateId id, f32 x, f32 y, NodeId wire_from) -> NodeId
  {
    if (m_graph->is_read_only())
      return INVALID_INDEX;
    auto res = m_graph->instantiate(*m_library, id, x, y);
    if (res.is_err())
      return INVALID_INDEX;

    const NodeId node = res.unwrap();
    Edit edit;
    edit.kind = EditKind::AddNodes;
    edit.nodes.push_back(node);

    if (m_graph->is_node_live(wire_from))
    {
      bool connected = false;
      for (u32 out_row = 0u; !connected; ++out_row)
      {
        const PinId out_pin = m_graph->node_output(wire_from, out_row);
        if (out_pin == INVALID_INDEX)
          break;
        for (u32 in_row = 0u;; ++in_row)
        {
          const PinId in_pin = m_graph->node_input(node, in_row);
          if (in_pin == INVALID_INDEX)
            break;
          if (m_graph->can_connect(out_pin, in_pin))
          {
            auto edge_res = m_graph->connect(out_pin, in_pin);
            if (edge_res.is_ok())
              edit.edges.push_back(edge_res.unwrap());
            connected = true;
            break;
          }
        }
      }
    }

    m_history->push(std::move(edit));
    return node;
  }

  auto Editor::connect(PinId a, PinId b) -> au::ResultT<EdgeId, GraphError>
  {
    if (m_graph->is_read_only())
      return au::fail(GraphError::ReadOnly);
    auto res = m_graph->connect(a, b);
    if (res.is_ok())
    {
      Edit edit;
      edit.kind = EditKind::AddEdge;
      edit.edges.push_back(res.unwrap());
      m_history->push(std::move(edit));
      return res;
    }

    if (res.unwrap_err() != GraphError::PinOccupied)
      return res;

    const PinId src = (m_graph->pin_direction(a) == PinDirection::Output) ? a : b;
    const PinId dst = (m_graph->pin_direction(a) == PinDirection::Input) ? a : b;
    Vec<EdgeId> existing;
    if (!m_graph->types().is_exec(m_graph->pin_type(dst)) && m_graph->pin_edge_count(dst) > 0u)
      m_graph->pin_edges(dst, existing);
    else
      m_graph->pin_edges(src, existing);

    if (existing.empty())
      return res;

    const EdgeId replaced = existing[0];
    m_graph->remove_edge(replaced);
    auto retry = m_graph->connect(a, b);
    if (retry.is_err())
    {
      m_graph->restore_edge(replaced);
      return retry;
    }

    Edit edit;
    edit.kind = EditKind::AddEdge;
    edit.edges.push_back(retry.unwrap());
    edit.replaced = replaced;
    m_history->push(std::move(edit));
    return retry;
  }

  auto Editor::delete_selection() -> bool
  {
    if (m_graph->is_read_only())
      return false;

    if (m_selected_edge != INVALID_INDEX)
    {
      const EdgeId edge = m_selected_edge;
      m_selected_edge = INVALID_INDEX;
      if (!m_graph->remove_edge(edge))
        return false;
      Edit edit;
      edit.kind = EditKind::RemoveEdges;
      edit.edges.push_back(edge);
      m_history->push(std::move(edit));
      return true;
    }

    const Vec<NodeId> selected = m_graph->scene().selection;
    if (selected.empty())
      return false;

    Edit edit;
    edit.kind = EditKind::RemoveNodes;
    for (NodeId n : selected)
    {
      if (!m_graph->is_proxy_node(n) && m_graph->remove_node(n, &edit.edges))
        edit.nodes.push_back(n);
    }
    if (edit.nodes.empty())
      return false;

    clear_dead_state(*m_graph, m_selected_edge, m_hovered_node, m_hovered_pin);

    m_history->push(std::move(edit));
    return true;
  }

  auto Editor::set_value(NodeId node, StringView text) -> bool
  {
    if (m_graph->is_read_only())
      return false;

    if (!m_graph->is_node_live(node) || m_graph->node_value_type(node) == ValueType::None)
      return false;

    const StringView current = m_graph->node_value(node);
    if (current == text)
      return false;

    Edit edit;
    edit.kind = EditKind::SetValue;
    edit.nodes.push_back(node);
    edit.before = String(current);
    edit.after = String(text);
    (void)m_graph->set_value(node, text);
    m_history->push(std::move(edit));
    return true;
  }

  auto Editor::undo() -> bool
  {
    if (m_graph->is_read_only())
      return false;
    cancel();
    if (!m_history->undo(*m_graph))
      return false;
    clear_dead_state(*m_graph, m_selected_edge, m_hovered_node, m_hovered_pin);
    return true;
  }

  auto Editor::redo() -> bool
  {
    if (m_graph->is_read_only())
      return false;
    cancel();
    if (!m_history->redo(*m_graph))
      return false;
    clear_dead_state(*m_graph, m_selected_edge, m_hovered_node, m_hovered_pin);
    return true;
  }

  // --- Groups ---
  auto Editor::group_selection(StringView title) -> GroupId
  {
    cancel();
    if (m_graph->is_read_only())
      return INVALID_GROUP;
    auto &sc = m_graph->scene();
    Vec<NodeId> members;
    members.reserve(sc.selection.size());
    for (NodeId n : sc.selection)
    {
      if (m_graph->is_node_live(n) && !m_graph->is_proxy_node(n))
        members.push_back(n);
    }

    auto res = m_graph->add_group(Span<const NodeId>(members.data(), members.size()), title);
    if (res.is_err())
      return INVALID_GROUP;

    const GroupId g = res.unwrap();
    if (!m_graph->collapse(g))
    {
      (void)m_graph->ungroup(g);
      return INVALID_GROUP;
    }

    const NodeId proxy = m_graph->group_proxy(g);
    m_selected_edge = INVALID_INDEX;
    sc.select_only(proxy);
    clear_dead_state(*m_graph, m_selected_edge, m_hovered_node, m_hovered_pin);

    Edit edit;
    edit.kind = EditKind::Group;
    edit.group = g;
    m_history->push(std::move(edit));
    return g;
  }

  auto Editor::toggle_group(NodeId node) -> bool
  {
    cancel();
    if (!m_graph->is_node_live(node))
      return false;

    const GroupId g = m_graph->node_group(node);
    if (g == INVALID_GROUP || m_graph->is_group_dissolved(g))
      return false;

    Edit edit;
    edit.group = g;
    if (m_graph->is_proxy_node(node))
    {
      if (!m_graph->expand(g))
        return false;
      edit.kind = EditKind::Expand;
    }
    else
    {
      if (m_graph->is_group_collapsed(g))
        return false;
      if (!m_graph->collapse(g))
        return false;
      edit.kind = EditKind::Collapse;
    }

    clear_dead_state(*m_graph, m_selected_edge, m_hovered_node, m_hovered_pin);
    if (!m_graph->is_read_only())
      m_history->push(std::move(edit));
    return true;
  }

  auto Editor::ungroup(NodeId node) -> bool
  {
    cancel();
    if (m_graph->is_read_only())
      return false;
    if (node >= m_graph->node_count())
      return false;

    const GroupId g = m_graph->node_group(node);
    if (g == INVALID_GROUP || m_graph->is_group_dissolved(g))
      return false;

    const bool was_collapsed = m_graph->is_group_collapsed(g);
    if (!m_graph->ungroup(g))
      return false;

    clear_dead_state(*m_graph, m_selected_edge, m_hovered_node, m_hovered_pin);

    Edit edit;
    edit.kind = EditKind::Ungroup;
    edit.group = g;
    edit.was_collapsed = was_collapsed;
    m_history->push(std::move(edit));
    return true;
  }
} // namespace lb
