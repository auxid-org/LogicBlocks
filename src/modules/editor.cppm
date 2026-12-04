// LogicBlocks: The Visual Logic Engine
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
// Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
//
// This source code is licensed under the Apache License, Version 2.0.
// A copy of this license is included in the LICENSE file at the root of this project,
// and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.

export module logicblocks.editor;

import logicblocks.types;
import logicblocks.node_library;
import logicblocks.graph;
import logicblocks.history;

export namespace lb
{
  // Hit sizes in screen pixels; the editor divides them by the zoom to get world units.
  inline constexpr f32 PIN_PICK_RADIUS_PX = 10.0f;
  inline constexpr f32 WIRE_SNAP_RADIUS_PX = 28.0f;
  inline constexpr f32 EDGE_PICK_DISTANCE_PX = 6.0f;
  // Half-size, in world units, of the box pick_connector searches in large graphs.
  inline constexpr f32 EDGE_SEARCH_HALF_SIZE = 1024.0f;

  enum class PointerTarget : u8
  {
    Empty,
    Node,
    Pin,
    Edge,
  };

  // What is under a point, by priority: a pin within PIN_PICK_RADIUS_PX (nearest wins), then a
  // node, then an edge within EDGE_PICK_DISTANCE_PX, else Empty. A pin on a group's proxy node is
  // picked as that Node (proxies are view-only, so no wire starts from them). Only the field for `target` is set;
  // the others are INVALID_INDEX, except that `node` is also set to the pin's node for a Pin.
  struct Pick
  {
    PointerTarget target = PointerTarget::Empty;
    NodeId node = INVALID_INDEX;
    PinId pin = INVALID_INDEX;
    EdgeId edge = INVALID_INDEX;
  };

  // The wire being dragged out of a pin. (x0, y0) is always the output end and (x1, y1) the input
  // end: the dragged pin's end sits on its marker, and the free end follows the pointer, or sits on
  // `snap_pin`'s marker while snapped. `rgba` is the dragged pin's type colour.
  struct WirePreview
  {
    bool active = false;
    bool snapped = false;
    PinId from = INVALID_INDEX;
    PinId snap_pin = INVALID_INDEX;
    f32 x0 = 0.0f;
    f32 y0 = 0.0f;
    f32 x1 = 0.0f;
    f32 y1 = 0.0f;
    u32 rgba = 0u;
  };

  // Turns pointer input (in world coordinates) and editing commands into graph edits, and records
  // every edit in a History so it can be undone. Node selection lives in the graph's scene
  // (Scene2D::selection / primary); the editor adds one selected edge, which excludes node
  // selection (selecting an edge clears the nodes and vice versa).
  //
  // Pointer rules:
  //   pointer_down first cancels any gesture still in progress.
  //   pointer_down on a Pin starts a wire from it, with the free end at the pointer; the selection
  //     is left alone.
  //   pointer_down on a Node: with shift, toggles it in the selection and does not drag. Without
  //     shift, selects only it unless it is already selected, sets Scene2D::primary to it (also when
  //     it was already selected) and starts dragging the whole selection. Either way the edge
  //     selection is cleared.
  //   pointer_down on an Edge selects only that edge.
  //   pointer_down on Empty clears both selections unless shift is held (the caller may then pan).
  //   pointer_move while dragging nodes moves every selected node by the pointer's delta since the
  //     last event. While wiring, it updates the preview and snaps to the nearest pin within
  //     WIRE_SNAP_RADIUS_PX that accepts the wire (Graph::can_connect_replacing). Otherwise it
  //     updates hovered_pin() and hovered_node() from pick().
  //   pointer_up moves to the point first, then ends the gesture: a node drag records one
  //     MoveNodes edit if the total delta is non-zero; a snapped wire is connected with connect().
  //
  // Read-only mode (when graph().is_read_only() is true):
  //   pointer_down on a Pin returns PointerTarget::Pin without starting a wire; pointer_down on a
  //   Node still selects as usual without starting a drag; add_node, connect, delete_selection,
  //   set_value, group_selection, ungroup, undo, and redo all reject without touching History;
  //   toggle_group still folds/unfolds existing groups without recording in History.
  class Editor
  {
public:
    // The graph, history and library must outlive the editor or the next bind().
    Editor(Graph &graph, History &history, const NodeLibrary &library);

    // Switches to another graph and its history. Cancels any gesture and clears the hover state
    // and the edge selection (node selection belongs to each graph's scene and is kept).
    auto bind(Graph &graph, History &history) -> void;

    // Screen pixels per world unit, as Camera2D::zoom. Values <= 0 are ignored.
    auto set_zoom(f32 zoom) -> void;

    [[nodiscard]] auto pick(f32 wx, f32 wy) const -> Pick;

    // --- Pointer (world coordinates) ---
    auto pointer_down(f32 wx, f32 wy, bool shift) -> PointerTarget;
    auto pointer_move(f32 wx, f32 wy) -> void;
    auto pointer_up(f32 wx, f32 wy) -> void;
    // Aborts the gesture: a wire is dropped, and dragged nodes go back to where the drag started
    // without recording anything.
    auto cancel() -> void;

    // --- Commands (each successful one records exactly one Edit) ---
    // Instantiates the template with its top-left corner at (x, y). If `wire_from` is a live node,
    // connects one of its outputs to one of the new node's inputs (never the other way): the first (output row, input row) pair, outputs outer and inputs inner, both in row
    // order, for which Graph::can_connect holds. Records AddNodes with the node and that edge.
    // Returns INVALID_INDEX (and records nothing) if read-only or instantiate fails.
    auto add_node(TemplateId id, f32 x, f32 y, NodeId wire_from = INVALID_INDEX) -> NodeId;
    // Joins two pins like Graph::connect. If that fails only with PinOccupied, removes the edge
    // occupying the pin (the data input, or the exec output) and connects again. Records AddEdge
    // with the removed edge in `replaced`. Fails with GraphError::ReadOnly while read-only; on
    // failure nothing changes and nothing is recorded.
    auto connect(PinId a, PinId b) -> au::ResultT<EdgeId, GraphError>;
    // Removes the selected edge if there is one, else every selected live node except proxies
    // (RemoveNodes, with the hidden edges in removal order). Clears the edge selection. False if
    // read-only or nothing was removed.
    auto delete_selection() -> bool;
    // Stores the text (Graph::set_value) and records SetValue. Returns whether an edit was
    // recorded: true also for text that is invalid for the value type (it is stored and the node
    // flagged). False, recording nothing, if read-only, for an invalid or removed node, a node
    // without a value, or text equal to the current value.
    auto set_value(NodeId node, StringView text) -> bool;

    // --- Groups (each successful one records exactly one Edit unless read-only) ---
    // Groups the selected live nodes (selection order, proxies skipped) under `title` and
    // collapses the group; records Group and selects only the proxy. INVALID_GROUP, recording
    // nothing, if read-only or Graph::add_group or collapse fails.
    auto group_selection(StringView title) -> GroupId;
    // On a proxy node: expands its group (Expand). On a live member of an expanded group that is
    // not dissolved: collapses it (Collapse). False otherwise. Still folds while read-only,
    // without recording in History.
    auto toggle_group(NodeId node) -> bool;
    // Dissolves the group of a proxy node or member (Ungroup, with was_collapsed). False if
    // read-only or the node has no group that is not dissolved.
    auto ungroup(NodeId node) -> bool;

    // Cancel any gesture, then History::undo / redo. Afterwards an edge selection or hover that
    // is no longer live is cleared. False, leaving History untouched, while read-only.
    auto undo() -> bool;
    auto redo() -> bool;

    // --- State ---
    [[nodiscard]] auto wire() const noexcept -> const WirePreview &
    {
      return m_wire;
    }
    [[nodiscard]] auto is_dragging_nodes() const noexcept -> bool
    {
      return m_dragging;
    }
    [[nodiscard]] auto hovered_pin() const noexcept -> PinId
    {
      return m_hovered_pin;
    }
    [[nodiscard]] auto hovered_node() const noexcept -> NodeId
    {
      return m_hovered_node;
    }
    [[nodiscard]] auto selected_edge() const noexcept -> EdgeId
    {
      return m_selected_edge;
    }
    [[nodiscard]] auto graph() noexcept -> Graph &
    {
      return *m_graph;
    }
    [[nodiscard]] auto history() noexcept -> History &
    {
      return *m_history;
    }

private:
    Graph *m_graph;
    History *m_history;
    const NodeLibrary *m_library;
    f32 m_zoom = 1.0f;

    WirePreview m_wire;
    bool m_dragging = false;
    Vec<NodeId> m_drag_nodes;
    f32 m_drag_dx = 0.0f;
    f32 m_drag_dy = 0.0f;
    f32 m_last_x = 0.0f;
    f32 m_last_y = 0.0f;

    PinId m_hovered_pin = INVALID_INDEX;
    NodeId m_hovered_node = INVALID_INDEX;
    EdgeId m_selected_edge = INVALID_INDEX;
  };
} // namespace lb
