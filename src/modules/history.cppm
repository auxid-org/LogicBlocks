// LogicBlocks: The Visual Logic Engine
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
// Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
//
// This source code is licensed under the Apache License, Version 2.0.
// A copy of this license is included in the LICENSE file at the root of this project,
// and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.

export module logicblocks.history;

import logicblocks.types;
import logicblocks.graph;

export namespace lb
{
  enum class EditKind : u8
  {
    AddNodes,    // `nodes` were added, with `edges` wired to them in the same step
    RemoveNodes, // `nodes` were removed; `edges` are the live edges that were hidden with them
    MoveNodes,   // `nodes` were each moved by (dx, dy)
    AddEdge,     // edges[0] was connected; `replaced` was removed first to free a pin (or INVALID_INDEX)
    RemoveEdges, // `edges` were removed
    SetValue,    // nodes[0]'s value changed from `before` to `after`
    Group,       // `group` was created (Graph::add_group) and collapsed
    Collapse,    // `group` was collapsed
    Expand,      // `group` was expanded
    Ungroup,     // `group` was dissolved; `was_collapsed` says whether it was collapsed before
  };

  // One user-level step, recorded after it has been applied to the graph. Because Graph never
  // erases records, undo and redo only hide, restore, move or re-set them, so ids stay valid.
  //
  // Undo, by kind (redo does the opposite, in the original order):
  //   AddNodes:    remove_node for each node, last first (their edges are hidden with them).
  //   RemoveNodes: restore_node for each node, then restore_edge for each edge.
  //   MoveNodes:   move every node by (-dx, -dy).
  //   AddEdge:     remove_edge(edges[0]), then restore_edge(replaced) if valid.
  //   RemoveEdges: restore_edge for each edge.
  //   SetValue:    set_value(nodes[0], before).
  //   Group:       ungroup(group).            Redo: regroup(group), then collapse(group).
  //   Collapse:    expand(group).             Redo: collapse(group).
  //   Expand:      collapse(group).           Redo: expand(group).
  //   Ungroup:     regroup(group), then collapse(group) if was_collapsed.   Redo: ungroup(group).
  // Redo of AddNodes restores the nodes, then the edges; redo of RemoveNodes removes the nodes
  // again; redo of AddEdge removes `replaced` (if valid) and then restores edges[0].
  struct Edit
  {
    EditKind kind = EditKind::AddNodes;
    Vec<NodeId> nodes;
    Vec<EdgeId> edges;
    EdgeId replaced = INVALID_INDEX;
    f32 dx = 0.0f;
    f32 dy = 0.0f;
    String before;
    String after;
    GroupId group = INVALID_GROUP;
    bool was_collapsed = false;
  };

  // Undo and redo stacks for one graph.
  class History
  {
public:
    static constexpr u32 DEFAULT_LIMIT = 512u;

    explicit History(u32 limit = DEFAULT_LIMIT);

    // Records an applied edit. Clears the redo stack. Once more than `limit` edits are kept, the
    // oldest is dropped (a limit of 0 keeps nothing).
    auto push(Edit edit) -> void;

    // Reverts the newest edit and moves it to the redo stack. False if there is nothing to undo
    // or the graph is read-only.
    auto undo(Graph &graph) -> bool;
    // Re-applies the newest undone edit and moves it back. False if there is nothing to redo
    // or the graph is read-only.
    auto redo(Graph &graph) -> bool;

    auto clear() -> void;

    [[nodiscard]] auto can_undo() const noexcept -> bool;
    [[nodiscard]] auto can_redo() const noexcept -> bool;
    [[nodiscard]] auto undo_count() const noexcept -> u32;
    [[nodiscard]] auto redo_count() const noexcept -> u32;
    [[nodiscard]] auto limit() const noexcept -> u32;
    // The edit undo() would revert next, or nullptr.
    [[nodiscard]] auto peek_undo() const noexcept -> const Edit *;
    // The edit redo() would re-apply next, or nullptr.
    [[nodiscard]] auto peek_redo() const noexcept -> const Edit *;

private:
    u32 m_limit;
    Vec<Edit> m_undo; // oldest first
    Vec<Edit> m_redo; // oldest undone last, so back() is the next redo
  };
} // namespace lb
