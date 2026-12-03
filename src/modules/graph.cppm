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
  };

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
  };

  // One editable node graph: nodes with typed pins, joined by edges that run from an output pin to
  // an input pin. The graph owns an iavis::Scene2D holding exactly the records Canvas2D draws, and
  // its ids are those records' indices (NodeId = card, PinId = marker, EdgeId = connector).
  //
  // Nothing is ever erased: removing a node or edge hides it, so ids stay valid and every removal
  // can be undone with restore_*. Counts (node_count() etc.) include removed records.
  //
  // Layout of a node at (x, y) with value type V and its pins in desc order:
  //   card:  (x, y, NODE_WIDTH, compute_node_height(inputs, outputs, V != None))
  //   flags: CARD_FLAG_RECESSED_SLOT if V != None; CARD_FLAG_ERROR while its value is invalid
  //   pin markers, contiguous from card.marker_start, one per pin in desc order. A pin's row is its
  //   index among the node's pins of the same direction:
  //     input:  (x + PIN_MARGIN_X,              y + NODE_HEADER_HEIGHT + (row + 0.5) * PIN_ROW_HEIGHT)
  //     output: (x + NODE_WIDTH - PIN_MARGIN_X, same y)
  //     rgba is the pin type's colour; marker_flags = pack_marker_flags(node, output, exec, has live edge)
  //   edges: Bezier2D from the output pin's marker to the input pin's, coloured like the output pin.
  class Graph
  {
public:
    // `types` must outlive the graph (in a project, the project owns both).
    explicit Graph(const TypeRegistry &types);

    // --- Building ---
    auto add_node(const NodeDesc &desc) -> au::ResultT<NodeId, GraphError>;
    // A node from a library template: its name, colour, pins and default value, at (x, y).
    auto instantiate(const NodeLibrary &library, TemplateId id, f32 x, f32 y) -> au::ResultT<NodeId, GraphError>;

    // Joins an output pin and an input pin, given in either order. Checks run in the GraphError
    // order above and the first failure is returned. An output may feed many inputs (unless it
    // is exec), and an exec input may be fed by many outputs.
    auto connect(PinId a, PinId b) -> au::ResultT<EdgeId, GraphError>;
    [[nodiscard]] auto can_connect(PinId a, PinId b) const -> bool; // connect() would succeed
    // connect() would succeed, or fail only with PinOccupied (so it would after removing the edge
    // that occupies the pin).
    [[nodiscard]] auto can_connect_replacing(PinId a, PinId b) const -> bool;

    // --- Editing (false when the id is invalid or the call changes nothing) ---
    // Moves the top-left corner; pins and edge ends follow. False for a removed node.
    auto move_node(NodeId node, f32 x, f32 y) -> bool;
    // Hides the node and its live edges. Appends the edges it hid to `removed_edges` if given.
    auto remove_node(NodeId node, Vec<EdgeId> *removed_edges = nullptr) -> bool;
    // Brings back the node only; its edges stay removed until restore_edge.
    auto restore_node(NodeId node) -> bool;
    auto remove_edge(EdgeId edge) -> bool;
    // Fails if either end node is removed, or if the edge would break the PinOccupied rule.
    auto restore_edge(EdgeId edge) -> bool;
    // Stores the text and sets or clears CARD_FLAG_ERROR. Returns whether the text is valid.
    // False (and nothing stored) for a node with ValueType::None or an invalid id.
    auto set_value(NodeId node, StringView text) -> bool;
    // Changes the title, also of a removed node. True for any valid id, even if the title is unchanged.
    auto set_node_title(NodeId node, StringView title) -> bool;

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

    u32 m_live_nodes = 0;
    u32 m_live_edges = 0;
    u32 m_error_nodes = 0;
  };
} // namespace lb
