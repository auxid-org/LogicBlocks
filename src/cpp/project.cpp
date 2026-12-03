// LogicBlocks: The Visual Logic Engine
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
// Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
//
// This source code is licensed under the Apache License, Version 2.0.
// A copy of this license is included in the LICENSE file at the root of this project,
// and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.

module logicblocks.project;

namespace lb
{
  Project::Project() {}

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

  auto Project::graph_count() const noexcept -> u32
  {
    return 0u;
  }

  auto Project::graph(GraphId) noexcept -> Graph *
  {
    return nullptr;
  }

  auto Project::graph(GraphId) const noexcept -> const Graph *
  {
    return nullptr;
  }

  auto Project::graph_name(GraphId) const noexcept -> StringView
  {
    return {};
  }

  auto Project::graph_kind(GraphId) const noexcept -> GraphKind
  {
    return GraphKind::Main;
  }

  auto Project::graph_symbol(GraphId) const noexcept -> SymbolId
  {
    return INVALID_SYMBOL;
  }

  auto Project::find_graph(StringView) const noexcept -> GraphId
  {
    return INVALID_GRAPH;
  }

  auto Project::add_graph(StringView) -> au::ResultT<GraphId, ProjectError>
  {
    return au::fail(ProjectError::InvalidSymbol);
  }

  auto Project::function_count() const noexcept -> u32
  {
    return 0u;
  }

  auto Project::find_function(StringView) const noexcept -> SymbolId
  {
    return INVALID_SYMBOL;
  }

  auto Project::function_name(SymbolId) const noexcept -> StringView
  {
    return {};
  }

  auto Project::function_signature(SymbolId) const noexcept -> const Signature *
  {
    return nullptr;
  }

  auto Project::function_graph(SymbolId) const noexcept -> GraphId
  {
    return INVALID_GRAPH;
  }

  auto Project::function_entry(SymbolId) const noexcept -> NodeId
  {
    return INVALID_INDEX;
  }

  auto Project::function_return(SymbolId) const noexcept -> NodeId
  {
    return INVALID_INDEX;
  }

  auto Project::add_function(StringView, const Signature &) -> au::ResultT<SymbolId, ProjectError>
  {
    return au::fail(ProjectError::InvalidSymbol);
  }

  auto Project::add_call(GraphId, SymbolId, f32, f32) -> au::ResultT<NodeId, ProjectError>
  {
    return au::fail(ProjectError::InvalidSymbol);
  }

  auto Project::find_usages(SymbolId) const -> Vec<CallSite>
  {
    return {};
  }

  auto Project::rename_function(SymbolId, StringView) -> au::ResultT<u32, ProjectError>
  {
    return au::fail(ProjectError::InvalidSymbol);
  }

  auto Project::set_signature(SymbolId, const Signature &) -> au::ResultT<SignatureChange, ProjectError>
  {
    return au::fail(ProjectError::InvalidSymbol);
  }
} // namespace lb
