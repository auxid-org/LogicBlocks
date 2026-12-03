// LogicBlocks: The Visual Logic Engine
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
// Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
//
// This source code is licensed under the Apache License, Version 2.0.
// A copy of this license is included in the LICENSE file at the root of this project,
// and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.

export module logicblocks.project;

import logicblocks.types;
import logicblocks.type_registry;
import logicblocks.node_library;
import logicblocks.graph;

export namespace lb
{
  struct Param
  {
    String name;
    PinTypeId type = INVALID_PIN_TYPE;
  };

  // A function's data parameters and results. Every function also has one exec input and one exec
  // output, which are not listed here.
  struct Signature
  {
    Vec<Param> inputs;
    Vec<Param> outputs;
  };

  struct CallSite
  {
    GraphId graph = INVALID_GRAPH;
    NodeId node = INVALID_INDEX;
  };

  enum class GraphKind : u8
  {
    Main,     // a top-level graph, not callable
    Function, // the body of one function symbol
  };

  enum class ProjectError : u8
  {
    EmptyName,      // a graph or function name is empty
    DuplicateName,  // the name is already used by a graph (function graphs share their function's name)
    DuplicateParam, // two inputs, or two outputs, of a signature share a name
    InvalidPinType, // a parameter's type is not a valid data type (exec is not allowed)
    TooManyPins,    // a signature needs more than MAX_PINS_PER_SIDE pins on a side (counting exec)
    InvalidGraph,   // a GraphId out of range
    InvalidSymbol,  // a SymbolId out of range
  };

  // What set_signature() did.
  struct SignatureChange
  {
    Vec<GraphId> graphs;    // graphs with a replaced node, ascending, no duplicates
    u32 nodes_replaced = 0; // the Entry, the Return and every live call node
    u32 edges_kept = 0;     // edges rewired onto a replacement node
    u32 edges_dropped = 0;  // edges whose pin is gone or no longer accepts the other end
  };

  inline constexpr GraphId MAIN_GRAPH = 0u;
  inline constexpr f32 RETURN_NODE_OFFSET_X = 600.0f;
  inline constexpr u32 CALL_HEADER_RGBA = 0xFF2E6BD9u;   // ABGR packed like pack_rgba8
  inline constexpr u32 ENTRY_HEADER_RGBA = 0xFF3C9A2Eu;
  inline constexpr u32 RETURN_HEADER_RGBA = 0xFF2E3CC2u;

  // A LogicBlocks project: the types and node library shared by all its graphs, its function
  // symbols, and the graphs themselves. Graph 0 is the main graph, named "Main".
  //
  // A function is a symbol plus a graph of kind Function with the same name. Its graph holds an
  // Entry node and a Return node:
  //   Entry  at (0, 0): title = function name; outputs: exec "" then each input parameter.
  //   Return at (RETURN_NODE_OFFSET_X, 0): title "Return"; inputs: exec "" then each output.
  //   The Entry's exec output is connected to the Return's exec input.
  // A call node (in any graph, including the function's own) has title = function name; inputs:
  // exec "" then each input parameter; outputs: exec "" then each output. Its NodeKind is Call and
  // its node_symbol() is the function. Entry and Return nodes also carry the function's symbol.
  // None of these nodes has a template (node_template() is INVALID_TEMPLATE).
  //
  // The project is not copyable or movable: its graphs point at its TypeRegistry.
  class Project
  {
public:
    // Registers the built-in types and templates (add_builtin_templates) and creates "Main".
    Project();

    [[nodiscard]] auto types() noexcept -> TypeRegistry &;
    [[nodiscard]] auto types() const noexcept -> const TypeRegistry &;
    [[nodiscard]] auto library() const noexcept -> const NodeLibrary &;

    // --- Graphs ---
    [[nodiscard]] auto graph_count() const noexcept -> u32;
    [[nodiscard]] auto graph(GraphId id) noexcept -> Graph *; // nullptr for an invalid id
    [[nodiscard]] auto graph(GraphId id) const noexcept -> const Graph *;
    [[nodiscard]] auto graph_name(GraphId id) const noexcept -> StringView;            // empty if invalid
    [[nodiscard]] auto graph_kind(GraphId id) const noexcept -> GraphKind;             // Main if invalid
    [[nodiscard]] auto graph_symbol(GraphId id) const noexcept -> SymbolId;            // INVALID_SYMBOL for Main
    [[nodiscard]] auto find_graph(StringView name) const noexcept -> GraphId;          // INVALID_GRAPH if none
    // A new, empty graph of kind Main. Errors: EmptyName, DuplicateName.
    auto add_graph(StringView name) -> au::ResultT<GraphId, ProjectError>;

    // --- Functions ---
    [[nodiscard]] auto function_count() const noexcept -> u32;
    [[nodiscard]] auto find_function(StringView name) const noexcept -> SymbolId; // INVALID_SYMBOL if none
    [[nodiscard]] auto function_name(SymbolId fn) const noexcept -> StringView; // empty if invalid
    [[nodiscard]] auto function_signature(SymbolId fn) const noexcept -> const Signature *; // nullptr if invalid
    [[nodiscard]] auto function_graph(SymbolId fn) const noexcept -> GraphId; // INVALID_GRAPH if invalid
    // The current Entry / Return node (set_signature replaces them). INVALID_INDEX if invalid.
    [[nodiscard]] auto function_entry(SymbolId fn) const noexcept -> NodeId;
    [[nodiscard]] auto function_return(SymbolId fn) const noexcept -> NodeId;

    // Creates the symbol and its graph as described above. Checks, in order: EmptyName,
    // DuplicateName, DuplicateParam, InvalidPinType, TooManyPins; each check covers inputs and
    // outputs before the next one runs. Empty parameter names are allowed but count as names for
    // DuplicateParam.
    auto add_function(StringView name, const Signature &signature) -> au::ResultT<SymbolId, ProjectError>;

    // Adds a call node for `fn` with its top-left corner at (x, y) and records the call site.
    // Errors: InvalidGraph, then InvalidSymbol.
    auto add_call(GraphId graph, SymbolId fn, f32 x, f32 y) -> au::ResultT<NodeId, ProjectError>;

    // Live call nodes of `fn`, in the order they were added (replacement nodes take the place of
    // the node they replaced). Empty for an invalid symbol.
    [[nodiscard]] auto find_usages(SymbolId fn) const -> Vec<CallSite>;

    // Renames the function, its graph, its Entry node and all its call nodes (removed ones too, so
    // a restore shows the new name). Errors: InvalidSymbol, EmptyName, DuplicateName (renaming to
    // the current name is not an error). Returns the number of call nodes, live or removed, of the
    // function (all of them are retitled, also when the name is unchanged).
    auto rename_function(SymbolId fn, StringView name) -> au::ResultT<u32, ProjectError>;

    // Changes the function's parameters. Validates like add_function (InvalidSymbol first, then
    // DuplicateParam, InvalidPinType, TooManyPins), then replaces the Entry, the Return and every
    // live call node with a new node at the same top-left corner built from the new signature.
    // Graph by graph: first every affected node of the graph is replaced and the old one removed
    // (Graph::remove_node), collecting the live edges it hid; then each collected edge is rebuilt
    // once, in ascending EdgeId order. An end on a replaced node maps to its counterpart: the exec
    // pin for an exec pin, else the pin with the same direction and name (an end on any other node
    // stays). The edge is kept if both ends map and Graph::connect accepts them, else dropped; each
    // original edge counts once in edges_kept or edges_dropped.
    // Removed call nodes are left as they are. Graph histories that refer to replaced nodes are the
    // caller's to clear (see SignatureChange::graphs).
    auto set_signature(SymbolId fn, const Signature &signature) -> au::ResultT<SignatureChange, ProjectError>;

    ~Project() = default;
    Project(const Project &) = delete;
    Project &operator=(const Project &) = delete;
    Project(Project &&) = delete;
    Project &operator=(Project &&) = delete;

private:
    struct GraphEntry
    {
      String name;
      GraphKind kind = GraphKind::Main;
      SymbolId symbol = INVALID_SYMBOL;
      au::memory::Box<Graph> graph; // boxed so Graph pointers stay valid as m_graphs grows
    };

    struct FunctionEntry
    {
      String name;
      Signature signature;
      GraphId graph = INVALID_GRAPH;
      NodeId entry = INVALID_INDEX;
      NodeId ret = INVALID_INDEX;
      Vec<CallSite> call_sites; // every call node ever added, live or removed
    };

    TypeRegistry m_types;
    NodeLibrary m_library;
    Vec<GraphEntry> m_graphs;
    Vec<FunctionEntry> m_functions;
  };
} // namespace lb
