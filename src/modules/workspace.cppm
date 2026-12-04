// LogicBlocks: The Visual Logic Engine
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
// Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
//
// This source code is licensed under the Apache License, Version 2.0.
// A copy of this license is included in the LICENSE file at the root of this project,
// and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.

export module logicblocks.workspace;

import logicblocks.types;
import logicblocks.graph;
import logicblocks.history;
import logicblocks.project;

export namespace lb
{
  // Where the camera looks in one graph. New graphs start at DEFAULT_VIEW.
  struct GraphView
  {
    f64 origin_x = -60.0;
    f64 origin_y = -90.0;
    f32 zoom = 0.8f;
  };

  inline constexpr GraphView DEFAULT_VIEW{};
  // open_at() zooms in to at least this, so the focused node is readable.
  inline constexpr f32 FOCUS_MIN_ZOOM = 0.8f;

  // One stop in the navigation history: the graph, its view when we left it, and the breadcrumb.
  struct Location
  {
    GraphId graph = INVALID_GRAPH;
    GraphView view;
    Vec<GraphId> breadcrumb;
  };

  // The editing session over a project: which graph is open, a camera view and an undo history
  // per graph, back / forward navigation and the breadcrumb. It never renders; the engine copies
  // view() into its camera after each navigation and calls save_view() before one.
  //
  // Navigation rules:
  //   open(g) shows g with its saved view; the breadcrumb becomes [g].
  //   open_at(g, node, w, h) shows g centred on the node's rect at zoom max(saved zoom,
  //     FOCUS_MIN_ZOOM) for a viewport of w x h screen pixels, and selects only that node; the
  //     breadcrumb becomes [g] unless `push_crumb` is set, in which case g is appended.
  //   enter(node, w, h): if `node` is a live Call node of the active graph, open_at(its function's
  //     graph, the function's Entry, w, h) with push_crumb; returns false otherwise.
  //   Every successful open / open_at / enter pushes the current Location onto the back stack and
  //     clears the forward stack. Opening the active graph again (open(active())) still counts.
  //   back() / forward() move one Location between the stacks, restoring graph, view and
  //     breadcrumb exactly, after saving the current one.
  //   Every navigation increments version().
  //
  // Read-only mode (Project::is_read_only()): navigation (open, open_at, enter, back, forward)
  // and views still work; set_signature() fails with ProjectError::ReadOnly.
  class Workspace
  {
public:
    // Starts on MAIN_GRAPH with DEFAULT_VIEW and breadcrumb [MAIN_GRAPH]. `project` must outlive it.
    explicit Workspace(Project &project);

    [[nodiscard]] auto project() noexcept -> Project &;
    [[nodiscard]] auto active() const noexcept -> GraphId;
    [[nodiscard]] auto active_graph() noexcept -> Graph &;
    // The graph's history, created on first use (graphs added to the project later get one too).
    // nullptr for an invalid id.
    [[nodiscard]] auto history(GraphId graph) -> History *;
    [[nodiscard]] auto active_history() -> History &;

    // The saved view of a graph (DEFAULT_VIEW until it has one), or DEFAULT_VIEW for an invalid id.
    [[nodiscard]] auto view(GraphId graph) const -> GraphView;
    // Stores the active graph's current view (the engine's camera).
    auto save_view(const GraphView &view) -> void;

    // --- Navigation (false, changing nothing, for an invalid graph, a removed or invalid node, or a
    // viewport size <= 0) ---
    auto open(GraphId graph) -> bool;
    auto open_at(GraphId graph, NodeId node, f32 viewport_w, f32 viewport_h, bool push_crumb = false) -> bool;
    auto enter(NodeId call_node, f32 viewport_w, f32 viewport_h) -> bool;
    auto back() -> bool;
    auto forward() -> bool;
    [[nodiscard]] auto can_back() const noexcept -> bool;
    [[nodiscard]] auto can_forward() const noexcept -> bool;
    [[nodiscard]] auto breadcrumb() const noexcept -> Span<const GraphId>;
    [[nodiscard]] auto version() const noexcept -> u32;

    // Live call sites of the function a node belongs to: for a live Entry, Return or Call node of
    // the active graph, project().find_usages(its symbol); empty otherwise (also for removed nodes).
    [[nodiscard]] auto usages_of(NodeId node) const -> Vec<CallSite>;

    // Changes a function's signature through Project::set_signature and clears the history of
    // every graph it touched (their edits may refer to replaced nodes). Fails with
    // ProjectError::ReadOnly (without clearing histories) while the project is read-only.
    auto set_signature(SymbolId fn, const Signature &signature) -> au::ResultT<SignatureChange, ProjectError>;

private:
    Project *m_project;
    GraphId m_active = MAIN_GRAPH;
    Vec<GraphView> m_views;                  // by GraphId, grown on demand
    Vec<au::memory::Box<History>> m_histories; // by GraphId, null until first use; boxed for stable addresses
    Vec<GraphId> m_breadcrumb;
    Vec<Location> m_back;
    Vec<Location> m_forward;
    u32 m_version = 0;
  };
} // namespace lb
