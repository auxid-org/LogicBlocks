// LogicBlocks: The Visual Logic Engine
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
// Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
//
// This source code is licensed under the Apache License, Version 2.0.
// A copy of this license is included in the LICENSE file at the root of this project,
// and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.

module;

#include <auxid/macros.hpp>

#include <algorithm>
#include <cstring>
#include <utility>

module logicblocks.project;

namespace lb
{
  namespace
  {
    [[nodiscard]] auto byte_compare(StringView a, StringView b) noexcept -> int
    {
      const usize n = (a.size() < b.size()) ? a.size() : b.size();
      for (usize i = 0u; i < n; ++i)
      {
        const u8 ca = static_cast<u8>(a[i]);
        const u8 cb = static_cast<u8>(b[i]);
        if (ca != cb)
          return (ca < cb) ? -1 : 1;
      }
      if (a.size() == b.size())
        return 0;
      return (a.size() < b.size()) ? -1 : 1;
    }

    struct ReplacedNode
    {
      NodeId old_node = INVALID_INDEX;
      NodeId new_node = INVALID_INDEX;
    };

    struct AffectedNode
    {
      NodeId old_node = INVALID_INDEX;
      NodeKind kind = NodeKind::Builtin;
      usize call_site_index = 0u;
    };

    [[nodiscard]] auto has_duplicate_names(Span<const Param> params) -> bool
    {
      for (usize i = 0u; i < params.size(); ++i)
      {
        const StringView ni = params[i].name;
        for (usize j = i + 1u; j < params.size(); ++j)
        {
          const StringView nj = params[j].name;
          if (ni == nj)
            return true;
        }
      }
      return false;
    }

    [[nodiscard]] auto has_invalid_data_type(const TypeRegistry &types, Span<const Param> params) -> bool
    {
      for (const Param &p : params)
      {
        if (!types.is_valid(p.type) || types.is_exec(p.type))
          return true;
      }
      return false;
    }

    [[nodiscard]] auto validate_signature(const TypeRegistry &types, const Signature &sig, ProjectError &out_err)
        -> bool
    {
      const Span<const Param> inputs(sig.inputs.data(), sig.inputs.size());
      const Span<const Param> outputs(sig.outputs.data(), sig.outputs.size());
      if (has_duplicate_names(inputs) || has_duplicate_names(outputs))
      {
        out_err = ProjectError::DuplicateParam;
        return false;
      }
      if (has_invalid_data_type(types, inputs) || has_invalid_data_type(types, outputs))
      {
        out_err = ProjectError::InvalidPinType;
        return false;
      }
      if (sig.inputs.size() + 1u > MAX_PINS_PER_SIDE || sig.outputs.size() + 1u > MAX_PINS_PER_SIDE)
      {
        out_err = ProjectError::TooManyPins;
        return false;
      }
      return true;
    }

    auto append_side_pins(Vec<PinSpec> &pins, PinDirection dir, Span<const Param> params) -> void
    {
      pins.push_back(PinSpec{String(""), EXEC_TYPE, dir});
      for (const Param &p : params)
        pins.push_back(PinSpec{p.name, p.type, dir});
    }

    auto add_function_node(Graph &g, NodeKind kind, SymbolId fn, StringView fn_name, const Signature &sig, f32 x, f32 y)
        -> NodeId
    {
      Vec<PinSpec> pins;
      NodeDesc desc;
      desc.x = x;
      desc.y = y;
      desc.kind = kind;
      desc.symbol = fn;

      const Span<const Param> inputs(sig.inputs.data(), sig.inputs.size());
      const Span<const Param> outputs(sig.outputs.data(), sig.outputs.size());

      switch (kind)
      {
      case NodeKind::Entry:
        pins.reserve(1u + inputs.size());
        append_side_pins(pins, PinDirection::Output, inputs);
        desc.title = fn_name;
        desc.header_rgba = ENTRY_HEADER_RGBA;
        break;
      case NodeKind::Return:
        pins.reserve(1u + outputs.size());
        append_side_pins(pins, PinDirection::Input, outputs);
        desc.title = "Return";
        desc.header_rgba = RETURN_HEADER_RGBA;
        break;
      case NodeKind::Call:
        pins.reserve(2u + inputs.size() + outputs.size());
        append_side_pins(pins, PinDirection::Input, inputs);
        append_side_pins(pins, PinDirection::Output, outputs);
        desc.title = fn_name;
        desc.header_rgba = CALL_HEADER_RGBA;
        break;
      case NodeKind::Builtin:
      case NodeKind::Group:
        break;
      }

      desc.pins = Span<const PinSpec>(pins.data(), pins.size());
      return g.add_node(desc).unwrap();
    }

    [[nodiscard]] auto find_replacement(Span<const ReplacedNode> replacements, NodeId old_node) noexcept -> NodeId
    {
      for (const ReplacedNode &r : replacements)
      {
        if (r.old_node == old_node)
          return r.new_node;
      }
      return INVALID_INDEX;
    }

    [[nodiscard]] auto map_pin(const Graph &g, const TypeRegistry &types, Span<const ReplacedNode> replacements,
                               PinId old_pin) noexcept -> PinId
    {
      const NodeId old_node = g.pin_node(old_pin);
      const NodeId new_node = find_replacement(replacements, old_node);
      if (new_node == INVALID_INDEX)
        return old_pin;

      const PinDirection dir = g.pin_direction(old_pin);
      if (types.is_exec(g.pin_type(old_pin)))
        return (dir == PinDirection::Input) ? g.node_input(new_node, 0u) : g.node_output(new_node, 0u);

      const StringView name = g.pin_name(old_pin);
      const u32 count = g.node_pin_count(new_node);
      for (u32 i = 0u; i < count; ++i)
      {
        const PinId cand = g.node_pin(new_node, i);
        if (g.pin_direction(cand) == dir && !types.is_exec(g.pin_type(cand)) && g.pin_name(cand) == name)
          return cand;
      }
      return INVALID_INDEX;
    }
  } // namespace

  Project::Project()
  {
    add_builtin_templates(m_library, m_types);
    m_graphs.push_back(GraphEntry{
        .name = String("Main"),
        .kind = GraphKind::Main,
        .symbol = INVALID_SYMBOL,
        .graph = au::memory::make_box<Graph>(m_types),
    });
  }

  auto Project::set_read_only(bool on) -> void
  {
    m_read_only = on;
    for (GraphEntry &ge : m_graphs)
    {
      if (ge.loaded && ge.graph)
        ge.graph->set_read_only(on);
    }
  }

  auto Project::is_read_only() const noexcept -> bool
  {
    return m_read_only;
  }

  auto Project::types() noexcept -> TypeRegistry &
  {
    return m_types;
  }

  auto Project::types() const noexcept -> const TypeRegistry &
  {
    return m_types;
  }

  auto Project::library() const noexcept -> const NodeLibrary &
  {
    return m_library;
  }

  auto Project::add_template(NodeTemplate tmpl) -> au::ResultT<TemplateId, LibraryError>
  {
    if (m_read_only)
      return au::fail(LibraryError::ReadOnly);
    return m_library.add(std::move(tmpl), m_types);
  }

  auto Project::graph_count() const noexcept -> u32
  {
    return static_cast<u32>(m_graphs.size());
  }

  auto Project::graph(GraphId id) -> Graph *
  {
    if (id >= m_graphs.size())
      return nullptr;
    ensure_loaded(id);
    return m_graphs[id].graph.get();
  }

  auto Project::graph(GraphId id) const noexcept -> const Graph *
  {
    if (id >= m_graphs.size() || !m_graphs[id].loaded)
      return nullptr;
    return m_graphs[id].graph.get();
  }

  auto Project::graph_name(GraphId id) const noexcept -> StringView
  {
    if (id >= m_graphs.size())
      return {};
    return m_graphs[id].name;
  }

  auto Project::graph_kind(GraphId id) const noexcept -> GraphKind
  {
    if (id >= m_graphs.size())
      return GraphKind::Main;
    return m_graphs[id].kind;
  }

  auto Project::graph_symbol(GraphId id) const noexcept -> SymbolId
  {
    if (id >= m_graphs.size())
      return INVALID_SYMBOL;
    return m_graphs[id].symbol;
  }

  auto Project::find_graph(StringView name) const noexcept -> GraphId
  {
    for (u32 i = 0u; i < static_cast<u32>(m_graphs.size()); ++i)
    {
      const StringView entry_name = m_graphs[i].name;
      if (entry_name == name)
        return i;
    }
    return INVALID_GRAPH;
  }

  auto Project::add_graph(StringView name) -> au::ResultT<GraphId, ProjectError>
  {
    if (m_read_only)
      return au::fail(ProjectError::ReadOnly);
    if (name.empty())
      return au::fail(ProjectError::EmptyName);
    if (find_graph(name) != INVALID_GRAPH)
      return au::fail(ProjectError::DuplicateName);

    const GraphId id = static_cast<GraphId>(m_graphs.size());
    m_graphs.push_back(GraphEntry{
        .name = String(name),
        .kind = GraphKind::Main,
        .symbol = INVALID_SYMBOL,
        .graph = au::memory::make_box<Graph>(m_types),
    });
    return id;
  }

  auto Project::set_graph_key(GraphId graph, StringView key) -> bool
  {
    if (m_read_only || graph >= m_graphs.size())
      return false;
    m_graphs[graph].key = String(key);
    return true;
  }

  auto Project::graph_key(GraphId graph) const noexcept -> StringView
  {
    if (graph >= m_graphs.size())
      return {};
    return m_graphs[graph].key;
  }

  auto Project::is_valid_folder(StringView folder) noexcept -> bool
  {
    if (folder.empty())
      return true;
    if (folder[0] == '/' || folder.back() == '/')
      return false;
    for (usize i = 1u; i < folder.size(); ++i)
    {
      if (folder[i] == '/' && folder[i - 1u] == '/')
        return false;
    }
    return true;
  }

  auto Project::set_graph_folder(GraphId graph, StringView folder) -> au::ResultT<void, ProjectError>
  {
    if (m_read_only)
      return au::fail(ProjectError::ReadOnly);
    if (graph >= m_graphs.size())
      return au::fail(ProjectError::InvalidGraph);
    if (!is_valid_folder(folder))
      return au::fail(ProjectError::BadFolder);
    m_graphs[graph].folder = String(folder);
    return {};
  }

  auto Project::graph_folder(GraphId graph) const noexcept -> StringView
  {
    if (graph >= m_graphs.size())
      return {};
    return m_graphs[graph].folder;
  }

  auto Project::graphs_in_folder(StringView folder) const -> Vec<GraphId>
  {
    Vec<GraphId> out;
    if (!is_valid_folder(folder))
      return out;
    for (GraphId gid = 0u; gid < static_cast<GraphId>(m_graphs.size()); ++gid)
    {
      const StringView gf = m_graphs[gid].folder;
      if (gf == folder)
        out.push_back(gid);
    }
    return out;
  }

  auto Project::subfolders(StringView folder) const -> Vec<String>
  {
    Vec<String> out;
    if (!is_valid_folder(folder))
      return out;

    au::HashMap<String, u8> seen;
    for (const GraphEntry &ge : m_graphs)
    {
      const StringView gf = ge.folder;
      if (gf.empty())
        continue;

      StringView rest;
      if (folder.empty())
      {
        rest = gf;
      }
      else
      {
        if (gf.size() <= folder.size() + 1u)
          continue;
        if (gf.substr(0u, folder.size()) != folder || gf[folder.size()] != '/')
          continue;
        rest = gf.substr(folder.size() + 1u);
      }

      const usize slash = rest.find('/');
      const StringView seg = (slash == StringView::npos) ? rest : rest.substr(0u, slash);
      if (!seen.contains(seg))
      {
        seen.insert(String(seg), 1u);
        out.push_back(String(seg));
      }
    }

    std::sort(out.begin(), out.end(),
              [](const String &a, const String &b) noexcept
              {
                return byte_compare(a, b) < 0;
              });
    return out;
  }

  auto Project::function_count() const noexcept -> u32
  {
    return static_cast<u32>(m_functions.size());
  }

  auto Project::find_function(StringView name) const noexcept -> SymbolId
  {
    for (u32 i = 0u; i < static_cast<u32>(m_functions.size()); ++i)
    {
      const StringView fn_name = m_functions[i].name;
      if (fn_name == name)
        return i;
    }
    return INVALID_SYMBOL;
  }

  auto Project::function_name(SymbolId fn) const noexcept -> StringView
  {
    if (fn >= m_functions.size())
      return {};
    return m_functions[fn].name;
  }

  auto Project::function_signature(SymbolId fn) const noexcept -> const Signature *
  {
    if (fn >= m_functions.size())
      return nullptr;
    return &m_functions[fn].signature;
  }

  auto Project::function_graph(SymbolId fn) const noexcept -> GraphId
  {
    if (fn >= m_functions.size())
      return INVALID_GRAPH;
    return m_functions[fn].graph;
  }

  auto Project::function_entry(SymbolId fn) const noexcept -> NodeId
  {
    if (fn >= m_functions.size())
      return INVALID_INDEX;
    return m_functions[fn].entry;
  }

  auto Project::function_return(SymbolId fn) const noexcept -> NodeId
  {
    if (fn >= m_functions.size())
      return INVALID_INDEX;
    return m_functions[fn].ret;
  }

  auto Project::add_function(StringView name, const Signature &signature) -> au::ResultT<SymbolId, ProjectError>
  {
    if (m_read_only)
      return au::fail(ProjectError::ReadOnly);
    if (name.empty())
      return au::fail(ProjectError::EmptyName);
    if (find_graph(name) != INVALID_GRAPH)
      return au::fail(ProjectError::DuplicateName);

    ProjectError err = ProjectError::InvalidSymbol;
    if (!validate_signature(m_types, signature, err))
      return au::fail(err);

    const SymbolId fn = static_cast<SymbolId>(m_functions.size());
    const GraphId gid = static_cast<GraphId>(m_graphs.size());

    auto g = au::memory::make_box<Graph>(m_types);
    const NodeId entry = add_function_node(*g, NodeKind::Entry, fn, name, signature, 0.0f, 0.0f);
    const NodeId ret = add_function_node(*g, NodeKind::Return, fn, name, signature, RETURN_NODE_OFFSET_X, 0.0f);
    (void)g->connect(g->node_output(entry, 0u), g->node_input(ret, 0u));

    m_graphs.push_back(GraphEntry{
        .name = String(name),
        .kind = GraphKind::Function,
        .symbol = fn,
        .graph = std::move(g),
    });

    m_functions.push_back(FunctionEntry{
        .name = String(name),
        .signature = signature,
        .graph = gid,
        .entry = entry,
        .ret = ret,
        .call_sites = {},
    });

    return fn;
  }

  auto Project::add_call(GraphId graph, SymbolId fn, f32 x, f32 y) -> au::ResultT<NodeId, ProjectError>
  {
    if (m_read_only)
      return au::fail(ProjectError::ReadOnly);
    if (graph >= m_graphs.size())
      return au::fail(ProjectError::InvalidGraph);
    if (fn >= m_functions.size())
      return au::fail(ProjectError::InvalidSymbol);

    FunctionEntry &entry = m_functions[fn];
    ensure_loaded(graph);
    const StringView fn_name = entry.name;
    const NodeId node = add_function_node(*m_graphs[graph].graph, NodeKind::Call, fn, fn_name, entry.signature, x, y);
    entry.call_sites.push_back(CallSite{.graph = graph, .node = node});
    return node;
  }

  auto Project::find_usages(SymbolId fn) const -> Vec<CallSite>
  {
    Vec<CallSite> result;
    if (fn >= m_functions.size())
      return result;

    for (const CallSite &site : m_functions[fn].call_sites)
    {
      if (!m_graphs[site.graph].loaded ||
          m_graphs[site.graph].graph->node_state(site.node) != RecordState::Removed)
        result.push_back(site);
    }
    return result;
  }

  auto Project::rename_function(SymbolId fn, StringView name) -> au::ResultT<u32, ProjectError>
  {
    if (m_read_only)
      return au::fail(ProjectError::ReadOnly);
    if (fn >= m_functions.size())
      return au::fail(ProjectError::InvalidSymbol);
    if (name.empty())
      return au::fail(ProjectError::EmptyName);

    const GraphId existing = find_graph(name);
    if (existing != INVALID_GRAPH && existing != m_functions[fn].graph)
      return au::fail(ProjectError::DuplicateName);

    FunctionEntry &entry = m_functions[fn];
    ensure_loaded(entry.graph);
    for (const CallSite &site : entry.call_sites)
      ensure_loaded(site.graph);

    entry.name = String(name);
    m_graphs[entry.graph].name = String(name);
    m_graphs[entry.graph].graph->set_node_title(entry.entry, name);
    for (const CallSite &site : entry.call_sites)
      m_graphs[site.graph].graph->set_node_title(site.node, name);

    return static_cast<u32>(entry.call_sites.size());
  }

  auto Project::set_signature(SymbolId fn, const Signature &signature) -> au::ResultT<SignatureChange, ProjectError>
  {
    if (m_read_only)
      return au::fail(ProjectError::ReadOnly);
    if (fn >= m_functions.size())
      return au::fail(ProjectError::InvalidSymbol);

    ProjectError err = ProjectError::InvalidSymbol;
    if (!validate_signature(m_types, signature, err))
      return au::fail(err);

    FunctionEntry &fn_entry = m_functions[fn];
    const StringView fn_name = fn_entry.name;
    SignatureChange change;

    for (GraphId gid = 0u; gid < static_cast<GraphId>(m_graphs.size()); ++gid)
    {
      bool touches_graph = (gid == fn_entry.graph);
      if (!touches_graph)
      {
        for (const CallSite &site : fn_entry.call_sites)
        {
          if (site.graph == gid)
          {
            touches_graph = true;
            break;
          }
        }
      }
      if (!touches_graph)
        continue;

      ensure_loaded(gid);
      Graph &g = *m_graphs[gid].graph;
      Vec<AffectedNode> affected;

      if (gid == fn_entry.graph)
      {
        affected.push_back(AffectedNode{.old_node = fn_entry.entry, .kind = NodeKind::Entry, .call_site_index = 0u});
        affected.push_back(AffectedNode{.old_node = fn_entry.ret, .kind = NodeKind::Return, .call_site_index = 0u});
      }

      for (usize i = 0u; i < fn_entry.call_sites.size(); ++i)
      {
        const CallSite &site = fn_entry.call_sites[i];
        if (site.graph == gid && g.node_state(site.node) != RecordState::Removed)
          affected.push_back(AffectedNode{.old_node = site.node, .kind = NodeKind::Call, .call_site_index = i});
      }

      if (affected.empty())
        continue;

      change.graphs.push_back(gid);

      Vec<GroupId> recollapse_groups;
      for (const AffectedNode &target : affected)
      {
        const GroupId grp = g.node_group(target.old_node);
        if (grp != INVALID_GROUP && g.is_group_collapsed(grp))
        {
          if (std::find(recollapse_groups.begin(), recollapse_groups.end(), grp) == recollapse_groups.end())
            recollapse_groups.push_back(grp);
        }
      }
      for (GroupId grp : recollapse_groups)
        (void)g.expand(grp);

      Vec<ReplacedNode> replacements;
      replacements.reserve(affected.size());
      Vec<EdgeId> collected_edges;

      for (const AffectedNode &target : affected)
      {
        const Aabb2D rect = g.node_rect(target.old_node);
        const NodeId new_node = add_function_node(g, target.kind, fn, fn_name, signature, rect.min_x, rect.min_y);
        const String old_key(g.node_key(target.old_node));
        if (!old_key.empty())
          (void)g.set_node_key(new_node, old_key);
        if (g.node_group(target.old_node) != INVALID_GROUP)
          (void)g.replace_group_member(target.old_node, new_node);
        g.remove_node(target.old_node, &collected_edges);
        replacements.push_back(ReplacedNode{.old_node = target.old_node, .new_node = new_node});
        ++change.nodes_replaced;

        switch (target.kind)
        {
        case NodeKind::Entry:
          fn_entry.entry = new_node;
          break;
        case NodeKind::Return:
          fn_entry.ret = new_node;
          break;
        case NodeKind::Call:
          fn_entry.call_sites[target.call_site_index].node = new_node;
          break;
        case NodeKind::Builtin:
        case NodeKind::Group:
          break;
        }
      }

      std::sort(collected_edges.begin(), collected_edges.end());
      collected_edges.erase(std::unique(collected_edges.begin(), collected_edges.end()), collected_edges.end());

      for (EdgeId old_edge : collected_edges)
      {
        const NodeId ends[2] = {g.pin_node(g.edge_source(old_edge)), g.pin_node(g.edge_target(old_edge))};
        for (NodeId end_node : ends)
        {
          const GroupId grp = g.node_group(end_node);
          if (grp != INVALID_GROUP && g.is_group_collapsed(grp))
          {
            (void)g.expand(grp);
            if (std::find(recollapse_groups.begin(), recollapse_groups.end(), grp) == recollapse_groups.end())
              recollapse_groups.push_back(grp);
          }
        }
      }

      const Span<const ReplacedNode> repl_span(replacements.data(), replacements.size());
      for (EdgeId old_edge : collected_edges)
      {
        const PinId new_src = map_pin(g, m_types, repl_span, g.edge_source(old_edge));
        const PinId new_dst = map_pin(g, m_types, repl_span, g.edge_target(old_edge));
        if (new_src != INVALID_INDEX && new_dst != INVALID_INDEX && g.connect(new_src, new_dst).is_ok())
          ++change.edges_kept;
        else
          ++change.edges_dropped;
      }

      for (GroupId grp : recollapse_groups)
        (void)g.collapse(grp);
    }

    fn_entry.signature = signature;
    return change;
  }

  auto Project::find_extension_slot(StringView owner, bool &out_found) const noexcept -> usize
  {
    const auto it = std::lower_bound(m_extensions.begin(), m_extensions.end(), owner,
                                     [](const ExtensionEntry &e, StringView key) noexcept
                                     {
                                       return byte_compare(e.owner, key) < 0;
                                     });
    const usize idx = static_cast<usize>(it - m_extensions.begin());
    out_found = (idx < m_extensions.size() && byte_compare(m_extensions[idx].owner, owner) == 0);
    return idx;
  }

  auto Project::set_extension(StringView owner, Span<const u8> bytes) -> au::ResultT<void, ProjectError>
  {
    if (m_read_only)
      return au::fail(ProjectError::ReadOnly);
    if (owner.empty())
      return au::fail(ProjectError::EmptyName);

    Vec<u8> copy;
    copy.resize(bytes.size());
    if (!bytes.empty())
      AU_UNSAFE std::memcpy(copy.data(), bytes.data(), bytes.size());

    bool found = false;
    const usize idx = find_extension_slot(owner, found);
    if (found)
    {
      m_extensions[idx].bytes = std::move(copy);
      return {};
    }

    m_extensions.insert(m_extensions.begin() + static_cast<Vec<ExtensionEntry>::difference_type>(idx),
                        ExtensionEntry{.owner = String(owner), .bytes = std::move(copy)});
    return {};
  }

  auto Project::find_extension(StringView owner) const noexcept -> const Vec<u8> *
  {
    if (owner.empty())
      return nullptr;
    bool found = false;
    const usize idx = find_extension_slot(owner, found);
    return found ? &m_extensions[idx].bytes : nullptr;
  }

  auto Project::remove_extension(StringView owner) -> bool
  {
    if (m_read_only || owner.empty())
      return false;
    bool found = false;
    const usize idx = find_extension_slot(owner, found);
    if (!found)
      return false;
    m_extensions.erase(m_extensions.begin() + static_cast<Vec<ExtensionEntry>::difference_type>(idx));
    return true;
  }

  auto Project::extension_owners() const -> Vec<String>
  {
    Vec<String> out;
    out.reserve(m_extensions.size());
    for (const ExtensionEntry &entry : m_extensions)
      out.push_back(entry.owner);
    return out;
  }

  auto subfolder_at(const Project &project, StringView folder, u32 index) -> String
  {
    const Vec<String> subs = project.subfolders(folder);
    if (index >= subs.size())
      return {};
    return subs[index];
  }

  auto folder_graph_at(const Project &project, StringView folder, u32 index) -> GraphId
  {
    const Vec<GraphId> graphs = project.graphs_in_folder(folder);
    if (index >= graphs.size())
      return INVALID_GRAPH;
    return graphs[index];
  }
} // namespace lb
