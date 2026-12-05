// LogicBlocks: The Visual Logic Engine
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
// Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
//
// This source code is licensed under the Apache License, Version 2.0.
// A copy of this license is included in the LICENSE file at the root of this project,
// and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.

export module logicblocks.engine;

import logicblocks.types;
import logicblocks.type_registry;
import logicblocks.node_library;
import logicblocks.graph;
import logicblocks.demo;
import logicblocks.history;
import logicblocks.editor;
import logicblocks.project;
import logicblocks.workspace;

using namespace au;

export namespace lb
{
  struct EngineStats
  {
    i32 canvas_status = 0; // Canvas2D::status(): -1 failed, 0 initializing, 1 ready
    LodLevel lod = LodLevel::Lod0_Full;
    f32 zoom = 1.0f;
    u32 visible_cards = 0; // only counted at LOD 0
    u32 glyphs = 0;
    u32 clusters = 0;
    u32 selected = 0;
    u32 cards = 0;
    u32 pending = 0; // cards waiting for the next BVH rebuild
    u32 text_cache_hits = 0;
  };

  // Owns the canvas, camera, graph and editor, and turns pointer input into graph edits.
  // It knows nothing about the platform: the caller supplies the surface through
  // `info` and calls on_frame() from its own main loop.
  class Engine
  {
public:
    // `info.surface_user_data` must stay valid until the canvas is ready.
    static auto create(const iavis::Canvas2DInitInfo &info, f32 css_width, f32 css_height, f32 dpr)
        -> Result<memory::Box<Engine>>;

    // Renders one frame. Returns false once the canvas has failed, after
    // printing the error, so the caller can stop its loop.
    auto on_frame() -> bool;

    auto resize(f32 fb_width, f32 fb_height, f32 dpr) -> void;

    // Screen coordinates are CSS pixels from the canvas' top-left corner.
    auto pointer_down(f32 sx, f32 sy, bool shift) -> void;
    auto pointer_move(f32 sx, f32 sy) -> void;
    auto pointer_up(f32 sx, f32 sy) -> void;
    auto wheel(f32 sx, f32 sy, f32 factor) -> void;

    // Double-clicking a value node returns its NodeId; a Call node enters its function;
    // Entry/Return populates usages; a group's proxy node toggles the group; empty space adds the
    // next template and returns INVALID_INDEX (does nothing while read-only).
    auto double_click(f32 sx, f32 sy) -> NodeId;
    auto delete_selected() -> void;
    // Editor::group_selection on the active graph ("Group" when `title` is empty).
    auto group_selected(StringView title) -> bool;
    // Editor::ungroup on the primary selected node.
    auto ungroup_selected() -> bool;
    auto undo() -> bool;
    auto redo() -> bool;
    auto cancel() -> void;

    [[nodiscard]] auto node_value(NodeId node) const noexcept -> StringView;
    auto set_value(NodeId node, StringView text) -> bool;

    // --- Persistence ---
    auto save_project(Vec<u8> &out) -> void;
    // Loads `bytes` lazily with optional `host_templates` (Project::load rules).
    // Returns 0 on success, or 1 + static_cast<u32>(LoadError) on failure. Loaded project starts writable.
    auto load_project(Span<const u8> bytes, Span<const NodeTemplate> host_templates = {}) -> u32;
    auto import_lbg(Span<const u8> bytes, StringView name) -> u32;

    // --- Read-only & Project ---
    // Forwards to Project::set_read_only() / Project::is_read_only(). While read-only, edits
    // (double-click on empty space adding a card, delete, group, ungroup, set_value, undo, redo,
    // dragging, wiring, import_lbg) do nothing and return their no-op value; navigation, selection,
    // pan/zoom, and group folding still work.
    auto set_read_only(bool on) -> void;
    [[nodiscard]] auto is_read_only() const noexcept -> bool;
    [[nodiscard]] auto project() const noexcept -> const Project &;

    // --- Navigation ---
    auto open_graph(GraphId graph) -> bool;
    auto back() -> bool;
    auto forward() -> bool;
    auto open_usage(u32 index) -> bool;

    [[nodiscard]] auto graph_count() const noexcept -> u32;
    [[nodiscard]] auto graph_name(GraphId graph) const noexcept -> StringView;
    [[nodiscard]] auto graph_kind(GraphId graph) const noexcept -> GraphKind;
    [[nodiscard]] auto active_graph() const noexcept -> GraphId;
    [[nodiscard]] auto can_back() const noexcept -> bool;
    [[nodiscard]] auto can_forward() const noexcept -> bool;
    [[nodiscard]] auto breadcrumb() const noexcept -> Span<const GraphId>;
    [[nodiscard]] auto usages() const noexcept -> Span<const CallSite>;
    [[nodiscard]] auto node_title(GraphId graph, NodeId node) const noexcept -> StringView;
    [[nodiscard]] auto ui_version() const noexcept -> u32;

    [[nodiscard]] auto stats() const -> EngineStats;

    ~Engine() = default;
    Engine(const Engine &) = delete;
    Engine &operator=(const Engine &) = delete;
    Engine(Engine &&) = delete;
    Engine &operator=(Engine &&) = delete;

protected:
    // Protected rather than private so memory::make_box_protected can build it.
    Engine() = default;

private:
    Canvas2D m_canvas;
    Camera2D m_camera;
    memory::Box<Project> m_project;
    memory::Box<Workspace> m_workspace;
    memory::Box<Editor> m_editor;
    TextRunCache m_trc;

    Vec<GlyphQuad> m_glyphs;
    Vec<Cluster2D> m_clusters;
    Vec<u32> m_visible;
    Vec<CallSite> m_usages;

    bool m_panning = false;

    f32 m_last_x = 0.0f;
    f32 m_last_y = 0.0f;
    u64 m_start_ns = 0;

    u64 m_generation = 1;
    u32 m_last_clicked = INVALID_INDEX; // survives the selection clear of a double-click's first press
    u32 m_next_template = 0u;
    u32 m_usages_version = 0u;

private:
    auto save_camera_view() -> void;
    auto on_navigated() -> void;
    auto add_node_at(f32 wx, f32 wy) -> void;
    auto emit_labels(NodeId node) -> void;
  };
} // namespace lb
