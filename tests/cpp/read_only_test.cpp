// LogicBlocks: The Visual Logic Engine
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
// Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
//
// This source code is licensed under the Apache License, Version 2.0.
// A copy of this license is included in the LICENSE file at the root of this project,
// and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.

#include <auxid/macros.hpp>

#include <cstring>
#include <utility>

import auxid;
import auxid.test;
import logicblocks;

using namespace au;
using namespace lb;

namespace
{
  struct LbgHeaderDisk
  {
    char magic[4];
    u16 version_major;
    u16 version_minor;
    u32 flags;
    u32 chunk_count;
    u32 node_count;
    u32 pin_count;
    u32 edge_count;
    u32 pin_type_count;
    u64 string_pool_bytes;
    u64 payload_hash;
    u64 reserved[2];
  };
  static_assert(sizeof(LbgHeaderDisk) == 64);

  struct LbgChunkDisk
  {
    char fourcc[4];
    u32 codec;
    u64 file_offset;
    u64 stored_bytes;
    u64 raw_bytes;
  };
  static_assert(sizeof(LbgChunkDisk) == 32);

  [[nodiscard]] auto read_u64_le(const u8 *p) noexcept -> u64
  {
    u64 v = 0u;
    AU_UNSAFE std::memcpy(&v, p, sizeof(u64));
    return v;
  }

  [[nodiscard]] auto lbg_hash64(const u8 *data, usize len) noexcept -> u64
  {
    constexpr u64 P1 = 0x9E3779B185EBCA87ULL;
    constexpr u64 P2 = 0xC2B2AE3D27D4EB4FULL;
    constexpr u64 P3 = 0x165667B19E3779F9ULL;

    u64 h = 0xCBF29CE484222325ULL ^ (static_cast<u64>(len) * P1);
    usize i = 0u;
    while (i + 8u <= len)
    {
      u64 k = read_u64_le(data + i);
      k *= P2;
      k = (k << 31u) | (k >> 33u);
      k *= P1;
      h ^= k;
      h = ((h << 27u) | (h >> 37u)) * P1 + P3;
      i += 8u;
    }
    while (i < len)
    {
      h ^= static_cast<u64>(data[i]) * P3;
      h = ((h << 11u) | (h >> 53u)) * P1;
      ++i;
    }
    h ^= h >> 33u;
    h *= P2;
    h ^= h >> 29u;
    h *= P3;
    h ^= h >> 32u;
    return h;
  }

  auto make_minimal_lbg() -> Vec<u8>
  {
    constexpr u32 chunk_count = 5u;
    const char fourccs[chunk_count][4] = {
        {'T', 'Y', 'P', 'E'},
        {'S', 'T', 'R', 'P'},
        {'N', 'O', 'D', 'E'},
        {'P', 'I', 'N', 'S'},
        {'E', 'D', 'G', 'E'},
    };
    const u64 data_offset = sizeof(LbgHeaderDisk) + static_cast<u64>(chunk_count) * sizeof(LbgChunkDisk);

    Vec<u8> out(static_cast<usize>(data_offset), 0u);
    LbgChunkDisk chunks[chunk_count]{};
    for (u32 i = 0u; i < chunk_count; ++i)
    {
      AU_UNSAFE std::memcpy(chunks[i].fourcc, fourccs[i], 4u);
      chunks[i].codec = 0u;
      chunks[i].file_offset = data_offset;
      chunks[i].stored_bytes = 0u;
      chunks[i].raw_bytes = 0u;
    }
    AU_UNSAFE std::memcpy(out.data() + sizeof(LbgHeaderDisk), chunks, sizeof(chunks));

    LbgHeaderDisk hdr{};
    hdr.magic[0] = 'L';
    hdr.magic[1] = 'B';
    hdr.magic[2] = 'G';
    hdr.magic[3] = '1';
    hdr.version_major = 1u;
    hdr.version_minor = 0u;
    hdr.chunk_count = chunk_count;
    hdr.payload_hash = lbg_hash64(out.data() + sizeof(LbgHeaderDisk), out.size() - sizeof(LbgHeaderDisk));
    AU_UNSAFE std::memcpy(out.data(), &hdr, sizeof(hdr));
    return out;
  }

  auto verified_edge_midpoint(const Graph &graph, EdgeId edge, f32 &out_x, f32 &out_y) -> bool
  {
    const auto &sc = graph.scene();
    if (edge >= sc.beziers.size())
      return false;
    const Bezier2D &z = sc.beziers[edge];
    out_x = 0.5f * (z.x0 + z.x1);
    out_y = 0.5f * (z.y0 + z.y1);
    const Aabb2D search_box{out_x - EDGE_SEARCH_HALF_SIZE, out_y - EDGE_SEARCH_HALF_SIZE,
                            out_x + EDGE_SEARCH_HALF_SIZE, out_y + EDGE_SEARCH_HALF_SIZE};
    return sc.pick_connector(out_x, out_y, EDGE_PICK_DISTANCE_PX, search_box) == edge;
  }

  struct ReadOnlyBlock final : test::Block
  {
    [[nodiscard]] auto get_name() const -> const char * override
    {
      return "lb::read_only";
    }

    auto declare_tests() -> void override
    {
      add_test("graph_mutators_rejected", [this] { return graph_mutators_rejected(); });
      add_test("project_mutators_rejected", [this] { return project_mutators_rejected(); });
      add_test("editor_and_history_read_only", [this] { return editor_and_history_read_only(); });
      add_test("editor_pointer_selection_pick_and_toggle",
               [this] { return editor_pointer_selection_pick_and_toggle(); });
      add_test("workspace_navigation_works_set_signature_fails",
               [this] { return workspace_navigation_works_set_signature_fails(); });
      add_test("save_identical_and_load_starts_writable",
               [this] { return save_identical_and_load_starts_writable(); });
      add_test("lazy_load_decodes_as_read_only", [this] { return lazy_load_decodes_as_read_only(); });
      add_test("set_read_only_false_restores_editing",
               [this] { return set_read_only_false_restores_editing(); });
    }

    auto check_bytes_eq(Span<const u8> actual, Span<const u8> expected, const char *label) -> bool
    {
      if (!check_eq(static_cast<u32>(actual.size()), static_cast<u32>(expected.size()), label))
        return false;
      for (usize i = 0u; i < expected.size(); ++i)
      {
        if (actual[i] != expected[i])
          return check_eq(actual[i], expected[i], label);
      }
      return true;
    }

    auto graph_mutators_rejected() -> bool
    {
      Project p;
      Graph &g = *p.graph(MAIN_GRAPH);
      const TemplateId tmpl_int = p.library().find("Integer Value");
      const TemplateId tmpl_for = p.library().find("For Loop");

      const NodeId n_val = g.instantiate(p.library(), tmpl_int, 0.0f, 0.0f).unwrap();
      const NodeId n_for = g.instantiate(p.library(), tmpl_for, 300.0f, 0.0f).unwrap();
      const NodeId n_free = g.instantiate(p.library(), tmpl_int, 600.0f, 0.0f).unwrap();
      const NodeId n_rem = g.instantiate(p.library(), tmpl_int, 0.0f, 200.0f).unwrap();
      const EdgeId e_live = g.connect(g.node_output(n_val, 0u), g.node_input(n_for, 1u)).unwrap();
      const EdgeId e_rem = g.connect(g.node_output(n_free, 0u), g.node_input(n_for, 2u)).unwrap();

      if (!check(g.set_value(n_val, "10"), "set initial value") ||
          !check(g.set_node_title(n_val, "Int0"), "set initial title") ||
          !check(g.set_node_key(n_val, "k:val"), "set initial key") ||
          !check(g.remove_node(n_rem), "remove n_rem before read-only") ||
          !check(g.remove_edge(e_rem), "remove e_rem before read-only"))
        return false;

      const NodeId grp_members[] = {n_val};
      const GroupId grp_active = g.add_group(Span<const NodeId>(grp_members, 1u), "ActiveGrp").unwrap();
      const NodeId grp_dissolved_members[] = {n_free};
      const GroupId grp_dissolved = g.add_group(Span<const NodeId>(grp_dissolved_members, 1u), "Dissolved").unwrap();
      if (!check(g.ungroup(grp_dissolved), "ungroup dissolved before read-only"))
        return false;

      // Also need an ungrouped live node to test replace_group_member rejection.
      const NodeId n_ungrouped = g.instantiate(p.library(), tmpl_int, 600.0f, 200.0f).unwrap();

      const u32 nodes_before = g.node_count();
      const u32 pins_before = g.pin_count();
      const u32 edges_before = g.edge_count();
      const u32 live_nodes_before = g.live_node_count();
      const u32 live_edges_before = g.live_edge_count();
      const u32 error_nodes_before = g.error_node_count();
      const u32 groups_before = g.group_count();
      const String text_before = p.to_text();

      g.set_read_only(true);
      if (!check(g.is_read_only(), "graph is_read_only() true"))
        return false;

      // Building mutators fail with GraphError::ReadOnly
      NodeDesc desc;
      desc.title = "Extra";
      auto r_add = g.add_node(desc);
      auto r_inst = g.instantiate(p.library(), tmpl_int, 10.0f, 10.0f);
      auto r_conn = g.connect(g.node_output(n_ungrouped, 0u), g.node_input(n_for, 2u));
      if (!check(r_add.is_err() && r_add.unwrap_err() == GraphError::ReadOnly, "add_node -> GraphError::ReadOnly") ||
          !check(r_inst.is_err() && r_inst.unwrap_err() == GraphError::ReadOnly,
                 "instantiate -> GraphError::ReadOnly") ||
          !check(r_conn.is_err() && r_conn.unwrap_err() == GraphError::ReadOnly, "connect -> GraphError::ReadOnly"))
        return false;

      // Editing bool mutators return false
      if (!check_not(g.move_node(n_val, 50.0f, 50.0f), "move_node -> false") ||
          !check_not(g.remove_node(n_val), "remove_node -> false") ||
          !check_not(g.restore_node(n_rem), "restore_node -> false") ||
          !check_not(g.remove_edge(e_live), "remove_edge -> false") ||
          !check_not(g.restore_edge(e_rem), "restore_edge -> false") ||
          !check_not(g.set_value(n_val, "99"), "set_value -> false") ||
          !check_not(g.set_node_title(n_val, "Changed"), "set_node_title -> false") ||
          !check_not(g.set_node_key(n_val, "changed"), "set_node_key -> false"))
        return false;

      // Group mutators rejected
      const NodeId new_grp_m[] = {n_ungrouped};
      auto r_add_grp = g.add_group(Span<const NodeId>(new_grp_m, 1u), "Blocked");
      if (!check(r_add_grp.is_err() && r_add_grp.unwrap_err() == GroupError::ReadOnly,
                 "add_group -> GroupError::ReadOnly") ||
          !check_not(g.ungroup(grp_active), "ungroup -> false") ||
          !check_not(g.regroup(grp_dissolved), "regroup -> false") ||
          !check_not(g.set_group_title(grp_active, "NewTitle"), "set_group_title -> false") ||
          !check_not(g.replace_group_member(n_val, n_ungrouped), "replace_group_member -> false"))
        return false;

      // Nothing changed
      if (!check_eq(g.node_count(), nodes_before, "node_count unchanged") ||
          !check_eq(g.pin_count(), pins_before, "pin_count unchanged") ||
          !check_eq(g.edge_count(), edges_before, "edge_count unchanged") ||
          !check_eq(g.live_node_count(), live_nodes_before, "live_node_count unchanged") ||
          !check_eq(g.live_edge_count(), live_edges_before, "live_edge_count unchanged") ||
          !check_eq(g.error_node_count(), error_nodes_before, "error_node_count unchanged") ||
          !check_eq(g.group_count(), groups_before, "group_count unchanged") ||
          !check_approx(g.node_rect(n_val).min_x, 0.0f, "n_val x unchanged") ||
          !check_eq(g.node_value(n_val), "10", "n_val value unchanged") ||
          !check_eq(g.node_title(n_val), "Int0", "n_val title unchanged") ||
          !check_eq(g.node_key(n_val), "k:val", "n_val key unchanged") ||
          !check_eq(g.group_title(grp_active), "ActiveGrp", "group title unchanged") ||
          !check_eq(g.node_group(n_val), grp_active, "n_val still in grp_active") ||
          !check(g.is_group_dissolved(grp_dissolved), "grp_dissolved still dissolved") ||
          !check_eq(p.to_text(), text_before, "to_text() before == after"))
        return false;

      // collapse() and expand() still work while read-only
      return check(g.collapse(grp_active), "collapse() works while read-only") &&
             check(g.is_group_collapsed(grp_active), "group collapsed") &&
             check(g.expand(grp_active), "expand() works while read-only") &&
             check_not(g.is_group_collapsed(grp_active), "group expanded");
    }

    auto project_mutators_rejected() -> bool
    {
      Project p;
      const PinTypeId t_int = p.types().find("integer");
      Signature sig;
      sig.inputs.push_back({"x", t_int});
      sig.outputs.push_back({"y", t_int});
      const SymbolId fn = p.add_function("Fn", sig).unwrap();
      (void)p.add_call(MAIN_GRAPH, fn, 100.0f, 50.0f).unwrap();
      (void)p.set_graph_key(MAIN_GRAPH, "k:main");
      (void)p.set_graph_folder(MAIN_GRAPH, "FolderA");
      const u8 ext_data[] = {1u, 2u, 3u};
      (void)p.set_extension("host", Span<const u8>(ext_data, sizeof(ext_data)));

      const Vec<u8> lbg_bytes = make_minimal_lbg();
      const u32 graphs_before = p.graph_count();
      const u32 funcs_before = p.function_count();
      const String text_before = p.to_text();

      p.set_read_only(true);
      if (!check(p.is_read_only(), "project is_read_only() true") ||
          !check(p.graph(MAIN_GRAPH)->is_read_only(), "main graph marked read-only") ||
          !check(p.graph(p.function_graph(fn))->is_read_only(), "function graph marked read-only"))
        return false;

      Signature sig2;
      sig2.inputs.push_back({"a", t_int});
      sig2.inputs.push_back({"b", t_int});
      sig2.outputs.push_back({"y", t_int});

      auto r_graph = p.add_graph("Sub");
      auto r_folder = p.set_graph_folder(MAIN_GRAPH, "Other");
      auto r_fn = p.add_function("Fn2", sig);
      auto r_call = p.add_call(MAIN_GRAPH, fn, 200.0f, 200.0f);
      auto r_ren = p.rename_function(fn, "FnRenamed");
      auto r_sig = p.set_signature(fn, sig2);
      auto r_ext = p.set_extension("host2", Span<const u8>(ext_data, sizeof(ext_data)));
      auto r_lbg = p.import_lbg(Span<const u8>(lbg_bytes.data(), lbg_bytes.size()), "Imported");

      if (!check(r_graph.is_err() && r_graph.unwrap_err() == ProjectError::ReadOnly,
                 "add_graph -> ProjectError::ReadOnly") ||
          !check_not(p.set_graph_key(MAIN_GRAPH, "changed"), "set_graph_key -> false") ||
          !check(r_folder.is_err() && r_folder.unwrap_err() == ProjectError::ReadOnly,
                 "set_graph_folder -> ProjectError::ReadOnly") ||
          !check(r_fn.is_err() && r_fn.unwrap_err() == ProjectError::ReadOnly,
                 "add_function -> ProjectError::ReadOnly") ||
          !check(r_call.is_err() && r_call.unwrap_err() == ProjectError::ReadOnly,
                 "add_call -> ProjectError::ReadOnly") ||
          !check(r_ren.is_err() && r_ren.unwrap_err() == ProjectError::ReadOnly,
                 "rename_function -> ProjectError::ReadOnly") ||
          !check(r_sig.is_err() && r_sig.unwrap_err() == ProjectError::ReadOnly,
                 "set_signature -> ProjectError::ReadOnly") ||
          !check(r_ext.is_err() && r_ext.unwrap_err() == ProjectError::ReadOnly,
                 "set_extension -> ProjectError::ReadOnly") ||
          !check_not(p.remove_extension("host"), "remove_extension -> false") ||
          !check(r_lbg.is_err() && r_lbg.unwrap_err() == LbgError::ReadOnly,
                 "import_lbg -> LbgError::ReadOnly"))
        return false;

      // Nothing changed; queries still work
      return check_eq(p.graph_count(), graphs_before, "graph_count unchanged") &&
             check_eq(p.function_count(), funcs_before, "function_count unchanged") &&
             check_eq(p.graph_key(MAIN_GRAPH), "k:main", "graph_key unchanged") &&
             check_eq(p.graph_folder(MAIN_GRAPH), "FolderA", "graph_folder unchanged") &&
             check_eq(p.function_name(fn), "Fn", "function_name unchanged") &&
             check(p.find_extension("host") != nullptr, "extension still present") &&
             check(p.find_extension("host2") == nullptr, "new extension not added") &&
             check_eq(static_cast<u32>(p.find_usages(fn).size()), 1u, "find_usages query works") &&
             check_eq(p.to_text(), text_before, "to_text() before == after");
    }

    auto editor_and_history_read_only() -> bool
    {
      Project p;
      Graph &g = *p.graph(MAIN_GRAPH);
      History h;
      Editor ed(g, h, p.library());

      const TemplateId tmpl_int = p.library().find("Integer Value");
      const TemplateId tmpl_for = p.library().find("For Loop");
      const NodeId n0 = ed.add_node(tmpl_int, 0.0f, 0.0f);
      const NodeId n1 = ed.add_node(tmpl_for, 400.0f, 0.0f);
      const NodeId n2 = ed.add_node(tmpl_int, 0.0f, 250.0f);
      const EdgeId e0 = ed.connect(g.node_output(n0, 0u), g.node_input(n1, 1u)).unwrap();
      if (!check(ed.set_value(n0, "7"), "set initial value"))
        return false;

      // Group n2 so we can test ungroup rejection too; then expand it so n2 is live.
      g.scene().select_only(n2);
      const GroupId grp = ed.group_selection("G");
      if (!check_neq(grp, INVALID_GROUP, "create group") ||
          !check(ed.toggle_group(g.group_proxy(grp)), "expand group"))
        return false;

      // Add an extra node and undo it so BOTH can_undo() and can_redo() are true!
      const NodeId n_undone = ed.add_node(tmpl_int, 800.0f, 0.0f);
      if (!check_neq(n_undone, INVALID_INDEX, "add n_undone") ||
          !check(ed.undo(), "undo n_undone to populate redo stack"))
        return false;

      const u32 undo_before = h.undo_count();
      const u32 redo_before = h.redo_count();
      const u32 live_nodes_before = g.live_node_count();
      const u32 live_edges_before = g.live_edge_count();
      const String text_before = p.to_text();

      g.set_read_only(true);

      // Select e0 first to verify delete_selection() does not even clear selected_edge().
      f32 mid_x = 0.0f;
      f32 mid_y = 0.0f;
      if (!check(verified_edge_midpoint(g, e0, mid_x, mid_y), "verified edge midpoint"))
        return false;
      (void)ed.pointer_down(mid_x, mid_y, false);
      if (!check_eq(ed.selected_edge(), e0, "e0 selected") ||
          !check_not(ed.delete_selection(), "delete_selection on edge -> false") ||
          !check_eq(ed.selected_edge(), e0, "selected_edge preserved when read-only"))
        return false;

      // Select n0 to test delete_selection() on nodes and group_selection().
      (void)ed.pointer_down(90.0f, 10.0f, false);
      ed.pointer_up(90.0f, 10.0f);

      auto r_conn = ed.connect(g.node_output(n2, 0u), g.node_input(n1, 2u));
      if (!check_eq(ed.add_node(tmpl_int, 100.0f, 100.0f), INVALID_INDEX, "add_node -> INVALID_INDEX") ||
          !check(r_conn.is_err() && r_conn.unwrap_err() == GraphError::ReadOnly,
                 "connect -> GraphError::ReadOnly") ||
          !check_not(ed.delete_selection(), "delete_selection on node -> false") ||
          !check_not(ed.set_value(n0, "99"), "set_value -> false") ||
          !check_eq(ed.group_selection("Blocked"), INVALID_GROUP, "group_selection -> INVALID_GROUP") ||
          !check_not(ed.ungroup(n2), "ungroup -> false") ||
          !check_not(ed.undo(), "editor.undo -> false") ||
          !check_not(ed.redo(), "editor.redo -> false") ||
          !check_not(h.undo(g), "history.undo -> false") ||
          !check_not(h.redo(g), "history.redo -> false"))
        return false;

      return check_eq(h.undo_count(), undo_before, "undo_count unchanged") &&
             check_eq(h.redo_count(), redo_before, "redo_count unchanged") &&
             check(h.can_undo(), "can_undo unchanged") &&
             check(h.can_redo(), "can_redo unchanged") &&
             check_eq(g.live_node_count(), live_nodes_before, "live_node_count unchanged") &&
             check_eq(g.live_edge_count(), live_edges_before, "live_edge_count unchanged") &&
             check_eq(g.node_value(n0), "7", "n0 value unchanged") &&
             check_not(g.is_group_dissolved(grp), "group still active") &&
             check_eq(p.to_text(), text_before, "to_text() before == after");
    }

    auto editor_pointer_selection_pick_and_toggle() -> bool
    {
      TypeRegistry types;
      NodeLibrary library;
      add_builtin_templates(library, types);
      Graph g(types);
      History h;
      Editor ed(g, h, library);

      const TemplateId tmpl_int = library.find("Integer Value");
      const NodeId n0 = ed.add_node(tmpl_int, 0.0f, 0.0f);
      const NodeId n1 = ed.add_node(tmpl_int, 300.0f, 0.0f);
      g.scene().select_only(n0);
      const GroupId grp = ed.group_selection("Grp");
      if (!check_neq(grp, INVALID_GROUP, "group created") ||
          !check(ed.toggle_group(g.group_proxy(grp)), "expand group before read-only"))
        return false;

      // Populate redo stack so we verify toggle_group while read-only doesn't clear redo either!
      const NodeId n_temp = ed.add_node(tmpl_int, 600.0f, 0.0f);
      if (!check_neq(n_temp, INVALID_INDEX, "add n_temp") ||
          !check(ed.undo(), "undo n_temp"))
        return false;

      const u32 undo_before = h.undo_count();
      const u32 redo_before = h.redo_count();

      g.set_read_only(true);

      // 1. Picking works
      const PinId out1 = g.node_output(n1, 0u);
      const f32 px = g.scene().markers[out1].world_x;
      const f32 py = g.scene().markers[out1].world_y;
      const Pick p_pin = ed.pick(px, py);
      if (!check(p_pin.target == PointerTarget::Pin, "pick pin works") ||
          !check_eq(p_pin.pin, out1, "picked out1"))
        return false;

      // 2. pointer_down on a pin returns PointerTarget::Pin and does not start a wire
      const PointerTarget t_pin = ed.pointer_down(px, py, false);
      if (!check(t_pin == PointerTarget::Pin, "pointer_down on pin returns Pin") ||
          !check_not(ed.wire().active, "wire not started while read-only"))
        return false;
      ed.pointer_move(90.0f, 10.0f);
      ed.pointer_up(90.0f, 10.0f);
      if (!check_not(ed.wire().active, "wire still inactive"))
        return false;

      // 3. pointer_down on a node selects as usual, never starts a drag, pointer_move does not move it
      const PointerTarget t_node = ed.pointer_down(90.0f, 10.0f, false);
      if (!check(t_node == PointerTarget::Node, "pointer_down on node returns Node") ||
          !check(g.scene().is_selected(n0), "n0 selected") ||
          !check_eq(g.scene().primary, n0, "n0 is primary") ||
          !check_not(ed.is_dragging_nodes(), "never starts a drag while read-only"))
        return false;

      ed.pointer_move(200.0f, 120.0f);
      ed.pointer_up(200.0f, 120.0f);
      if (!check_approx(g.node_rect(n0).min_x, 0.0f, "n0 x did not move") ||
          !check_approx(g.node_rect(n0).min_y, 0.0f, "n0 y did not move"))
        return false;

      // Shift-click toggles selection
      (void)ed.pointer_down(390.0f, 10.0f, true);
      if (!check(g.scene().is_selected(n0) && g.scene().is_selected(n1), "shift-click selects both"))
        return false;
      ed.pointer_up(390.0f, 10.0f);

      // Hover updates on pointer_move
      ed.pointer_move(px, py);
      if (!check_eq(ed.hovered_pin(), out1, "hovered_pin updated") ||
          !check_eq(ed.hovered_node(), n1, "hovered_node updated"))
        return false;

      // 4. toggle_group collapses and expands while read-only, recording nothing in History
      if (!check(ed.toggle_group(n0), "toggle_group collapses while read-only") ||
          !check(g.is_group_collapsed(grp), "group collapsed"))
        return false;
      const NodeId proxy = g.group_proxy(grp);
      if (!check_neq(proxy, INVALID_INDEX, "proxy valid") ||
          !check(ed.toggle_group(proxy), "toggle_group expands while read-only") ||
          !check_not(g.is_group_collapsed(grp), "group expanded"))
        return false;

      return check_eq(h.undo_count(), undo_before, "history undo_count untouched") &&
             check_eq(h.redo_count(), redo_before, "history redo_count untouched");
    }

    auto workspace_navigation_works_set_signature_fails() -> bool
    {
      Project p;
      Workspace w(p);
      const PinTypeId t_int = p.types().find("integer");
      Signature sig;
      sig.inputs.push_back({"x", t_int});
      sig.outputs.push_back({"y", t_int});
      const SymbolId fn = p.add_function("Fn", sig).unwrap();
      const GraphId fn_gid = p.function_graph(fn);
      const NodeId call_n = p.add_call(MAIN_GRAPH, fn, 200.0f, 100.0f).unwrap();

      Edit dummy;
      dummy.kind = EditKind::MoveNodes;
      w.history(MAIN_GRAPH)->push(dummy);
      w.history(fn_gid)->push(dummy);

      p.set_read_only(true);

      // Navigation and views work
      w.save_view(GraphView{10.0, 20.0, 1.5f});
      if (!check(w.enter(call_n, 800.0f, 600.0f), "enter() works while read-only") ||
          !check_eq(w.active(), fn_gid, "active is fn_gid") ||
          !check(w.back(), "back() works while read-only") ||
          !check_eq(w.active(), MAIN_GRAPH, "back to MAIN_GRAPH") ||
          !check_approx(w.view(MAIN_GRAPH).zoom, 1.5f, "saved view kept") ||
          !check(w.forward(), "forward() works while read-only") ||
          !check(w.open(MAIN_GRAPH), "open() works while read-only") ||
          !check(w.open_at(fn_gid, p.function_entry(fn), 800.0f, 600.0f), "open_at() works while read-only"))
        return false;

      // set_signature fails with ProjectError::ReadOnly and leaves histories intact
      Signature sig2;
      sig2.inputs.push_back({"a", t_int});
      sig2.inputs.push_back({"b", t_int});
      auto r_sig = w.set_signature(fn, sig2);
      return check(r_sig.is_err() && r_sig.unwrap_err() == ProjectError::ReadOnly,
                   "Workspace::set_signature -> ProjectError::ReadOnly") &&
             check_eq(w.history(MAIN_GRAPH)->undo_count(), 1u, "MAIN_GRAPH history not cleared") &&
             check_eq(w.history(fn_gid)->undo_count(), 1u, "fn_gid history not cleared");
    }

    auto save_identical_and_load_starts_writable() -> bool
    {
      Project p;
      const PinTypeId t_int = p.types().find("integer");
      Signature sig;
      sig.inputs.push_back({"x", t_int});
      const SymbolId fn = p.add_function("Fn", sig).unwrap();
      (void)p.add_call(MAIN_GRAPH, fn, 100.0f, 50.0f).unwrap();
      Graph *mg = p.graph(MAIN_GRAPH);
      const NodeId n0 = mg->instantiate(p.library(), p.library().find("Integer Value"), 10.0f, 20.0f).unwrap();
      (void)mg->set_value(n0, "42");
      (void)p.set_graph_folder(MAIN_GRAPH, "Root");
      (void)p.set_graph_key(MAIN_GRAPH, "k:main");

      Vec<u8> bytes_before;
      p.save(bytes_before);

      p.set_read_only(true);
      Vec<u8> bytes_read_only;
      p.save(bytes_read_only);
      if (!check_bytes_eq(Span<const u8>(bytes_read_only.data(), bytes_read_only.size()),
                          Span<const u8>(bytes_before.data(), bytes_before.size()),
                          "save() while read-only equals save() before"))
        return false;

      auto loaded_res = Project::load(Span<const u8>(bytes_read_only.data(), bytes_read_only.size()), true);
      if (!check(loaded_res.is_ok(), "load() succeeds"))
        return false;
      au::memory::Box<Project> loaded = std::move(loaded_res).unwrap();
      return check_not(loaded->is_read_only(), "loaded project starts writable") &&
             check_not(loaded->graph(MAIN_GRAPH)->is_read_only(), "loaded graph starts writable") &&
             check(loaded->add_graph("Writable").is_ok(), "loaded project accepts edits");
    }

    auto lazy_load_decodes_as_read_only() -> bool
    {
      Project orig;
      const GraphId extra = orig.add_graph("Extra").unwrap();
      Graph *eg = orig.graph(extra);
      const NodeId n0 = eg->instantiate(orig.library(), orig.library().find("Integer Value"), 0.0f, 0.0f).unwrap();
      const NodeId members[] = {n0};
      (void)eg->add_group(Span<const NodeId>(members, 1u), "G").unwrap();

      Vec<u8> bytes;
      orig.save(bytes);

      auto loaded_res = Project::load(Span<const u8>(bytes.data(), bytes.size()), true);
      if (!check(loaded_res.is_ok(), "lazy load succeeds"))
        return false;
      au::memory::Box<Project> loaded = std::move(loaded_res).unwrap();

      if (!check_not(loaded->is_graph_loaded(extra), "extra graph starts pending"))
        return false;

      loaded->set_read_only(true);
      if (!check_not(loaded->is_graph_loaded(extra), "set_read_only does not force decode"))
        return false;

      Graph *decoded = loaded->graph(extra);
      if (!check(decoded != nullptr && loaded->is_graph_loaded(extra), "graph(extra) decodes while read-only") ||
          !check(decoded->is_read_only(), "decoded graph is marked read-only") ||
          !check_eq(decoded->node_count(), 1u, "decoded node present") ||
          !check_eq(decoded->group_count(), 1u, "decoded group present"))
        return false;

      auto r_inst = decoded->instantiate(loaded->library(), loaded->library().find("Integer Value"), 100.0f, 0.0f);
      return check(r_inst.is_err() && r_inst.unwrap_err() == GraphError::ReadOnly,
                   "decoded graph rejects edits with GraphError::ReadOnly") &&
             check(decoded->collapse(0u), "decoded graph group can still collapse while read-only") &&
             check(decoded->expand(0u), "decoded graph group can still expand while read-only");
    }

    auto set_read_only_false_restores_editing() -> bool
    {
      Project p;
      Workspace w(p);
      const PinTypeId t_int = p.types().find("integer");
      Signature sig;
      sig.inputs.push_back({"x", t_int});
      const SymbolId fn = p.add_function("Fn", sig).unwrap();

      Graph &g = *p.graph(MAIN_GRAPH);
      History &h = w.active_history();
      Editor ed(g, h, p.library());
      const NodeId n0 = ed.add_node(p.library().find("Integer Value"), 0.0f, 0.0f);

      p.set_read_only(true);
      if (!check(g.is_read_only(), "graph is read-only") ||
          !check(p.add_graph("Blocked").is_err(), "project edit blocked") ||
          !check_eq(ed.add_node(p.library().find("Integer Value"), 200.0f, 0.0f), INVALID_INDEX,
                    "editor edit blocked"))
        return false;

      p.set_read_only(false);
      if (!check_not(p.is_read_only(), "project writable again") ||
          !check_not(g.is_read_only(), "graph writable again"))
        return false;

      const Vec<u8> lbg_bytes = make_minimal_lbg();
      Signature sig2;
      sig2.inputs.push_back({"x", t_int});
      sig2.outputs.push_back({"r", t_int});

      const NodeId n1 = ed.add_node(p.library().find("Integer Value"), 200.0f, 0.0f);
      return check(p.add_graph("Sub").is_ok(), "add_graph works again") &&
             check(p.import_lbg(Span<const u8>(lbg_bytes.data(), lbg_bytes.size()), "Imp").is_ok(),
                   "import_lbg works again") &&
             check(w.set_signature(fn, sig2).is_ok(), "Workspace::set_signature works again") &&
             check_neq(n1, INVALID_INDEX, "editor.add_node works again") &&
             check(ed.set_value(n0, "123"), "editor.set_value works again") &&
             check(ed.undo(), "editor.undo works again") &&
             check(ed.redo(), "editor.redo works again");
    }
  };

  const test::AutoRegister<ReadOnlyBlock> _registered;
} // namespace
