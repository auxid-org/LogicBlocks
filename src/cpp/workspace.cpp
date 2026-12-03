// LogicBlocks: The Visual Logic Engine
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
// Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
//
// This source code is licensed under the Apache License, Version 2.0.
// A copy of this license is included in the LICENSE file at the root of this project,
// and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.

module logicblocks.workspace;

namespace lb
{
  Workspace::Workspace(Project &project) : m_project(&project)
  {
  }

  auto Workspace::project() noexcept -> Project &
  {
    return *m_project;
  }

  auto Workspace::active() const noexcept -> GraphId
  {
    return m_active;
  }

  auto Workspace::active_graph() noexcept -> Graph &
  {
    return *m_project->graph(m_active);
  }

  auto Workspace::history(GraphId graph) -> History *
  {
    if (graph >= m_project->graph_count())
      return nullptr;
    if (graph >= m_histories.size())
      m_histories.resize(static_cast<usize>(graph) + 1u);
    if (!m_histories[graph])
      m_histories[graph] = au::memory::make_box<History>();
    return m_histories[graph].get();
  }

  auto Workspace::active_history() -> History &
  {
    return *history(m_active);
  }

  auto Workspace::view(GraphId graph) const -> GraphView
  {
    (void)graph;
    return DEFAULT_VIEW;
  }

  auto Workspace::save_view(const GraphView &view) -> void
  {
    (void)view;
  }

  auto Workspace::open(GraphId graph) -> bool
  {
    (void)graph;
    return false;
  }

  auto Workspace::open_at(GraphId graph, NodeId node, f32 viewport_w, f32 viewport_h, bool push_crumb) -> bool
  {
    (void)graph;
    (void)node;
    (void)viewport_w;
    (void)viewport_h;
    (void)push_crumb;
    return false;
  }

  auto Workspace::enter(NodeId call_node, f32 viewport_w, f32 viewport_h) -> bool
  {
    (void)call_node;
    (void)viewport_w;
    (void)viewport_h;
    return false;
  }

  auto Workspace::back() -> bool
  {
    return false;
  }

  auto Workspace::forward() -> bool
  {
    return false;
  }

  auto Workspace::can_back() const noexcept -> bool
  {
    return false;
  }

  auto Workspace::can_forward() const noexcept -> bool
  {
    return false;
  }

  auto Workspace::breadcrumb() const noexcept -> Span<const GraphId>
  {
    return {};
  }

  auto Workspace::version() const noexcept -> u32
  {
    return 0u;
  }

  auto Workspace::usages_of(NodeId node) const -> Vec<CallSite>
  {
    (void)node;
    return {};
  }

  auto Workspace::set_signature(SymbolId fn, const Signature &signature) -> au::ResultT<SignatureChange, ProjectError>
  {
    (void)fn;
    (void)signature;
    return au::fail(ProjectError::InvalidSymbol);
  }
} // namespace lb
