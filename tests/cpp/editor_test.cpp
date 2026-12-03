// LogicBlocks: The Visual Logic Engine
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
// Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
//
// This source code is licensed under the Apache License, Version 2.0.
// A copy of this license is included in the LICENSE file at the root of this project,
// and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.

#include <auxid/macros.hpp>

import auxid;
import auxid.test;
import logicblocks;

using namespace au;
using namespace lb;

namespace
{
  struct EditorFixture
  {
    TypeRegistry types;
    NodeLibrary library;
    Graph graph;
    History history;
    Editor editor;

    EditorFixture() : graph(types), editor(graph, history, library)
    {
      add_builtin_templates(library, types);
    }
  };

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

  struct EditorBlock final : test::Block
  {
    [[nodiscard]] auto get_name() const -> const char * override
    {
      return "lb::editor";
    }

    auto declare_tests() -> void override
    {
      add_test("pick_priority", [this] { return pick_priority(); });
      add_test("set_zoom_scales_pick", [this] { return set_zoom_scales_pick(); });
      add_test("pointer_down_node_selection", [this] { return pointer_down_node_selection(); });
      add_test("drag_moves_selection_and_undo", [this] { return drag_moves_selection_and_undo(); });
      add_test("click_no_move_records_nothing", [this] { return click_no_move_records_nothing(); });
      add_test("cancel_drag_reverts_nodes", [this] { return cancel_drag_reverts_nodes(); });
      add_test("pointer_down_empty_selection", [this] { return pointer_down_empty_selection(); });
      add_test("edge_selection_excludes_nodes", [this] { return edge_selection_excludes_nodes(); });
      add_test("wire_from_output_connects", [this] { return wire_from_output_connects(); });
      add_test("wire_from_input_swaps_ends", [this] { return wire_from_input_swaps_ends(); });
      add_test("wire_no_snap_incompatible_or_same_node",
               [this] { return wire_no_snap_incompatible_or_same_node(); });
      add_test("wire_replaces_occupied_input", [this] { return wire_replaces_occupied_input(); });
      add_test("cancel_wire_drops_without_recording", [this] { return cancel_wire_drops_without_recording(); });
      add_test("hover_updates_on_move", [this] { return hover_updates_on_move(); });
      add_test("add_node_places_and_wires", [this] { return add_node_places_and_wires(); });
      add_test("connect_records_and_replaces", [this] { return connect_records_and_replaces(); });
      add_test("delete_selection_edge_and_nodes", [this] { return delete_selection_edge_and_nodes(); });
      add_test("set_value_records_and_validates", [this] { return set_value_records_and_validates(); });
      add_test("undo_redo_clears_dead_edge", [this] { return undo_redo_clears_dead_edge(); });
      add_test("bind_switches_graph_and_clears_state",
               [this] { return bind_switches_graph_and_clears_state(); });
    }

    auto pick_priority() -> bool
    {
      EditorFixture f;
      auto r0 = f.graph.instantiate(f.library, f.library.find("Integer Value"), 0.0f, 0.0f);
      auto r1 = f.graph.instantiate(f.library, f.library.find("For Loop"), 600.0f, 0.0f);
      if (!check(r0.is_ok() && r1.is_ok(), "instantiate nodes"))
        return false;
      const NodeId n0 = r0.unwrap();
      const NodeId n1 = r1.unwrap();
      const PinId out0 = f.graph.node_output(n0, 0u);
      const PinId in1 = f.graph.node_input(n1, 1u);

      auto e0_res = f.graph.connect(out0, in1);
      if (!check(e0_res.is_ok(), "connect out0 -> in1"))
        return false;
      const EdgeId e0 = e0_res.unwrap();

      const auto &sc = f.graph.scene();
      const Pick p_pin = f.editor.pick(sc.markers[out0].world_x, sc.markers[out0].world_y);
      if (!check(p_pin.target == PointerTarget::Pin, "pin beats node") ||
          !check_eq(p_pin.pin, out0, "picked pin == out0") ||
          !check_eq(p_pin.node, n0, "pin's node set") ||
          !check_eq(p_pin.edge, INVALID_INDEX, "pin pick edge INVALID_INDEX"))
        return false;

      const Pick p_node = f.editor.pick(600.0f + NODE_WIDTH * 0.5f, 10.0f);
      if (!check(p_node.target == PointerTarget::Node, "node picked in header") ||
          !check_eq(p_node.node, n1, "picked node == n1") ||
          !check_eq(p_node.pin, INVALID_INDEX, "node pick pin INVALID_INDEX") ||
          !check_eq(p_node.edge, INVALID_INDEX, "node pick edge INVALID_INDEX"))
        return false;

      f32 mid_x = 0.0f;
      f32 mid_y = 0.0f;
      if (!check(verified_edge_midpoint(f.graph, e0, mid_x, mid_y), "verified edge midpoint hits via Scene2D"))
        return false;
      const Pick p_edge = f.editor.pick(mid_x, mid_y);
      if (!check(p_edge.target == PointerTarget::Edge, "edge picked at midpoint") ||
          !check_eq(p_edge.edge, e0, "picked edge == e0") ||
          !check_eq(p_edge.node, INVALID_INDEX, "edge pick node INVALID_INDEX") ||
          !check_eq(p_edge.pin, INVALID_INDEX, "edge pick pin INVALID_INDEX"))
        return false;

      const Pick p_empty = f.editor.pick(-500.0f, -500.0f);
      return check(p_empty.target == PointerTarget::Empty, "empty space picked") &&
             check_eq(p_empty.node, INVALID_INDEX, "empty node INVALID_INDEX") &&
             check_eq(p_empty.pin, INVALID_INDEX, "empty pin INVALID_INDEX") &&
             check_eq(p_empty.edge, INVALID_INDEX, "empty edge INVALID_INDEX");
    }

    auto set_zoom_scales_pick() -> bool
    {
      EditorFixture f;
      auto r0 = f.graph.instantiate(f.library, f.library.find("Integer Value"), 0.0f, 0.0f);
      if (!check(r0.is_ok(), "instantiate node"))
        return false;
      const PinId out0 = f.graph.node_output(r0.unwrap(), 0u);
      const f32 mx = f.graph.scene().markers[out0].world_x;
      const f32 my = f.graph.scene().markers[out0].world_y;

      f.editor.set_zoom(2.0f);
      const Pick p_zoom2 = f.editor.pick(mx - 8.0f, my);
      if (!check(p_zoom2.target != PointerTarget::Pin, "at zoom 2, 8 world units (16 px) is not a pin"))
        return false;

      f.editor.set_zoom(0.5f);
      const Pick p_zoom_half = f.editor.pick(mx + 15.0f, my);
      if (!check(p_zoom_half.target == PointerTarget::Pin, "at zoom 0.5, 15 world units (7.5 px) is a pin") ||
          !check_eq(p_zoom_half.pin, out0, "picked out0"))
        return false;

      f.editor.set_zoom(0.0f);
      f.editor.set_zoom(-2.0f);
      const Pick p_ignored = f.editor.pick(mx + 15.0f, my);
      return check(p_ignored.target == PointerTarget::Pin, "zero/negative zoom ignored") &&
             check_eq(p_ignored.pin, out0, "still picks out0");
    }

    auto pointer_down_node_selection() -> bool
    {
      EditorFixture f;
      auto r0 = f.graph.instantiate(f.library, f.library.find("Integer Value"), 0.0f, 0.0f);
      auto r1 = f.graph.instantiate(f.library, f.library.find("Integer Value"), 400.0f, 0.0f);
      if (!check(r0.is_ok() && r1.is_ok(), "instantiate nodes"))
        return false;
      const NodeId n0 = r0.unwrap();
      const NodeId n1 = r1.unwrap();
      const auto &sc = f.graph.scene();

      const PointerTarget t0 = f.editor.pointer_down(90.0f, 10.0f, false);
      if (!check(t0 == PointerTarget::Node, "returns Node") ||
          !check(sc.is_selected(n0), "n0 selected") ||
          !check_eq(static_cast<u32>(sc.selection.size()), 1u, "only n0 selected") ||
          !check_eq(sc.primary, n0, "primary is n0") ||
          !check(f.editor.is_dragging_nodes(), "starts dragging"))
        return false;
      f.editor.pointer_up(90.0f, 10.0f);

      const PointerTarget t1 = f.editor.pointer_down(490.0f, 10.0f, true);
      if (!check(t1 == PointerTarget::Node, "shift-click returns Node") ||
          !check(sc.is_selected(n0) && sc.is_selected(n1), "both n0 and n1 selected") ||
          !check_not(f.editor.is_dragging_nodes(), "shift-click does not drag"))
        return false;

      // Down on already selected node keeps multi-selection and drags.
      const PointerTarget t2 = f.editor.pointer_down(90.0f, 10.0f, false);
      if (!check(t2 == PointerTarget::Node, "down on already selected returns Node") ||
          !check(sc.is_selected(n0) && sc.is_selected(n1), "multi-selection preserved") ||
          !check_eq(static_cast<u32>(sc.selection.size()), 2u, "selection size stays 2") ||
          !check(f.editor.is_dragging_nodes(), "starts dragging multi-selection"))
        return false;
      f.editor.pointer_up(90.0f, 10.0f);

      // Shift-click toggles n0 off.
      (void)f.editor.pointer_down(90.0f, 10.0f, true);
      return check_not(sc.is_selected(n0), "shift toggles n0 off") &&
             check(sc.is_selected(n1), "n1 remains selected") &&
             check_not(f.editor.is_dragging_nodes(), "shift toggle does not drag");
    }

    auto drag_moves_selection_and_undo() -> bool
    {
      EditorFixture f;
      auto r0 = f.graph.instantiate(f.library, f.library.find("Integer Value"), 0.0f, 0.0f);
      auto r1 = f.graph.instantiate(f.library, f.library.find("Integer Value"), 400.0f, 0.0f);
      if (!check(r0.is_ok() && r1.is_ok(), "instantiate nodes"))
        return false;
      const NodeId n0 = r0.unwrap();
      const NodeId n1 = r1.unwrap();

      (void)f.editor.pointer_down(90.0f, 10.0f, false);
      f.editor.pointer_up(90.0f, 10.0f);
      (void)f.editor.pointer_down(490.0f, 10.0f, true);

      (void)f.editor.pointer_down(90.0f, 10.0f, false);
      f.editor.pointer_move(100.0f, 15.0f);
      f.editor.pointer_move(120.0f, 30.0f);
      f.editor.pointer_up(120.0f, 30.0f);

      if (!check_not(f.editor.is_dragging_nodes(), "drag ended on pointer_up") ||
          !check_approx(f.graph.node_rect(n0).min_x, 30.0f, "n0 moved +30 in x") ||
          !check_approx(f.graph.node_rect(n0).min_y, 20.0f, "n0 moved +20 in y") ||
          !check_approx(f.graph.node_rect(n1).min_x, 430.0f, "n1 moved +30 in x") ||
          !check_approx(f.graph.node_rect(n1).min_y, 20.0f, "n1 moved +20 in y"))
        return false;

      const Edit *last = f.history.peek_undo();
      if (!check_eq(f.history.undo_count(), 1u, "exactly one MoveNodes recorded") ||
          !check(last != nullptr && last->kind == EditKind::MoveNodes, "EditKind::MoveNodes") ||
          !check_approx(last->dx, 30.0f, "edit dx == 30") ||
          !check_approx(last->dy, 20.0f, "edit dy == 20"))
        return false;

      return check(f.editor.undo(), "editor undo succeeds") &&
             check_approx(f.graph.node_rect(n0).min_x, 0.0f, "n0 x back to 0") &&
             check_approx(f.graph.node_rect(n0).min_y, 0.0f, "n0 y back to 0") &&
             check_approx(f.graph.node_rect(n1).min_x, 400.0f, "n1 x back to 400") &&
             check_approx(f.graph.node_rect(n1).min_y, 0.0f, "n1 y back to 0");
    }

    auto click_no_move_records_nothing() -> bool
    {
      EditorFixture f;
      auto r0 = f.graph.instantiate(f.library, f.library.find("Integer Value"), 10.0f, 20.0f);
      if (!check(r0.is_ok(), "instantiate node"))
        return false;
      const NodeId n0 = r0.unwrap();

      (void)f.editor.pointer_down(100.0f, 30.0f, false);
      f.editor.pointer_up(100.0f, 30.0f);

      return check_not(f.editor.is_dragging_nodes(), "not dragging after up") &&
             check_eq(f.history.undo_count(), 0u, "zero-delta click records nothing") &&
             check_approx(f.graph.node_rect(n0).min_x, 10.0f, "x unchanged") &&
             check_approx(f.graph.node_rect(n0).min_y, 20.0f, "y unchanged");
    }

    auto cancel_drag_reverts_nodes() -> bool
    {
      EditorFixture f;
      auto r0 = f.graph.instantiate(f.library, f.library.find("Integer Value"), 10.0f, 20.0f);
      if (!check(r0.is_ok(), "instantiate node"))
        return false;
      const NodeId n0 = r0.unwrap();

      (void)f.editor.pointer_down(100.0f, 30.0f, false);
      f.editor.pointer_move(150.0f, 90.0f);
      if (!check(f.editor.is_dragging_nodes(), "dragging active") ||
          !check_approx(f.graph.node_rect(n0).min_x, 60.0f, "moved during drag"))
        return false;

      f.editor.cancel();
      return check_not(f.editor.is_dragging_nodes(), "drag cancelled") &&
             check_approx(f.graph.node_rect(n0).min_x, 10.0f, "x reverted on cancel") &&
             check_approx(f.graph.node_rect(n0).min_y, 20.0f, "y reverted on cancel") &&
             check_eq(f.history.undo_count(), 0u, "cancel records nothing");
    }

    auto pointer_down_empty_selection() -> bool
    {
      EditorFixture f;
      auto r0 = f.graph.instantiate(f.library, f.library.find("Integer Value"), 0.0f, 0.0f);
      auto r1 = f.graph.instantiate(f.library, f.library.find("For Loop"), 600.0f, 0.0f);
      if (!check(r0.is_ok() && r1.is_ok(), "instantiate nodes"))
        return false;
      const NodeId n0 = r0.unwrap();
      auto e0_res = f.graph.connect(f.graph.node_output(n0, 0u), f.graph.node_input(r1.unwrap(), 1u));
      if (!check(e0_res.is_ok(), "connect edge"))
        return false;
      const EdgeId e0 = e0_res.unwrap();

      (void)f.editor.pointer_down(90.0f, 10.0f, false);
      f.editor.pointer_up(90.0f, 10.0f);
      if (!check(f.graph.scene().is_selected(n0), "n0 selected"))
        return false;

      const PointerTarget t_shift = f.editor.pointer_down(-500.0f, -500.0f, true);
      if (!check(t_shift == PointerTarget::Empty, "empty with shift returns Empty") ||
          !check(f.graph.scene().is_selected(n0), "shift preserves node selection"))
        return false;

      const PointerTarget t_clear = f.editor.pointer_down(-500.0f, -500.0f, false);
      if (!check(t_clear == PointerTarget::Empty, "empty without shift returns Empty") ||
          !check(f.graph.scene().selection.empty(), "empty clears node selection"))
        return false;

      f32 mid_x = 0.0f;
      f32 mid_y = 0.0f;
      if (!check(verified_edge_midpoint(f.graph, e0, mid_x, mid_y), "verified edge midpoint"))
        return false;
      (void)f.editor.pointer_down(mid_x, mid_y, false);
      if (!check_eq(f.editor.selected_edge(), e0, "edge selected"))
        return false;

      (void)f.editor.pointer_down(-500.0f, -500.0f, true);
      if (!check_eq(f.editor.selected_edge(), e0, "shift preserves edge selection"))
        return false;

      (void)f.editor.pointer_down(-500.0f, -500.0f, false);
      return check_eq(f.editor.selected_edge(), INVALID_INDEX, "empty without shift clears edge selection");
    }

    auto edge_selection_excludes_nodes() -> bool
    {
      EditorFixture f;
      auto r0 = f.graph.instantiate(f.library, f.library.find("Integer Value"), 0.0f, 0.0f);
      auto r1 = f.graph.instantiate(f.library, f.library.find("For Loop"), 600.0f, 0.0f);
      if (!check(r0.is_ok() && r1.is_ok(), "instantiate nodes"))
        return false;
      const NodeId n0 = r0.unwrap();
      auto e0_res = f.graph.connect(f.graph.node_output(n0, 0u), f.graph.node_input(r1.unwrap(), 1u));
      if (!check(e0_res.is_ok(), "connect edge"))
        return false;
      const EdgeId e0 = e0_res.unwrap();

      (void)f.editor.pointer_down(90.0f, 10.0f, false);
      f.editor.pointer_up(90.0f, 10.0f);
      if (!check(f.graph.scene().is_selected(n0), "n0 selected initially"))
        return false;

      f32 mid_x = 0.0f;
      f32 mid_y = 0.0f;
      if (!check(verified_edge_midpoint(f.graph, e0, mid_x, mid_y), "verified edge midpoint"))
        return false;

      const PointerTarget t_edge = f.editor.pointer_down(mid_x, mid_y, false);
      if (!check(t_edge == PointerTarget::Edge, "returns Edge") ||
          !check_eq(f.editor.selected_edge(), e0, "selected_edge == e0") ||
          !check(f.graph.scene().selection.empty(), "selecting edge clears node selection"))
        return false;

      const PointerTarget t_node = f.editor.pointer_down(90.0f, 10.0f, false);
      return check(t_node == PointerTarget::Node, "returns Node") &&
             check_eq(f.editor.selected_edge(), INVALID_INDEX, "selecting node clears selected_edge") &&
             check(f.graph.scene().is_selected(n0), "n0 selected");
    }

    auto wire_from_output_connects() -> bool
    {
      EditorFixture f;
      auto r0 = f.graph.instantiate(f.library, f.library.find("Integer Value"), 0.0f, 0.0f);
      auto r1 = f.graph.instantiate(f.library, f.library.find("For Loop"), 400.0f, 0.0f);
      if (!check(r0.is_ok() && r1.is_ok(), "instantiate nodes"))
        return false;
      const NodeId n0 = r0.unwrap();
      const NodeId n1 = r1.unwrap();
      const PinId out0 = f.graph.node_output(n0, 0u);
      const PinId in1 = f.graph.node_input(n1, 1u);
      const auto &sc = f.graph.scene();
      const f32 ox = sc.markers[out0].world_x;
      const f32 oy = sc.markers[out0].world_y;
      const f32 ix = sc.markers[in1].world_x;
      const f32 iy = sc.markers[in1].world_y;

      // Pre-select n1 to verify wiring leaves selection unchanged.
      (void)f.editor.pointer_down(490.0f, 10.0f, false);
      f.editor.pointer_up(490.0f, 10.0f);

      const PointerTarget t = f.editor.pointer_down(ox, oy, false);
      if (!check(t == PointerTarget::Pin, "pointer_down on output pin returns Pin") ||
          !check(f.editor.wire().active, "wire active") ||
          !check_eq(f.editor.wire().from, out0, "wire.from == out0") ||
          !check(sc.is_selected(n1) && sc.selection.size() == 1u, "selection unchanged on wire start"))
        return false;

      f.editor.pointer_move(200.0f, 200.0f);
      const WirePreview &w_free = f.editor.wire();
      if (!check_not(w_free.snapped, "not snapped over empty space") ||
          !check_approx(w_free.x0, ox, "x0 at output marker") ||
          !check_approx(w_free.y0, oy, "y0 at output marker") ||
          !check_approx(w_free.x1, 200.0f, "x1 follows pointer") ||
          !check_approx(w_free.y1, 200.0f, "y1 follows pointer") ||
          !check_eq(w_free.rgba, sc.markers[out0].rgba, "rgba matches pin marker"))
        return false;

      const f32 near_x = ix - (WIRE_SNAP_RADIUS_PX * 0.4f);
      f.editor.pointer_move(near_x, iy);
      const WirePreview &w_snap = f.editor.wire();
      if (!check(w_snap.snapped, "snapped within WIRE_SNAP_RADIUS_PX") ||
          !check_eq(w_snap.snap_pin, in1, "snap_pin == in1") ||
          !check_approx(w_snap.x1, ix, "x1 snapped to in1 marker") ||
          !check_approx(w_snap.y1, iy, "y1 snapped to in1 marker"))
        return false;

      f.editor.pointer_up(near_x, iy);
      return check_not(f.editor.wire().active, "wire inactive after up") &&
             check_eq(f.graph.live_edge_count(), 1u, "edge created") &&
             check_eq(f.graph.edge_source(0u), out0, "edge source == out0") &&
             check_eq(f.graph.edge_target(0u), in1, "edge target == in1") &&
             check_eq(f.history.undo_count(), 1u, "history has one edit") &&
             check(f.history.peek_undo() != nullptr && f.history.peek_undo()->kind == EditKind::AddEdge,
                   "edit is AddEdge");
    }

    auto wire_from_input_swaps_ends() -> bool
    {
      EditorFixture f;
      auto r0 = f.graph.instantiate(f.library, f.library.find("Integer Value"), 0.0f, 0.0f);
      auto r1 = f.graph.instantiate(f.library, f.library.find("For Loop"), 400.0f, 0.0f);
      if (!check(r0.is_ok() && r1.is_ok(), "instantiate nodes"))
        return false;
      const PinId out0 = f.graph.node_output(r0.unwrap(), 0u);
      const PinId in1 = f.graph.node_input(r1.unwrap(), 1u);
      const auto &sc = f.graph.scene();
      const f32 ox = sc.markers[out0].world_x;
      const f32 oy = sc.markers[out0].world_y;
      const f32 ix = sc.markers[in1].world_x;
      const f32 iy = sc.markers[in1].world_y;

      const PointerTarget t = f.editor.pointer_down(ix, iy, false);
      if (!check(t == PointerTarget::Pin, "pointer_down on input pin returns Pin") ||
          !check(f.editor.wire().active, "wire active") ||
          !check_eq(f.editor.wire().from, in1, "wire.from == in1"))
        return false;

      f.editor.pointer_move(250.0f, 150.0f);
      const WirePreview &w_free = f.editor.wire();
      if (!check_not(w_free.snapped, "not snapped") ||
          !check_approx(w_free.x0, 250.0f, "free end is (x0, y0) x") ||
          !check_approx(w_free.y0, 150.0f, "free end is (x0, y0) y") ||
          !check_approx(w_free.x1, ix, "input marker is (x1, y1) x") ||
          !check_approx(w_free.y1, iy, "input marker is (x1, y1) y"))
        return false;

      f.editor.pointer_move(ox + 10.0f, oy);
      if (!check(f.editor.wire().snapped, "snaps to compatible output") ||
          !check_eq(f.editor.wire().snap_pin, out0, "snap_pin == out0") ||
          !check_approx(f.editor.wire().x0, ox, "snapped x0 at out0") ||
          !check_approx(f.editor.wire().y0, oy, "snapped y0 at out0"))
        return false;

      f.editor.pointer_up(ox + 10.0f, oy);
      return check_eq(f.graph.live_edge_count(), 1u, "edge created") &&
             check_eq(f.graph.edge_source(0u), out0, "edge source == out0") &&
             check_eq(f.graph.edge_target(0u), in1, "edge target == in1");
    }

    auto wire_no_snap_incompatible_or_same_node() -> bool
    {
      EditorFixture f;
      auto r_bool = f.graph.instantiate(f.library, f.library.find("Boolean Value"), 0.0f, 0.0f);
      auto r_for = f.graph.instantiate(f.library, f.library.find("For Loop"), 400.0f, 0.0f);
      if (!check(r_bool.is_ok() && r_for.is_ok(), "instantiate nodes"))
        return false;
      const NodeId n_for = r_for.unwrap();
      const PinId bool_out = f.graph.node_output(r_bool.unwrap(), 0u);
      const PinId for_in_int = f.graph.node_input(n_for, 1u);
      const PinId for_out_int = f.graph.node_output(n_for, 1u);
      const auto &sc = f.graph.scene();

      // Drag from For Loop integer output to For Loop integer input (same node) -> no snap.
      (void)f.editor.pointer_down(sc.markers[for_out_int].world_x, sc.markers[for_out_int].world_y, false);
      f.editor.pointer_move(sc.markers[for_in_int].world_x, sc.markers[for_in_int].world_y);
      if (!check_not(f.editor.wire().snapped, "does not snap to pin on same node"))
        return false;

      // Move to Boolean output (incompatible & same direction) -> no snap; release over empty.
      f.editor.pointer_move(sc.markers[bool_out].world_x, sc.markers[bool_out].world_y);
      if (!check_not(f.editor.wire().snapped, "does not snap to incompatible/same-dir pin"))
        return false;

      f.editor.pointer_up(200.0f, 200.0f);
      if (!check_not(f.editor.wire().active, "wire ended") ||
          !check_eq(f.graph.live_edge_count(), 0u, "no edge created") ||
          !check_eq(f.history.undo_count(), 0u, "nothing recorded"))
        return false;

      // Drag from Boolean output to For Loop integer input (incompatible types) -> no snap.
      (void)f.editor.pointer_down(sc.markers[bool_out].world_x, sc.markers[bool_out].world_y, false);
      f.editor.pointer_move(sc.markers[for_in_int].world_x, sc.markers[for_in_int].world_y);
      const bool snapped_incompat = f.editor.wire().snapped;
      f.editor.pointer_up(sc.markers[for_in_int].world_x, sc.markers[for_in_int].world_y);
      return check_not(snapped_incompat, "does not snap to incompatible type") &&
             check_eq(f.graph.live_edge_count(), 0u, "still no edge created") &&
             check_eq(f.history.undo_count(), 0u, "still nothing recorded");
    }

    auto wire_replaces_occupied_input() -> bool
    {
      EditorFixture f;
      auto r0 = f.graph.instantiate(f.library, f.library.find("Integer Value"), 0.0f, 0.0f);
      auto r1 = f.graph.instantiate(f.library, f.library.find("Integer Value"), 0.0f, 400.0f);
      auto r2 = f.graph.instantiate(f.library, f.library.find("For Loop"), 400.0f, 0.0f);
      if (!check(r0.is_ok() && r1.is_ok() && r2.is_ok(), "instantiate nodes"))
        return false;
      const PinId out0 = f.graph.node_output(r0.unwrap(), 0u);
      const PinId out1 = f.graph.node_output(r1.unwrap(), 0u);
      const PinId in1 = f.graph.node_input(r2.unwrap(), 1u);

      auto old_res = f.graph.connect(out0, in1);
      if (!check(old_res.is_ok(), "connect initial edge"))
        return false;
      const EdgeId e_old = old_res.unwrap();

      const auto &sc = f.graph.scene();
      (void)f.editor.pointer_down(sc.markers[out1].world_x, sc.markers[out1].world_y, false);
      f.editor.pointer_move(sc.markers[in1].world_x, sc.markers[in1].world_y);
      if (!check(f.editor.wire().snapped, "snaps to occupied data input"))
        return false;
      f.editor.pointer_up(sc.markers[in1].world_x, sc.markers[in1].world_y);

      const Edit *edit = f.history.peek_undo();
      if (!check_not(f.graph.is_edge_live(e_old), "old edge removed") ||
          !check_eq(f.graph.live_edge_count(), 1u, "new edge live") ||
          !check_eq(f.history.undo_count(), 1u, "1 edit recorded") ||
          !check(edit != nullptr && edit->kind == EditKind::AddEdge, "AddEdge recorded") ||
          !check_eq(edit->replaced, e_old, "replaced == e_old") ||
          !check(f.graph.is_edge_live(edit->edges[0]), "new edge is live"))
        return false;

      // undo() pops the edit, so keep the id rather than the pointer.
      const EdgeId e_new = edit->edges[0];
      return check(f.editor.undo(), "undo restores replaced edge") &&
             check(f.graph.is_edge_live(e_old), "e_old live again") &&
             check_not(f.graph.is_edge_live(e_new), "new edge removed");
    }

    auto cancel_wire_drops_without_recording() -> bool
    {
      EditorFixture f;
      auto r0 = f.graph.instantiate(f.library, f.library.find("Integer Value"), 0.0f, 0.0f);
      auto r1 = f.graph.instantiate(f.library, f.library.find("For Loop"), 400.0f, 0.0f);
      if (!check(r0.is_ok() && r1.is_ok(), "instantiate nodes"))
        return false;
      const PinId out0 = f.graph.node_output(r0.unwrap(), 0u);
      const PinId in1 = f.graph.node_input(r1.unwrap(), 1u);
      const auto &sc = f.graph.scene();

      (void)f.editor.pointer_down(sc.markers[out0].world_x, sc.markers[out0].world_y, false);
      f.editor.pointer_move(sc.markers[in1].world_x, sc.markers[in1].world_y);
      f.editor.cancel();

      return check_not(f.editor.wire().active, "wire inactive after cancel") &&
             check_not(f.editor.wire().snapped, "wire not snapped after cancel") &&
             check_eq(f.graph.live_edge_count(), 0u, "no edge created") &&
             check_eq(f.history.undo_count(), 0u, "cancel records nothing");
    }

    auto hover_updates_on_move() -> bool
    {
      EditorFixture f;
      auto r0 = f.graph.instantiate(f.library, f.library.find("Integer Value"), 0.0f, 0.0f);
      if (!check(r0.is_ok(), "instantiate node"))
        return false;
      const NodeId n0 = r0.unwrap();
      const PinId out0 = f.graph.node_output(n0, 0u);
      const auto &sc = f.graph.scene();

      f.editor.pointer_move(sc.markers[out0].world_x, sc.markers[out0].world_y);
      if (!check_eq(f.editor.hovered_pin(), out0, "hovered_pin == out0") ||
          !check_eq(f.editor.hovered_node(), n0, "hovered_node == n0 over pin"))
        return false;

      f.editor.pointer_move(90.0f, 10.0f);
      if (!check_eq(f.editor.hovered_pin(), INVALID_INDEX, "hovered_pin cleared over node") ||
          !check_eq(f.editor.hovered_node(), n0, "hovered_node == n0"))
        return false;

      f.editor.pointer_move(-500.0f, -500.0f);
      return check_eq(f.editor.hovered_pin(), INVALID_INDEX, "hovered_pin INVALID_INDEX over empty") &&
             check_eq(f.editor.hovered_node(), INVALID_INDEX, "hovered_node INVALID_INDEX over empty");
    }

    auto add_node_places_and_wires() -> bool
    {
      EditorFixture f;
      const TemplateId int_tmpl = f.library.find("Integer Value");
      const TemplateId for_tmpl = f.library.find("For Loop");

      const NodeId n0 = f.editor.add_node(int_tmpl, 10.0f, 20.0f);
      if (!check_neq(n0, INVALID_INDEX, "add_node n0 succeeds") ||
          !check_approx(f.graph.node_rect(n0).min_x, 10.0f, "n0 at x 10") ||
          !check_approx(f.graph.node_rect(n0).min_y, 20.0f, "n0 at y 20") ||
          !check_eq(f.history.undo_count(), 1u, "recorded AddNodes for n0"))
        return false;

      const NodeId n1 = f.editor.add_node(for_tmpl, 400.0f, 20.0f, n0);
      if (!check_neq(n1, INVALID_INDEX, "add_node n1 with wire_from succeeds") ||
          !check_approx(f.graph.node_rect(n1).min_x, 400.0f, "n1 at x 400") ||
          !check_approx(f.graph.node_rect(n1).min_y, 20.0f, "n1 at y 20") ||
          !check_eq(f.graph.live_edge_count(), 1u, "auto-wired 1 edge"))
        return false;

      const PinId expected_src = f.graph.node_output(n0, 0u);
      const PinId expected_dst = f.graph.node_input(n1, 1u); // First Index (row 0 is exec)
      const Edit *e = f.history.peek_undo();
      if (!check_eq(f.history.undo_count(), 2u, "recorded AddNodes for n1") ||
          !check(e != nullptr && e->kind == EditKind::AddNodes, "EditKind::AddNodes") ||
          !check_eq(static_cast<u32>(e->edges.size()), 1u, "edit lists 1 auto-wired edge") ||
          !check_eq(f.graph.edge_source(e->edges[0]), expected_src, "wired from Integer Value out 0") ||
          !check_eq(f.graph.edge_target(e->edges[0]), expected_dst, "wired to For Loop First Index (row 1)"))
        return false;

      if (!check(f.editor.undo(), "undo add_node") ||
          !check_not(f.graph.is_node_live(n1), "n1 removed on undo") ||
          !check_eq(f.graph.live_edge_count(), 0u, "edge removed on undo"))
        return false;

      if (!check(f.editor.redo(), "redo add_node") ||
          !check(f.graph.is_node_live(n1), "n1 restored on redo") ||
          !check_eq(f.graph.live_edge_count(), 1u, "edge restored on redo"))
        return false;

      const NodeId bad = f.editor.add_node(INVALID_TEMPLATE, 0.0f, 0.0f);
      return check_eq(bad, INVALID_INDEX, "invalid template returns INVALID_INDEX") &&
             check_eq(f.history.undo_count(), 2u, "invalid template records nothing");
    }

    auto connect_records_and_replaces() -> bool
    {
      EditorFixture f;
      auto r0 = f.graph.instantiate(f.library, f.library.find("Integer Value"), 0.0f, 0.0f);
      auto r1 = f.graph.instantiate(f.library, f.library.find("Integer Value"), 0.0f, 400.0f);
      auto r2 = f.graph.instantiate(f.library, f.library.find("For Loop"), 400.0f, 0.0f);
      if (!check(r0.is_ok() && r1.is_ok() && r2.is_ok(), "instantiate nodes"))
        return false;

      const PinId out0 = f.graph.node_output(r0.unwrap(), 0u);
      const PinId out1 = f.graph.node_output(r1.unwrap(), 0u);
      const PinId in1 = f.graph.node_input(r2.unwrap(), 1u);

      auto fail_res = f.editor.connect(out0, out1);
      if (!check(fail_res.is_err() && fail_res.unwrap_err() == GraphError::SameDirection,
                 "SameDirection fails") ||
          !check_eq(f.history.undo_count(), 0u, "failure records nothing"))
        return false;

      auto res0 = f.editor.connect(out0, in1);
      if (!check(res0.is_ok(), "first connect succeeds") ||
          !check_eq(f.history.undo_count(), 1u, "records AddEdge") ||
          !check(f.history.peek_undo() != nullptr && f.history.peek_undo()->kind == EditKind::AddEdge,
                 "EditKind::AddEdge") ||
          !check_eq(f.history.peek_undo()->replaced, INVALID_INDEX, "no replaced edge"))
        return false;
      const EdgeId e0 = res0.unwrap();

      auto res1 = f.editor.connect(out1, in1);
      return check(res1.is_ok(), "replacing connect succeeds") &&
             check_not(f.graph.is_edge_live(e0), "e0 replaced") &&
             check(f.graph.is_edge_live(res1.unwrap()), "new edge live") &&
             check_eq(f.history.undo_count(), 2u, "records second AddEdge") &&
             check_eq(f.history.peek_undo()->replaced, e0, "replaced == e0");
    }

    auto delete_selection_edge_and_nodes() -> bool
    {
      EditorFixture f;
      auto r0 = f.graph.instantiate(f.library, f.library.find("Integer Value"), 0.0f, 0.0f);
      auto r1 = f.graph.instantiate(f.library, f.library.find("For Loop"), 600.0f, 0.0f);
      auto r2 = f.graph.instantiate(f.library, f.library.find("For Loop"), 600.0f, 400.0f);
      if (!check(r0.is_ok() && r1.is_ok() && r2.is_ok(), "instantiate nodes"))
        return false;
      const NodeId n0 = r0.unwrap();
      const PinId out0 = f.graph.node_output(n0, 0u);
      auto e0_res = f.graph.connect(out0, f.graph.node_input(r1.unwrap(), 1u));
      auto e1_res = f.graph.connect(out0, f.graph.node_input(r2.unwrap(), 1u));
      if (!check(e0_res.is_ok() && e1_res.is_ok(), "connect two edges"))
        return false;
      const EdgeId e0 = e0_res.unwrap();
      const EdgeId e1 = e1_res.unwrap();

      if (!check_not(f.editor.delete_selection(), "delete_selection false when nothing selected") ||
          !check_eq(f.history.undo_count(), 0u, "nothing recorded"))
        return false;

      f32 mid_x = 0.0f;
      f32 mid_y = 0.0f;
      if (!check(verified_edge_midpoint(f.graph, e0, mid_x, mid_y), "verified edge midpoint"))
        return false;
      (void)f.editor.pointer_down(mid_x, mid_y, false);
      if (!check(f.editor.delete_selection(), "delete selected edge succeeds") ||
          !check_eq(f.editor.selected_edge(), INVALID_INDEX, "selected_edge cleared") ||
          !check_not(f.graph.is_edge_live(e0), "e0 removed") ||
          !check(f.graph.is_edge_live(e1), "e1 untouched") ||
          !check_eq(f.history.undo_count(), 1u, "recorded RemoveEdges") ||
          !check(f.history.peek_undo() != nullptr && f.history.peek_undo()->kind == EditKind::RemoveEdges,
                 "EditKind::RemoveEdges"))
        return false;

      if (!check(f.editor.undo(), "undo edge deletion") ||
          !check(f.graph.is_edge_live(e0), "e0 restored"))
        return false;

      (void)f.editor.pointer_down(90.0f, 10.0f, false);
      f.editor.pointer_up(90.0f, 10.0f);
      if (!check(f.editor.delete_selection(), "delete selected node succeeds") ||
          !check_not(f.graph.is_node_live(n0), "n0 removed") ||
          !check_not(f.graph.is_edge_live(e0), "e0 hidden") ||
          !check_not(f.graph.is_edge_live(e1), "e1 hidden") ||
          !check(f.history.peek_undo() != nullptr && f.history.peek_undo()->kind == EditKind::RemoveNodes,
                 "EditKind::RemoveNodes"))
        return false;

      return check(f.editor.undo(), "undo node deletion") &&
             check(f.graph.is_node_live(n0), "n0 restored") &&
             check(f.graph.is_edge_live(e0), "e0 restored") &&
             check(f.graph.is_edge_live(e1), "e1 restored");
    }

    auto set_value_records_and_validates() -> bool
    {
      EditorFixture f;
      auto r_int = f.graph.instantiate(f.library, f.library.find("Integer Value"), 0.0f, 0.0f);
      auto r_if = f.graph.instantiate(f.library, f.library.find("If-Else"), 400.0f, 0.0f);
      if (!check(r_int.is_ok() && r_if.is_ok(), "instantiate nodes"))
        return false;
      const NodeId n_int = r_int.unwrap();
      const NodeId n_if = r_if.unwrap();

      if (!check_not(f.editor.set_value(n_int, "0"), "same text returns false") ||
          !check_not(f.editor.set_value(n_if, "1"), "node without value returns false") ||
          !check_not(f.editor.set_value(INVALID_INDEX, "1"), "invalid node returns false") ||
          !check_eq(f.history.undo_count(), 0u, "failures record nothing"))
        return false;

      if (!check(f.editor.set_value(n_int, "42"), "valid set_value returns true") ||
          !check_eq(f.graph.node_value(n_int), "42", "value updated to 42") ||
          !check_eq(f.history.undo_count(), 1u, "recorded SetValue") ||
          !check(f.history.peek_undo() != nullptr && f.history.peek_undo()->kind == EditKind::SetValue,
                 "EditKind::SetValue") ||
          !check_eq(f.history.peek_undo()->before, "0", "before == 0") ||
          !check_eq(f.history.peek_undo()->after, "42", "after == 42"))
        return false;

      return check(f.editor.set_value(n_int, "abc"), "invalid text returns true (recorded)") &&
             check_eq(f.graph.node_value(n_int), "abc", "invalid text stored") &&
             check(f.graph.node_has_error(n_int), "invalid text flagged") &&
             check_eq(f.history.undo_count(), 2u, "invalid text recorded") &&
             check(f.history.peek_undo() != nullptr && f.history.peek_undo()->kind == EditKind::SetValue,
                   "recorded SetValue for invalid text") &&
             check_eq(f.history.peek_undo()->after, "abc", "after == abc");
    }

    auto undo_redo_clears_dead_edge() -> bool
    {
      EditorFixture f;
      auto r0 = f.graph.instantiate(f.library, f.library.find("Integer Value"), 0.0f, 0.0f);
      auto r1 = f.graph.instantiate(f.library, f.library.find("For Loop"), 600.0f, 0.0f);
      if (!check(r0.is_ok() && r1.is_ok(), "instantiate nodes"))
        return false;
      auto e_res = f.editor.connect(f.graph.node_output(r0.unwrap(), 0u), f.graph.node_input(r1.unwrap(), 1u));
      if (!check(e_res.is_ok(), "connect via editor"))
        return false;
      const EdgeId e0 = e_res.unwrap();

      f32 mid_x = 0.0f;
      f32 mid_y = 0.0f;
      if (!check(verified_edge_midpoint(f.graph, e0, mid_x, mid_y), "verified edge midpoint"))
        return false;

      (void)f.editor.pointer_down(mid_x, mid_y, false);
      if (!check_eq(f.editor.selected_edge(), e0, "e0 selected") ||
          !check(f.editor.undo(), "undo AddEdge") ||
          !check_eq(f.editor.selected_edge(), INVALID_INDEX, "undo clears dead selected_edge"))
        return false;

      // Redo brings e0 back; delete it, undo to bring it back, select it, then redo deletion -> cleared.
      if (!check(f.editor.redo(), "redo AddEdge") ||
          !check(f.graph.is_edge_live(e0), "e0 live again"))
        return false;
      (void)f.editor.pointer_down(mid_x, mid_y, false);
      if (!check(f.editor.delete_selection(), "delete e0") ||
          !check(f.editor.undo(), "undo delete e0"))
        return false;
      (void)f.editor.pointer_down(mid_x, mid_y, false);
      return check_eq(f.editor.selected_edge(), e0, "e0 re-selected") &&
             check(f.editor.redo(), "redo delete e0") &&
             check_eq(f.editor.selected_edge(), INVALID_INDEX, "redo clears dead selected_edge");
    }

    auto bind_switches_graph_and_clears_state() -> bool
    {
      EditorFixture f;
      auto r0 = f.graph.instantiate(f.library, f.library.find("Integer Value"), 0.0f, 0.0f);
      auto r1 = f.graph.instantiate(f.library, f.library.find("For Loop"), 600.0f, 0.0f);
      if (!check(r0.is_ok() && r1.is_ok(), "instantiate nodes"))
        return false;
      const PinId out0 = f.graph.node_output(r0.unwrap(), 0u);
      auto e_res = f.graph.connect(out0, f.graph.node_input(r1.unwrap(), 1u));
      if (!check(e_res.is_ok(), "connect e0"))
        return false;

      f32 mid_x = 0.0f;
      f32 mid_y = 0.0f;
      if (!check(verified_edge_midpoint(f.graph, e_res.unwrap(), mid_x, mid_y), "verified edge midpoint"))
        return false;
      (void)f.editor.pointer_down(mid_x, mid_y, false);
      f.editor.pointer_move(f.graph.scene().markers[out0].world_x, f.graph.scene().markers[out0].world_y);
      if (!check_eq(f.editor.selected_edge(), e_res.unwrap(), "selected_edge set before bind") ||
          !check_eq(f.editor.hovered_pin(), out0, "hovered_pin set before bind"))
        return false;

      Graph g2(f.types);
      History h2;
      f.editor.bind(g2, h2);

      if (!check_eq(&f.editor.graph(), &g2, "graph() points to g2") ||
          !check_eq(&f.editor.history(), &h2, "history() points to h2") ||
          !check_eq(f.editor.selected_edge(), INVALID_INDEX, "selected_edge cleared on bind") ||
          !check_eq(f.editor.hovered_pin(), INVALID_INDEX, "hovered_pin cleared on bind") ||
          !check_eq(f.editor.hovered_node(), INVALID_INDEX, "hovered_node cleared on bind"))
        return false;

      const NodeId n_g2 = f.editor.add_node(f.library.find("Integer Value"), 0.0f, 0.0f);
      return check_neq(n_g2, INVALID_INDEX, "add_node on g2 succeeds") &&
             check_eq(g2.live_node_count(), 1u, "g2 has 1 node") &&
             check_eq(f.graph.live_node_count(), 2u, "g1 unchanged") &&
             check_eq(h2.undo_count(), 1u, "h2 recorded edit") &&
             check_eq(f.history.undo_count(), 0u, "h1 unchanged");
    }
  };

  const test::AutoRegister<EditorBlock> _registered;
} // namespace
