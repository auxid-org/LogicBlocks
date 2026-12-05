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
    BadFolder,      // a folder path has a leading or trailing '/', or "//"
    ReadOnly,       // project is read-only
  };

  // What set_signature() did.
  struct SignatureChange
  {
    Vec<GraphId> graphs;    // graphs with a replaced node, ascending, no duplicates
    u32 nodes_replaced = 0; // the Entry, the Return and every live call node
    u32 edges_kept = 0;     // edges rewired onto a replacement node
    u32 edges_dropped = 0;  // edges whose pin is gone or no longer accepts the other end
  };

  // Why load() rejected a .lbp file (format: logicblocks.lbp_format). Checks run in this order.
  enum class LoadError : u8
  {
    TooSmall,           // shorter than LbpHeader
    BadMagic,           // not "LBP1"
    UnsupportedVersion, // version_major != LBP_VERSION_MAJOR
    SizeMismatch,       // header file_size != buffer size
    BadDirectory,       // section_count outside [5, 16], directory bounds or hash, a required section missing /
                        // out of order / repeated after GBLK, known optional sections out of order or
                        // repeated, or a section out of bounds
    BadHash,            // a section's or a graph block's hash does not match
    BadStrings,         // STRS: count 0, counts exceed the section, ends decrease, the last end is not the data
                        // size, or string 0 is not ""
    BadTypes,           // TYPE: bad string index, type 0 not "exec" or type 1 not "any", a duplicate name
    BadGraphs,          // GRPH or GBLK: bad counts, kinds, names (empty or duplicate), symbols, block bounds,
                        // or node / pin / edge content (string index, type id, kind, value type, pin
                        // count sum, MAX_PINS_PER_SIDE, an edge that Graph::connect would reject)
    BadFunctions,       // FUNC: bad string or type index, an exec / invalid or duplicate parameter, a graph
                        // that is not that function's graph (kind Function, its symbol, its name), an
                        // entry / return / call site that is not that function's Entry / Return / Call
                        // node, or such a node whose pins do not match the signature exactly
                        // (as add_function / add_call would build them)
    BadGroups,          // GRUP: bad counts, a graph count other than the GRPH count, a bad title string,
                        // a member id out of range or listed twice, a node in two groups, an empty group,
                        // or a collapsed value other than 0 / 1
    BadExtensions,      // EXTN: truncated header or entry table, nonzero reserved field, bad / zero /
                        // unsorted / duplicate owner string, nonzero padding between payloads, or a
                        // payload out of bounds / section size not ending at the last payload
    BadKeys,            // KEYS: section too short, graph count other than the GRPH count, a string
                        // index out of range, node_key_count not 0 and not the graph's node count,
                        // or bytes left over at the end
    BadFolders,         // FLDR: section size != 4 + 4 * graph_count, graph_count != GRPH count, a string
                        // index out of range, or an invalid folder path (checked last)
    BadTemplates,       // a host template passed to load() fails NodeLibrary::add (checked after the file itself)
  };

  // Why import_lbg() rejected a .lbg file (the single-graph LBG1 format of earlier LogicBlocks builds).
  enum class LbgError : u8
  {
    TooSmall,           // shorter than the 64-byte header
    BadMagic,           // not "LBG1"
    UnsupportedVersion, // version_major != 1
    BadDirectory,       // chunk count 0 or > 64, or the directory / a chunk out of bounds
    BadHash,            // payload hash mismatch
    MissingChunk,       // TYPE, STRP, NODE, PINS or EDGE missing
    BadChunk,           // unknown codec, LZ4 data that does not decode to raw_bytes, or a size that does
                        // not match the header counts
    BadContent,         // a string slice out of bounds; a type, pin or node index out of range; a pin whose
                        // node index is not the node whose pin range holds it; a pin direction or value
                        // type out of range; or more than MAX_PINS_PER_SIDE pins on a side
    DuplicateName,      // a graph with the requested name exists (or the name is empty)
    ReadOnly,           // project is read-only
  };

  struct LbgImport
  {
    GraphId graph = INVALID_GRAPH;
    u32 nodes = 0;
    u32 edges = 0;         // edges connected
    u32 edges_dropped = 0; // edges Graph::connect rejected
  };

  inline constexpr GraphId MAIN_GRAPH = 0u;
  inline constexpr f32 RETURN_NODE_OFFSET_X = 600.0f;
  inline constexpr u32 CALL_HEADER_RGBA = 0xFF5A73E8u;   // ABGR packed like pack_rgba8: #E8735A
  inline constexpr u32 ENTRY_HEADER_RGBA = 0xFF8AC359u;  // #59C38A
  inline constexpr u32 RETURN_HEADER_RGBA = 0xFF7E60D9u; // #D9607E

  // A LogicBlocks project: the types and node library shared by all its graphs, its function
  // symbols, and the graphs themselves. Graph 0 is the main graph, named "Main". The library
  // starts with the built-in templates (add_builtin_templates); hosts can add their own via
  // add_template() or pass them to load() so saved nodes resolve by template name (and keep their
  // NodeStyle). Adding a template does not change existing nodes.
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
  //
  // A project read with load(lazy = true) may hold graphs that are still encoded. Every member
  // that reads or changes a graph's nodes (graph(), add_call, rename_function, set_signature,
  // save, to_text) decodes the graphs it needs first; the ones that only use the function table
  // (function_entry, find_usages, ...) do not.
  //
  // Read-only mode (set_read_only(true)): marks every loaded graph read-only, marks graphs decoded
  // later from a lazy load read-only after decoding, and rejects project-level edits with
  // ProjectError::ReadOnly (LibraryError::ReadOnly for add_template(), LbgError::ReadOnly for
  // import_lbg(), false for bool mutators). save(), to_text(), load() (a new project starts
  // writable), lazy decoding, and all queries keep working.
  class Project
  {
public:
    // Registers the built-in types and templates (add_builtin_templates) and creates "Main".
    Project();

    // Sets read-only on every graph, also graphs decoded later from a lazy load, and rejects the
    // project's own edits: ProjectError::ReadOnly for results (LibraryError::ReadOnly for
    // add_template, LbgError::ReadOnly for import_lbg), false for bools. save(), to_text(), load()
    // (starts writable), lazy decoding, and all queries still work.
    auto set_read_only(bool on) -> void;
    [[nodiscard]] auto is_read_only() const noexcept -> bool;

    [[nodiscard]] auto types() noexcept -> TypeRegistry &;
    [[nodiscard]] auto types() const noexcept -> const TypeRegistry &;
    [[nodiscard]] auto library() const noexcept -> const NodeLibrary &;
    // Adds a template to this project's library (NodeLibrary::add rules and errors, checked against
    // this project's types(); LibraryError::ReadOnly first while read-only). Existing nodes are
    // not changed.
    auto add_template(NodeTemplate tmpl) -> au::ResultT<TemplateId, LibraryError>;

    // --- Graphs ---
    [[nodiscard]] auto graph_count() const noexcept -> u32;
    // nullptr for an invalid id. Decodes a lazily loaded graph on first use.
    [[nodiscard]] auto graph(GraphId id) -> Graph *;
    // nullptr for an invalid id or a graph that is still encoded (see is_graph_loaded).
    [[nodiscard]] auto graph(GraphId id) const noexcept -> const Graph *;
    [[nodiscard]] auto graph_name(GraphId id) const noexcept -> StringView;            // empty if invalid
    [[nodiscard]] auto graph_kind(GraphId id) const noexcept -> GraphKind;             // Main if invalid
    [[nodiscard]] auto graph_symbol(GraphId id) const noexcept -> SymbolId;            // INVALID_SYMBOL for Main
    [[nodiscard]] auto find_graph(StringView name) const noexcept -> GraphId;          // INVALID_GRAPH if none
    // A new, empty graph of kind Main. Errors: ReadOnly, EmptyName, DuplicateName.
    auto add_graph(StringView name) -> au::ResultT<GraphId, ProjectError>;
    // A host's key for the graph: any string, "" for none. Works without decoding a lazily loaded
    // graph. Not part of any undo history. False if read-only or an invalid id.
    auto set_graph_key(GraphId graph, StringView key) -> bool;
    [[nodiscard]] auto graph_key(GraphId graph) const noexcept -> StringView; // "" if none or invalid
    // The folder a graph is listed under: "" (the root) or segments joined by '/', e.g. "A/B/C".
    // A segment is non-empty and contains no '/'. Not part of any undo history. Works without
    // decoding a lazily loaded graph. Errors: ReadOnly, InvalidGraph, BadFolder.
    auto set_graph_folder(GraphId graph, StringView folder) -> au::ResultT<void, ProjectError>;
    // ReadOnly; InvalidGraph; BadFolder for a leading or trailing '/', or "//".
    [[nodiscard]] auto graph_folder(GraphId graph) const noexcept -> StringView; // "" if root or invalid
    // Graphs whose folder is exactly `folder`, in GraphId order.
    [[nodiscard]] auto graphs_in_folder(StringView folder) const -> Vec<GraphId>;
    // Names (single segments) of the folders directly inside `folder` that hold at least one graph
    // somewhere below them, sorted byte-wise ascending, no duplicates. subfolders("") gives the top level.
    [[nodiscard]] auto subfolders(StringView folder) const -> Vec<String>;

    // --- Functions ---
    [[nodiscard]] auto function_count() const noexcept -> u32;
    [[nodiscard]] auto find_function(StringView name) const noexcept -> SymbolId; // INVALID_SYMBOL if none
    [[nodiscard]] auto function_name(SymbolId fn) const noexcept -> StringView; // empty if invalid
    [[nodiscard]] auto function_signature(SymbolId fn) const noexcept -> const Signature *; // nullptr if invalid
    [[nodiscard]] auto function_graph(SymbolId fn) const noexcept -> GraphId; // INVALID_GRAPH if invalid
    // The current Entry / Return node (set_signature replaces them). INVALID_INDEX if invalid.
    [[nodiscard]] auto function_entry(SymbolId fn) const noexcept -> NodeId;
    [[nodiscard]] auto function_return(SymbolId fn) const noexcept -> NodeId;

    // Creates the symbol and its graph as described above. Checks ReadOnly first, then in order:
    // EmptyName, DuplicateName, DuplicateParam, InvalidPinType, TooManyPins; each check covers inputs
    // and outputs before the next one runs. Empty parameter names are allowed but count as names for
    // DuplicateParam.
    auto add_function(StringView name, const Signature &signature) -> au::ResultT<SymbolId, ProjectError>;

    // Adds a call node for `fn` with its top-left corner at (x, y) and records the call site.
    // Errors: ReadOnly, InvalidGraph, InvalidSymbol.
    auto add_call(GraphId graph, SymbolId fn, f32 x, f32 y) -> au::ResultT<NodeId, ProjectError>;

    // Call nodes of `fn` that are Live or Collapsed (inside a collapsed group), in the order they
    // were added (replacement nodes take the place of the node they replaced). Empty for an
    // invalid symbol.
    [[nodiscard]] auto find_usages(SymbolId fn) const -> Vec<CallSite>;

    // Renames the function, its graph, its Entry node and all its call nodes (removed ones too, so
    // a restore shows the new name). Errors: ReadOnly, InvalidSymbol, EmptyName, DuplicateName
    // (renaming to the current name is not an error). Returns the number of call nodes, live or
    // removed, of the function (all of them are retitled, also when the name is unchanged).
    auto rename_function(SymbolId fn, StringView name) -> au::ResultT<u32, ProjectError>;

    // Changes the function's parameters. Validates ReadOnly first, then like add_function
    // (InvalidSymbol first, then DuplicateParam, InvalidPinType, TooManyPins), then replaces the Entry, the Return and every
    // live call node with a new node at the same top-left corner built from the new signature.
    // Graph by graph: first every affected node of the graph is replaced and the old one removed
    // (Graph::remove_node), collecting the live edges it hid; then each collected edge is rebuilt
    // once, in ascending EdgeId order. An end on a replaced node maps to its counterpart: the exec
    // pin for an exec pin, else the pin with the same direction and name (an end on any other node
    // stays). The edge is kept if both ends map and Graph::connect accepts them, else dropped; each
    // original edge counts once in edges_kept or edges_dropped.
    // Removed call nodes are left as they are. Call nodes inside collapsed groups count as live:
    // each collapsed group holding an affected node is expanded first, the replacement takes the
    // old node's place in the group (Graph::replace_group_member), and the group is collapsed again.
    // Graph histories that refer to replaced nodes are the caller's to clear (see SignatureChange::graphs).
    auto set_signature(SymbolId fn, const Signature &signature) -> au::ResultT<SignatureChange, ProjectError>;

    // --- Extensions ---
    // Host data kept in the .lbp file under an owner name (see EXTN). Not part of any undo history.
    // ReadOnly while read-only; EmptyName if `owner` is empty; replaces an existing entry; an empty
    // payload is allowed.
    auto set_extension(StringView owner, Span<const u8> bytes) -> au::ResultT<void, ProjectError>;
    // nullptr if `owner` has no entry.
    [[nodiscard]] auto find_extension(StringView owner) const noexcept -> const Vec<u8> *;
    // Removes `owner`'s entry; false while read-only or if there was none.
    auto remove_extension(StringView owner) -> bool;
    // Extension owner names, sorted byte-wise ascending.
    [[nodiscard]] auto extension_owners() const -> Vec<String>;

    // --- Persistence ---
    // Replaces `out` with the project as a .lbp file (see logicblocks.lbp_format), loading any
    // pending graph first. Only live nodes and edges are written, renumbered densely in order.
    auto save(Vec<u8> &out) -> void;

    // Reads a .lbp file into a new project. The whole file is validated first (LoadError lists the
    // checks), so a graph decoded later cannot fail. With `lazy`, graphs other than MAIN_GRAPH keep
    // their encoded block and are decoded on first use (see graph()); otherwise all are decoded
    // now. Each decoded graph's scene is finalized. Undo histories, views and selection start empty.
    // A graph's saved groups (GRUP) are added, and the collapsed ones collapsed, when that graph
    // is decoded, before its scene is finalized. Extensions (EXTN), graph keys (KEYS) and graph
    // folders (FLDR) are read eagerly even with `lazy`; a lazily loaded graph's node keys are
    // applied when that graph is decoded, before its scene is finalized.
    // `host_templates` are added to the new project's library in order, after the built-ins and
    // against the loaded TypeRegistry, before any graph is decoded (eagerly or lazily), so saved
    // template names resolve to them and nodes get their template's NodeStyle. If any host template
    // fails NodeLibrary::add (for example duplicating a built-in name), load() fails with
    // LoadError::BadTemplates and returns nothing. Saved template names that are still unknown
    // load as no template (INVALID_TEMPLATE, NodeStyle::Auto).
    static auto load(Span<const u8> bytes, bool lazy = true, Span<const NodeTemplate> host_templates = {})
        -> au::ResultT<au::memory::Box<Project>, LoadError>;

    // False while a lazily loaded graph is still encoded (and for an invalid id).
    [[nodiscard]] auto is_graph_loaded(GraphId id) const noexcept -> bool;

    // Adds the graph of a .lbg file as a new Main-kind graph named `graph_name`. Fails with
    // LbgError::ReadOnly while read-only. LBG pin types map
    // by their flags first: is_exec (bit 0) to EXEC_TYPE, is_any (bit 1) to ANY_TYPE, whatever
    // their names; any other type maps by name, added to the TypeRegistry with the file's colour
    // if missing (an existing type keeps its colour). Each node becomes a
    // Builtin node without a template (title = node name, the file's header colour, position,
    // value type and value, pins in file order); each edge is connected with Graph::connect, and
    // rejected ones are counted as dropped. Nothing is added on error.
    auto import_lbg(Span<const u8> bytes, StringView graph_name) -> au::ResultT<LbgImport, LbgError>;

    // The project as text, for debugging and test expectations (what lbp-dump prints). Loads any
    // pending graph. Ids are the dense ids save() writes, so to_text() of a project equals
    // to_text() of the project saved and loaded again. One item per line, "\n" after each line,
    // two spaces of indent per level, strings in double quotes with \\ \" \n and \xHH (other
    // bytes < 0x20, HH uppercase) escaped, numbers in decimal, floats as printf "%g", rgba as 8 uppercase hex
    // digits of the u32:
    //   types <count>
    //     <id> "<name>" <rgba>
    //   functions <count>
    //     <id> "<name>" graph <graph> entry <node> return <node>
    //       in "<name>" <type id>          one per input, then
    //       out "<name>" <type id>         one per output, then
    //       call <graph> <node>            one per live call site, in find_usages() order
    //   graphs <count>
    //     <id> "<name>" main
    //     <id> "<name>" function <symbol>
    //       folder "<path>"                only if the graph is in a folder (not "")
    //       key "<key>"                    only if the graph has a key
    //       node <id> <builtin|call|entry|return> "<title>" <x> <y> <header rgba>
    //         template "<name>"            only if it has a template
    //         symbol <id>                  only if it has one
    //         key "<key>"                  only if the node has a key
    //         value <boolean|integer|float|string> "<text>" [error]   only if it has a value type
    //         pin <id> <in|out> "<name>" <type id>   one per pin, in node pin order
    //       edge <id> <source pin> <target pin>
    //       group <id> "<title>" <collapsed|expanded> <member node> ...
    // where each graph lists all its nodes first (pins under their node), then its edges, then its
    // groups. Nodes and edges in state Live or Collapsed are listed (a collapsed group's members as
    // if expanded); proxy nodes and edges, Removed records and dissolved groups are not. Group ids
    // are dense over the listed groups; members list the dense ids of their non-Removed members,
    // and a group left with none is not listed.
    // If the project has extensions, appends at the very end (omitted when there are none):
    //   extensions <count>
    //     "<owner>" <size> <FNV-1a 64 of the payload as 16 uppercase hex digits>
    // one line per extension, in byte-wise ascending owner order.
    [[nodiscard]] auto to_text() -> String;

    ~Project() = default;
    Project(const Project &) = delete;
    Project &operator=(const Project &) = delete;
    Project(Project &&) = delete;
    Project &operator=(Project &&) = delete;

private:
    struct GraphEntry
    {
      String name;
      String key;
      String folder;
      GraphKind kind = GraphKind::Main;
      SymbolId symbol = INVALID_SYMBOL;
      au::memory::Box<Graph> graph; // boxed so Graph pointers stay valid as m_graphs grows
      Vec<u8> pending;              // a lazily loaded graph's GBLK block, empty once decoded
      Vec<u8> pending_groups;       // its GRUP entry (u32 group_count onward), empty if none or decoded
      Vec<u8> pending_keys;         // its KEYS node entries (u32 node_key_count onward), empty if none or decoded
      bool loaded = true;
    };

    // Decodes a pending graph's block into its Graph (implemented with the .lbp reader).
    auto ensure_loaded(GraphId id) -> void;
    [[nodiscard]] static auto is_valid_folder(StringView folder) noexcept -> bool;

    struct FunctionEntry
    {
      String name;
      Signature signature;
      GraphId graph = INVALID_GRAPH;
      NodeId entry = INVALID_INDEX;
      NodeId ret = INVALID_INDEX;
      Vec<CallSite> call_sites; // every call node ever added, live or removed
    };

    struct ExtensionEntry
    {
      String owner;
      Vec<u8> bytes;
    };

    [[nodiscard]] auto find_extension_slot(StringView owner, bool &out_found) const noexcept -> usize;

    TypeRegistry m_types;
    NodeLibrary m_library;
    Vec<GraphEntry> m_graphs;
    Vec<FunctionEntry> m_functions;
    Vec<ExtensionEntry> m_extensions; // sorted byte-wise ascending by owner
    Vec<String> m_load_strings;       // the STRS table of a lazily loaded file, kept for pending graphs
    bool m_read_only = false;
  };

  // Returns `project.subfolders(folder)[index]`, or empty if `index` is out of range.
  [[nodiscard]] auto subfolder_at(const Project &project, StringView folder, u32 index) -> String;
  // Returns `project.graphs_in_folder(folder)[index]`, or INVALID_GRAPH if `index` is out of range.
  [[nodiscard]] auto folder_graph_at(const Project &project, StringView folder, u32 index) -> GraphId;
} // namespace lb
