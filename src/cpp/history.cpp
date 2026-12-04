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

module logicblocks.history;

namespace lb
{
  History::History(u32 limit) : m_limit(limit)
  {
  }

  auto History::push(Edit edit) -> void
  {
    m_redo.clear();
    if (m_limit == 0u)
      return;
    if (m_undo.size() >= m_limit)
      m_undo.erase(m_undo.begin(), m_undo.begin() + (m_undo.size() - m_limit + 1u));
    m_undo.push_back(std::move(edit));
  }

  auto History::undo(Graph &graph) -> bool
  {
    if (m_undo.empty() || graph.is_read_only())
      return false;

    Edit edit = std::move(m_undo.back());
    m_undo.pop_back();

    switch (edit.kind)
    {
    case EditKind::AddNodes:
      for (usize i = edit.nodes.size(); i > 0u; --i)
        graph.remove_node(edit.nodes[i - 1u]);
      break;
    case EditKind::RemoveNodes:
      for (NodeId n : edit.nodes)
        graph.restore_node(n);
      for (EdgeId e : edit.edges)
        graph.restore_edge(e);
      break;
    case EditKind::MoveNodes:
      for (NodeId n : edit.nodes)
      {
        const Aabb2D r = graph.node_rect(n);
        graph.move_node(n, r.min_x - edit.dx, r.min_y - edit.dy);
      }
      break;
    case EditKind::AddEdge:
      if (!edit.edges.empty())
        graph.remove_edge(edit.edges[0]);
      if (edit.replaced != INVALID_INDEX)
        graph.restore_edge(edit.replaced);
      break;
    case EditKind::RemoveEdges:
      for (EdgeId e : edit.edges)
        graph.restore_edge(e);
      break;
    case EditKind::SetValue:
      if (!edit.nodes.empty())
      {
        const StringView val = edit.before;
        graph.set_value(edit.nodes[0], val);
      }
      break;
    case EditKind::Group:
      graph.ungroup(edit.group);
      break;
    case EditKind::Collapse:
      graph.expand(edit.group);
      break;
    case EditKind::Expand:
      graph.collapse(edit.group);
      break;
    case EditKind::Ungroup:
      if (graph.regroup(edit.group) && edit.was_collapsed)
        graph.collapse(edit.group);
      break;
    }

    m_redo.push_back(std::move(edit));
    return true;
  }

  auto History::redo(Graph &graph) -> bool
  {
    if (m_redo.empty() || graph.is_read_only())
      return false;

    Edit edit = std::move(m_redo.back());
    m_redo.pop_back();

    switch (edit.kind)
    {
    case EditKind::AddNodes:
      for (NodeId n : edit.nodes)
        graph.restore_node(n);
      for (EdgeId e : edit.edges)
        graph.restore_edge(e);
      break;
    case EditKind::RemoveNodes:
      for (NodeId n : edit.nodes)
        graph.remove_node(n);
      break;
    case EditKind::MoveNodes:
      for (NodeId n : edit.nodes)
      {
        const Aabb2D r = graph.node_rect(n);
        graph.move_node(n, r.min_x + edit.dx, r.min_y + edit.dy);
      }
      break;
    case EditKind::AddEdge:
      if (edit.replaced != INVALID_INDEX)
        graph.remove_edge(edit.replaced);
      if (!edit.edges.empty())
        graph.restore_edge(edit.edges[0]);
      break;
    case EditKind::RemoveEdges:
      for (EdgeId e : edit.edges)
        graph.remove_edge(e);
      break;
    case EditKind::SetValue:
      if (!edit.nodes.empty())
      {
        const StringView val = edit.after;
        graph.set_value(edit.nodes[0], val);
      }
      break;
    case EditKind::Group:
      if (graph.regroup(edit.group))
        graph.collapse(edit.group);
      break;
    case EditKind::Collapse:
      graph.collapse(edit.group);
      break;
    case EditKind::Expand:
      graph.expand(edit.group);
      break;
    case EditKind::Ungroup:
      graph.ungroup(edit.group);
      break;
    }

    m_undo.push_back(std::move(edit));
    return true;
  }

  auto History::clear() -> void
  {
    m_undo.clear();
    m_redo.clear();
  }

  auto History::can_undo() const noexcept -> bool
  {
    return !m_undo.empty();
  }

  auto History::can_redo() const noexcept -> bool
  {
    return !m_redo.empty();
  }

  auto History::undo_count() const noexcept -> u32
  {
    return static_cast<u32>(m_undo.size());
  }

  auto History::redo_count() const noexcept -> u32
  {
    return static_cast<u32>(m_redo.size());
  }

  auto History::limit() const noexcept -> u32
  {
    return m_limit;
  }

  auto History::peek_undo() const noexcept -> const Edit *
  {
    return m_undo.empty() ? nullptr : &m_undo.back();
  }

  auto History::peek_redo() const noexcept -> const Edit *
  {
    return m_redo.empty() ? nullptr : &m_redo.back();
  }
} // namespace lb
