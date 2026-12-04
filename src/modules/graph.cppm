// LogicBlocks: The Visual Logic Engine
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
// Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
//
// This source code is licensed under the Apache License, Version 2.0.
// A copy of this license is included in the LICENSE file at the root of this project,
// and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.

export module logicblocks.graph;

import logicblocks.types;
import logicblocks.type_registry;
import logicblocks.node_library;

export namespace lb
{
  enum class GraphError : u8
  {
    InvalidTemplate,   // instantiate(): unknown TemplateId
    InvalidPinType,    // add_node(): a pin's type is not valid in the graph's TypeRegistry (checked first)
    TooManyPins,       // add_node(): more than MAX_PINS_PER_SIDE inputs or outputs
    InvalidPin,        // connect(): a PinId out of range
    DeadNode,          // connect(): a pin's node has been removed
    SameNode,          // connect(): both pins are on one node
    SameDirection,     // connect(): two inputs or two outputs
    IncompatibleTypes, // connect(): TypeRegistry::compatible() is false
    DuplicateEdge,     // connect(): a live edge already joins these two pins
    PinOccupied,       // connect(): the input is a data pin, or the output an exec pin, that already has a live edge
    GroupPin,          // connect(): a pin is on a group's proxy node (checked right after DeadNode)
    ReadOnly,          // any edit while is_read_only() is true
  };

  enum class GroupError : u8
  {
    Empty,          // add_group(): no members
    InvalidNode,    // add_group(): a member is invalid, not live, a proxy node, or listed twice
    AlreadyGrouped, // add_group(): a member belongs to another group that is not dissolved
    ReadOnly,       // add_group(): graph is read-only
  };

  // A node's or edge's state. Removed is what remove_* does; Collapsed means hidden only because a
  // collapsed group holds the node (or an end of the edge). Both are hidden and not live.
  enum class RecordState : u8
  {
    Live,
    Removed,
    Collapsed,
  };

  inline constexpr u32 GROUP_HEADER_RGBA = 0xFFE88C8Fu; // ABGR packed like pack_rgba8: #8F8CE8

  struct NodeDesc
  {
    StringView title;
    u32 header_rgba = 0xFF555555u;
    Span<const PinSpec> pins; // display order; inputs and outputs may be interleaved
    ValueType value_type = ValueType::None;
    StringView value; // stored even when invalid (then the node is flagged as an error)
    f32 x = 0.0f;     // top-left corner, world units
    f32 y = 0.0f;
    TemplateId template_id = INVALID_TEMPLATE; // recorded for the node; add_node does not look it up
    NodeKind kind = NodeKind::Builtin;          // recorded as given
    SymbolId symbol = INVALID_SYMBOL;           // the function a Call / Entry / Return node belongs to
    NodeStyle style = NodeStyle::Auto;          // see resolve_node_style
  };

  // The style a node gets: `style` unless it is Auto. Auto is Call, Entry, Return or Group for
  // those kinds; for a Builtin node, Value if it has a value and no input pins, else Action if it
  // has an exec pin, else Pure.
  [[nodiscard]] auto resolve_node_style(NodeStyle style, NodeKind kind, ValueType value_type, bool has_inputs,
                                        bool has_exec) noexcept -> NodeStyle;

  // One editable node graph: nodes with typed pins, joined by edges that run from an output pin to
  // an input pin. The graph owns an iavis::Scene2D holding exactly the records Canvas2D draws, and
  // its ids are those records' indices (NodeId = card, PinId = marker, EdgeId = connector).
  //
  // Nothing is ever erased: removing a node or edge hides it, so ids stay valid and every removal
  // can be undone with restore_*. Counts (node_count() etc.) include removed records. A future
  // copy/paste must not copy keys (copies start with "").
  //
  // Read-only mode (set_read_only(true)): every structural, value, title, key, and group-membership
  // edit fails (GraphError::ReadOnly, GroupError::ReadOnly, or false for bool mutators). Folding
  // existing groups (collapse() / expand()), selection via scene(), and all queries keep working.
  //
  // Layout of a node at (x, y) with value type V and its pins in desc order:
  //   card:  (x, y, NODE_WIDTH, compute_node_height(inputs, outputs, V != None))
  //   flags: CARD_FLAG_RECESSED_SLOT if V != None; CARD_FLAG_ERROR while its value is invalid;
  //          the card shape of its resolved NodeStyle (with_card_shape)
  //   pin markers, contiguous from card.marker_start, one per pin in desc order. A pin's row is its
  //   index among the node's pins of the same direction:
  //     input:  (x + PIN_MARGIN_X,              y + NODE_HEADER_HEIGHT + (row + 0.5) * PIN_ROW_HEIGHT)
  //     output: (x + NODE_WIDTH - PIN_MARGIN_X, same y)
  //     rgba is the pin type's colour; marker_flags = pack_marker_flags(node, output, exec, has live edge)
  //   edges: Bezier2D from the output pin's marker to the input pin's, coloured like the output pin,
  //          with BEZIER_FLAG_RAIL when the pins are exec pins.
  class Graph
  {
public:
    // `types` must outlive the graph (in a project, the project owns both).
    explicit Graph(const TypeRegistry &types);

    // --- Read-only mode ---
    // While read-only, every edit below fails: functions returning a GraphError result fail with
    // GraphError::ReadOnly, GroupError results fail with GroupError::ReadOnly, and bool functions
    // return false. collapse() and expand() still work (folding is viewing), and so do selection
    // (the scene) and all queries.
    auto set_read_only(bool on) -> void;
    [[nodiscard]] auto is_read_only() const noexcept -> bool;

    // --- Building ---
    // Fails with GraphError::ReadOnly while read-only.
    auto add_node(const NodeDesc &desc) -> au::ResultT<NodeId, GraphError>;
    // A node from a library template: its name, colour, pins and default value, at (x, y).
    // Fails with GraphError::ReadOnly while read-only.
    auto instantiate(const NodeLibrary &library, TemplateId id, f32 x, f32 y) -> au::ResultT<NodeId, GraphError>;

    // Joins an output pin and an input pin, given in either order. Checks run in the GraphError
    // order above and the first failure is returned (GraphError::ReadOnly first when read-only).
    // An output may feed many inputs (unless it is exec), and an exec input may be fed by many outputs.
    auto connect(PinId a, PinId b) -> au::ResultT<EdgeId, GraphError>;
    [[nodiscard]] auto can_connect(PinId a, PinId b) const -> bool; // connect() would succeed
    // connect() would succeed, or fail only with PinOccupied (so it would after removing the edge
    // that occupies the pin).
    [[nodiscard]] auto can_connect_replacing(PinId a, PinId b) const -> bool;

    // --- Editing (false when read-only, the id is invalid, or the call changes nothing) ---
    // Moves the top-left corner; pins and edge ends follow. False if read-only or a removed node.
    auto move_node(NodeId node, f32 x, f32 y) -> bool;
    // Hides the node and its live edges. Appends the edges it hid to `removed_edges` if given.
    // False while read-only.
    auto remove_node(NodeId node, Vec<EdgeId> *removed_edges = nullptr) -> bool;
    // Brings back the node only; its edges stay removed until restore_edge. False while read-only.
    auto restore_node(NodeId node) -> bool;
    // False while read-only.
    auto remove_edge(EdgeId edge) -> bool;
    // Fails if read-only, either end node is removed, or if the edge would break the PinOccupied rule.
    auto restore_edge(EdgeId edge) -> bool;
    // Stores the text and sets or clears CARD_FLAG_ERROR. Returns whether the text is valid.
    // False (and nothing stored) while read-only, for a node with ValueType::None, or an invalid id.
    auto set_value(NodeId node, StringView text) -> bool;
    // Changes the title, also of a removed node. True for any valid id (when writable), even if unchanged.
    // False while read-only.
    auto set_node_title(NodeId node, StringView title) -> bool;
    // A host's key for the node: any string, "" for none. LogicBlocks never interprets or checks it
    // (keys need not be unique). Kept while the node is Removed or Collapsed, so undo and restore
    // bring it back. Not part of the History (setting a key is not an undoable edit).
    auto set_node_key(NodeId node, StringView key) -> bool; // false if read-only, an invalid id, or a proxy node

    // --- Counts ---
    [[nodiscard]] auto node_count() const noexcept -> u32;
    [[nodiscard]] auto pin_count() const noexcept -> u32;
    [[nodiscard]] auto edge_count() const noexcept -> u32;
    [[nodiscard]] auto live_node_count() const noexcept -> u32;
    [[nodiscard]] auto live_edge_count() const noexcept -> u32;
    // Live nodes whose value is invalid.
    [[nodiscard]] auto error_node_count() const noexcept -> u32;

    // --- Nodes (an invalid id gives false / empty / INVALID_*) ---
    [[nodiscard]] auto is_node_live(NodeId node) const noexcept -> bool;
    [[nodiscard]] auto node_title(NodeId node) const noexcept -> StringView;
    [[nodiscard]] auto node_key(NodeId node) const noexcept -> StringView; // "" if none or invalid
    [[nodiscard]] auto node_template(NodeId node) const noexcept -> TemplateId;
    [[nodiscard]] auto node_kind(NodeId node) const noexcept -> NodeKind;     // Builtin if invalid
    [[nodiscard]] auto node_symbol(NodeId node) const noexcept -> SymbolId;   // INVALID_SYMBOL if invalid
    [[nodiscard]] auto node_value_type(NodeId node) const noexcept -> ValueType;
    [[nodiscard]] auto node_value(NodeId node) const noexcept -> StringView;
    [[nodiscard]] auto node_has_error(NodeId node) const noexcept -> bool;
    [[nodiscard]] auto node_rect(NodeId node) const noexcept -> Aabb2D;
    [[nodiscard]] auto node_pin_count(NodeId node) const noexcept -> u32;
    // The node's `index`-th pin in desc order.
    [[nodiscard]] auto node_pin(NodeId node, u32 index) const noexcept -> PinId;
    // The node's `index`-th input / output (its row on that side).
    [[nodiscard]] auto node_input(NodeId node, u32 index) const noexcept -> PinId;
    [[nodiscard]] auto node_output(NodeId node, u32 index) const noexcept -> PinId;

    // --- Pins (an invalid id gives INVALID_* / empty / 0, and PinDirection::Input) ---
    [[nodiscard]] auto pin_node(PinId pin) const noexcept -> NodeId;
    [[nodiscard]] auto pin_direction(PinId pin) const noexcept -> PinDirection;
    [[nodiscard]] auto pin_type(PinId pin) const noexcept -> PinTypeId;
    [[nodiscard]] auto pin_name(PinId pin) const noexcept -> StringView;
    [[nodiscard]] auto pin_row(PinId pin) const noexcept -> u32;
    // Live edges attached to the pin.
    [[nodiscard]] auto pin_edge_count(PinId pin) const noexcept -> u32;
    // Appends the pin's live edges to `out` in ascending EdgeId order (nothing for an invalid pin).
    auto pin_edges(PinId pin, Vec<EdgeId> &out) const -> void;

    // --- Edges ---
    [[nodiscard]] auto is_edge_live(EdgeId edge) const noexcept -> bool;
    [[nodiscard]] auto edge_source(EdgeId edge) const noexcept -> PinId; // the output pin
    [[nodiscard]] auto edge_target(EdgeId edge) const noexcept -> PinId; // the input pin

    // --- Groups ---
    // A group is a titled set of nodes that can collapse into one proxy node. Groups are never
    // erased: ungroup() dissolves one and regroup() brings it back, so GroupIds stay valid. A node
    // belongs to at most one group that is not dissolved; groups do not nest.
    //
    // collapse(g) hides the group's live members (state Collapsed) and every live or Collapsed edge
    // touching them, and shows the proxy node instead (NodeKind::Group, node_group() == g):
    //   title = group title, header GROUP_HEADER_RGBA, top-left = the min corner of the live
    //   members' rects, height from compute_node_height(inputs, outputs, false).
    //   Its pins are the boundary pins: every pin of a live member with a live or Collapsed edge to a
    //   node outside the group, in member order then pin order; each keeps its type and direction,
    //   and is named "<member title>: <pin name>", or "<member title>" if the pin name is empty.
    //   If the boundary pins are the same as at the group's previous collapse, the previous proxy
    //   node is restored instead of making a new one (so undo / redo keep stable ids); collapse
    //   then sets its title to the current group title and its top-left as above.
    // expand(g) hides the proxy and brings the Collapsed members back to Live.
    // An edge is drawn through its visible ends: a pin of a Live node is visible as itself; a pin of
    // a Collapsed node as its group's proxy pin for it. A real edge whose ends are both Live is
    // Live; otherwise, if both visible ends exist and are on different nodes, a proxy edge joins
    // them (proxy edges are reused for the same real edge and visible ends), else nothing is drawn.
    // Collapsing or expanding recomputes this for every edge touching the group.
    //
    // Proxy nodes and proxy edges are view-only: connect() rejects their pins (GroupPin),
    // remove_node, remove_edge, restore_*, set_value and set_node_title return false for them, and
    // they are never saved. move_node on a proxy moves it and every member of its group (Removed
    // ones included) by the same delta. A removed member stays Removed through collapse and expand; restore_node of a member
    // while its group is collapsed returns false. A group with no live member cannot collapse.
    // Counts (live_node_count, live_edge_count, error_node_count) count Live real records only:
    // proxies and Collapsed records are not counted. A proxy node or proxy edge is Live while shown
    // and Removed while hidden (node_state / edge_state).
    // Fails with GroupError::ReadOnly while read-only.
    auto add_group(Span<const NodeId> members, StringView title) -> au::ResultT<GroupId, GroupError>;
    // Still works while read-only (folding is viewing).
    auto collapse(GroupId group) -> bool; // false if invalid, dissolved, already collapsed, or no live member
    auto expand(GroupId group) -> bool;   // false if invalid, dissolved or not collapsed
    // Expands the group if needed, then dissolves it (its members are free to join other groups).
    // False if read-only, invalid, or already dissolved.
    auto ungroup(GroupId group) -> bool;
    // Undoes ungroup(): the group is active again (expanded). False if read-only, invalid, not
    // dissolved, or a member now belongs to another group that is not dissolved.
    auto regroup(GroupId group) -> bool;
    auto set_group_title(GroupId group, StringView title) -> bool; // also retitles its proxies; false while read-only
    // Puts `replacement` in `old_member`'s place in the members of `old_member`'s group (same
    // position). For Project::set_signature: the group must be expanded and not dissolved,
    // `replacement` live and in no group that is not dissolved. False otherwise or while read-only.
    auto replace_group_member(NodeId old_member, NodeId replacement) -> bool;

    [[nodiscard]] auto group_count() const noexcept -> u32; // includes dissolved groups
    [[nodiscard]] auto group_title(GroupId group) const noexcept -> StringView;
    [[nodiscard]] auto group_members(GroupId group) const noexcept -> Span<const NodeId>; // as given to add_group
    [[nodiscard]] auto is_group_collapsed(GroupId group) const noexcept -> bool;
    [[nodiscard]] auto is_group_dissolved(GroupId group) const noexcept -> bool; // true for an invalid id
    // The current proxy node while collapsed, else INVALID_INDEX.
    [[nodiscard]] auto group_proxy(GroupId group) const noexcept -> NodeId;
    // For a member, its group that is not dissolved; for a proxy node, its group; else INVALID_GROUP.
    [[nodiscard]] auto node_group(NodeId node) const noexcept -> GroupId;
    [[nodiscard]] auto node_state(NodeId node) const noexcept -> RecordState; // Removed for an invalid id
    [[nodiscard]] auto edge_state(EdgeId edge) const noexcept -> RecordState; // Removed for an invalid id
    [[nodiscard]] auto is_proxy_node(NodeId node) const noexcept -> bool;
    [[nodiscard]] auto is_proxy_edge(EdgeId edge) const noexcept -> bool;
    // For a proxy pin, the member pin it stands for; for any other pin (an invalid id too), the pin itself.
    [[nodiscard]] auto proxy_pin_source(PinId pin) const noexcept -> PinId;

    // --- Rendering ---
    [[nodiscard]] auto scene() noexcept -> iavis::Scene2D &
    {
      return m_scene;
    }
    [[nodiscard]] auto scene() const noexcept -> const iavis::Scene2D &
    {
      return m_scene;
    }
    [[nodiscard]] auto types() const noexcept -> const TypeRegistry &
    {
      return *m_types;
    }

private:
    const TypeRegistry *m_types;
    iavis::Scene2D m_scene;

    // Per node
    Vec<String> m_node_title;
    Vec<String> m_node_key;
    Vec<TemplateId> m_node_template;
    Vec<NodeKind> m_node_kind;
    Vec<SymbolId> m_node_symbol;
    Vec<ValueType> m_node_value_type;
    Vec<String> m_node_value;

    // Per pin
    Vec<PinTypeId> m_pin_type;
    Vec<PinDirection> m_pin_dir;
    Vec<u32> m_pin_row;
    Vec<String> m_pin_name;

    // Groups (see the Groups section)
    struct GroupRecord
    {
      String title;
      Vec<NodeId> members;
      bool collapsed = false;
      bool dissolved = false;
      NodeId proxy = INVALID_INDEX;      // current or last proxy node
      Vec<PinId> proxy_sources;          // member pin behind each pin of `proxy`
      Vec<EdgeId> collapsed_edges;       // real edges hidden by the last collapse
    };
    Vec<GroupRecord> m_groups;
    Vec<GroupId> m_node_group_of;        // per node: member's group, or the proxy's group
    Vec<RecordState> m_node_state;       // per node
    Vec<RecordState> m_edge_state;       // per edge
    Vec<u8> m_edge_is_proxy;             // per edge
    Vec<u8> m_node_is_proxy;             // per node
    Vec<PinId> m_proxy_pin_source;       // per pin (INVALID_INDEX unless a proxy pin)

    u32 m_live_nodes = 0;
    u32 m_live_edges = 0;
    u32 m_error_nodes = 0;
    bool m_read_only = false;
  };
} // namespace lb
