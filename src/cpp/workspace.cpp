// LogicBlocks: The Visual Logic Engine
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
// Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
//
// This source code is licensed under the Apache License, Version 2.0.
// A copy of this license is included in the LICENSE file at the root of this project,
// and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.

module;

#include <algorithm>
#include <utility>

module logicblocks.workspace;

namespace lb
{
  namespace
  {
    auto set_graph_view(Vec<GraphView> &views, GraphId graph, const GraphView &v) -> void
    {
      if (graph >= views.size())
        views.resize(static_cast<usize>(graph) + 1u);
      views[graph] = v;
    }

    auto step_history(Vec<Location> &from, Vec<Location> &to, GraphId &active, Vec<GraphView> &views,
                      Vec<GraphId> &breadcrumb, const GraphView &current_view, u32 &version) -> bool
    {
      if (from.empty())
        return false;
      to.push_back(Location{
          .graph = active,
          .view = current_view,
          .breadcrumb = breadcrumb,
      });
      Location loc = std::move(from.back());
      from.pop_back();
      active = loc.graph;
      set_graph_view(views, active, loc.view);
      breadcrumb = std::move(loc.breadcrumb);
      ++version;
      return true;
    }
  } // namespace

  Workspace::Workspace(Project &project) : m_project(&project)
  {
    m_breadcrumb.push_back(MAIN_GRAPH);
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
    if (graph >= m_project->graph_count() || graph >= m_views.size())
      return DEFAULT_VIEW;
    return m_views[graph];
  }

  auto Workspace::save_view(const GraphView &view) -> void
  {
    set_graph_view(m_views, m_active, view);
  }

  auto Workspace::open(GraphId graph) -> bool
  {
    if (graph >= m_project->graph_count())
      return false;
    m_back.push_back(Location{
        .graph = m_active,
        .view = view(m_active),
        .breadcrumb = m_breadcrumb,
    });
    m_forward.clear();
    m_active = graph;
    m_breadcrumb.clear();
    m_breadcrumb.push_back(graph);
    ++m_version;
    return true;
  }

  auto Workspace::open_at(GraphId graph, NodeId node, f32 viewport_w, f32 viewport_h, bool push_crumb) -> bool
  {
    Graph *g = m_project->graph(graph);
    if (!g || !g->is_node_live(node) || viewport_w <= 0.0f || viewport_h <= 0.0f)
      return false;

    const GraphView saved = view(graph);
    const f32 zoom = std::max(saved.zoom, FOCUS_MIN_ZOOM);
    const Aabb2D rect = g->node_rect(node);

    // Match Camera2D::screen_to_world_x/y so the node rect centre lands at the viewport centre.
    Camera2D cam;
    cam.viewport_w = viewport_w;
    cam.viewport_h = viewport_h;
    cam.zoom = zoom;
    cam.origin_x = static_cast<f64>(rect.center_x()) - 0.5 * static_cast<f64>(cam.viewport_w) / static_cast<f64>(cam.zoom);
    cam.origin_y = static_cast<f64>(rect.center_y()) - 0.5 * static_cast<f64>(cam.viewport_h) / static_cast<f64>(cam.zoom);

    const GraphView focused{
        .origin_x = cam.origin_x,
        .origin_y = cam.origin_y,
        .zoom = cam.zoom,
    };

    m_back.push_back(Location{
        .graph = m_active,
        .view = view(m_active),
        .breadcrumb = m_breadcrumb,
    });
    m_forward.clear();

    m_active = graph;
    set_graph_view(m_views, graph, focused);

    if (!push_crumb)
      m_breadcrumb.clear();
    m_breadcrumb.push_back(graph);

    g->scene().select_only(node);
    ++m_version;
    return true;
  }

  auto Workspace::enter(NodeId call_node, f32 viewport_w, f32 viewport_h) -> bool
  {
    const Graph &g = active_graph();
    if (!g.is_node_live(call_node) || g.node_kind(call_node) != NodeKind::Call)
      return false;
    const SymbolId fn = g.node_symbol(call_node);
    return open_at(m_project->function_graph(fn), m_project->function_entry(fn), viewport_w, viewport_h, true);
  }

  auto Workspace::back() -> bool
  {
    return step_history(m_back, m_forward, m_active, m_views, m_breadcrumb, view(m_active), m_version);
  }

  auto Workspace::forward() -> bool
  {
    return step_history(m_forward, m_back, m_active, m_views, m_breadcrumb, view(m_active), m_version);
  }

  auto Workspace::can_back() const noexcept -> bool
  {
    return !m_back.empty();
  }

  auto Workspace::can_forward() const noexcept -> bool
  {
    return !m_forward.empty();
  }

  auto Workspace::breadcrumb() const noexcept -> Span<const GraphId>
  {
    return Span<const GraphId>(m_breadcrumb.data(), m_breadcrumb.size());
  }

  auto Workspace::version() const noexcept -> u32
  {
    return m_version;
  }

  auto Workspace::usages_of(NodeId node) const -> Vec<CallSite>
  {
    const Graph *g = m_project->graph(m_active);
    if (!g || !g->is_node_live(node))
      return {};
    const NodeKind kind = g->node_kind(node);
    if (kind != NodeKind::Entry && kind != NodeKind::Return && kind != NodeKind::Call)
      return {};
    return m_project->find_usages(g->node_symbol(node));
  }

  auto Workspace::set_signature(SymbolId fn, const Signature &signature) -> au::ResultT<SignatureChange, ProjectError>
  {
    auto res = m_project->set_signature(fn, signature);
    if (res.is_err())
      return res;
    const SignatureChange &ch = res.unwrap();
    for (GraphId gid : ch.graphs)
    {
      if (History *h = history(gid))
        h->clear();
    }
    return res;
  }
} // namespace lb
