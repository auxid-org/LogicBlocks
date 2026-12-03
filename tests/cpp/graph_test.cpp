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
  struct GraphFixture
  {
    TypeRegistry types;
    NodeLibrary library;
    Graph graph;

    GraphFixture() : graph(types)
    {
      add_builtin_templates(library, types);
    }
  };

  struct GraphBlock final : test::Block
  {
    [[nodiscard]] auto get_name() const -> const char * override
    {
      return "lb::graph";
    }

    auto declare_tests() -> void override
    {
      add_test("instantiate_for_loop", [this] { return instantiate_for_loop(); });
      add_test("instantiate_invalid_template", [this] { return instantiate_invalid_template(); });
      add_test("add_node_errors", [this] { return add_node_errors(); });
      add_test("add_node_interleaved_pins", [this] { return add_node_interleaved_pins(); });
      add_test("layout_card_and_markers", [this] { return layout_card_and_markers(); });
      add_test("connect_both_orders_and_visuals", [this] { return connect_both_orders_and_visuals(); });
      add_test("connect_exec_fan_in_out", [this] { return connect_exec_fan_in_out(); });
      add_test("connect_errors_and_can_connect", [this] { return connect_errors_and_can_connect(); });
      add_test("move_node_updates_geometry", [this] { return move_node_updates_geometry(); });
      add_test("remove_and_restore", [this] { return remove_and_restore(); });
      add_test("set_value_and_errors", [this] { return set_value_and_errors(); });
      add_test("counts_include_removed", [this] { return counts_include_removed(); });
      add_test("invalid_ids_defaults", [this] { return invalid_ids_defaults(); });
      add_test("pin_edges_empty_and_appends", [this] { return pin_edges_empty_and_appends(); });
      add_test("pin_edges_order_and_removed", [this] { return pin_edges_order_and_removed(); });
      add_test("can_connect_replacing_occupied", [this] { return can_connect_replacing_occupied(); });
      add_test("can_connect_replacing_errors", [this] { return can_connect_replacing_errors(); });
      add_test("node_kind_and_symbol", [this] { return node_kind_and_symbol(); });
      add_test("set_node_title", [this] { return set_node_title(); });
    }

    auto instantiate_for_loop() -> bool
    {
      GraphFixture f;
      const TemplateId tid = f.library.find("For Loop");
      if (!check_neq(tid, INVALID_TEMPLATE, "For Loop template exists"))
        return false;

      auto res = f.graph.instantiate(f.library, tid, 100.0f, 200.0f);
      if (!check(res.is_ok(), "instantiate For Loop succeeds"))
        return false;
      const NodeId n = res.unwrap();
      const PinTypeId t_int = f.types.find("integer");

      if (!check_eq(f.graph.node_count(), 1u, "node_count == 1") ||
          !check_eq(f.graph.live_node_count(), 1u, "live_node_count == 1") ||
          !check_eq(f.graph.pin_count(), 7u, "pin_count == 7") ||
          !check(f.graph.is_node_live(n), "node is live") ||
          !check_eq(f.graph.node_title(n), "For Loop", "title is For Loop") ||
          !check_eq(f.graph.node_template(n), tid, "template id recorded") ||
          !check(f.graph.node_value_type(n) == ValueType::None, "value_type is None") ||
          !check_eq(f.graph.node_value(n), "", "value is empty") ||
          !check_not(f.graph.node_has_error(n), "no error") ||
          !check_eq(f.graph.node_pin_count(n), 7u, "7 pins on node"))
        return false;

      const PinId p0 = f.graph.node_pin(n, 0u);
      const PinId p1 = f.graph.node_pin(n, 1u);
      const PinId p2 = f.graph.node_pin(n, 2u);
      const PinId p3 = f.graph.node_pin(n, 3u);
      const PinId p4 = f.graph.node_pin(n, 4u);
      const PinId p5 = f.graph.node_pin(n, 5u);
      const PinId p6 = f.graph.node_pin(n, 6u);

      return check_eq(f.graph.node_input(n, 0u), p0, "input 0") &&
             check_eq(f.graph.node_input(n, 1u), p1, "input 1") &&
             check_eq(f.graph.node_input(n, 2u), p2, "input 2") &&
             check_eq(f.graph.node_input(n, 3u), p3, "input 3") &&
             check_eq(f.graph.node_input(n, 4u), INVALID_INDEX, "input 4 out of range") &&
             check_eq(f.graph.node_output(n, 0u), p4, "output 0") &&
             check_eq(f.graph.node_output(n, 1u), p5, "output 1") &&
             check_eq(f.graph.node_output(n, 2u), p6, "output 2") &&
             check_eq(f.graph.node_output(n, 3u), INVALID_INDEX, "output 3 out of range") &&
             check_eq(f.graph.node_pin(n, 7u), INVALID_INDEX, "pin 7 out of range") &&
             check_eq(f.graph.pin_node(p0), n, "pin 0 node") &&
             check_eq(f.graph.pin_name(p0), "", "pin 0 name") &&
             check_eq(f.graph.pin_type(p0), EXEC_TYPE, "pin 0 type") &&
             check(f.graph.pin_direction(p0) == PinDirection::Input, "pin 0 dir") &&
             check_eq(f.graph.pin_row(p0), 0u, "pin 0 row") &&
             check_eq(f.graph.pin_name(p1), "First Index", "pin 1 name") &&
             check_eq(f.graph.pin_type(p1), t_int, "pin 1 type") &&
             check_eq(f.graph.pin_row(p1), 1u, "pin 1 row") &&
             check_eq(f.graph.pin_name(p4), "Loop Body", "pin 4 name") &&
             check_eq(f.graph.pin_type(p4), EXEC_TYPE, "pin 4 type") &&
             check(f.graph.pin_direction(p4) == PinDirection::Output, "pin 4 dir") &&
             check_eq(f.graph.pin_row(p4), 0u, "pin 4 row") &&
             check_eq(f.graph.pin_name(p5), "Index", "pin 5 name") &&
             check_eq(f.graph.pin_type(p5), t_int, "pin 5 type") &&
             check_eq(f.graph.pin_row(p5), 1u, "pin 5 row") &&
             check_eq(f.graph.pin_name(p6), "Completed", "pin 6 name") &&
             check_eq(f.graph.pin_row(p6), 2u, "pin 6 row");
    }

    auto instantiate_invalid_template() -> bool
    {
      GraphFixture f;
      auto r1 = f.graph.instantiate(f.library, INVALID_TEMPLATE, 0.0f, 0.0f);
      auto r2 = f.graph.instantiate(f.library, 999u, 0.0f, 0.0f);
      return check(r1.is_err() && r1.unwrap_err() == GraphError::InvalidTemplate, "INVALID_TEMPLATE fails") &&
             check(r2.is_err() && r2.unwrap_err() == GraphError::InvalidTemplate, "unknown TemplateId fails") &&
             check_eq(f.graph.node_count(), 0u, "no node created");
    }

    auto add_node_errors() -> bool
    {
      GraphFixture f;
      const PinSpec bad_pin[] = {{"Bad", INVALID_PIN_TYPE, PinDirection::Input}};
      NodeDesc bad_desc;
      bad_desc.title = "Bad";
      bad_desc.pins = bad_pin;
      auto r_invalid = f.graph.add_node(bad_desc);
      if (!check(r_invalid.is_err() && r_invalid.unwrap_err() == GraphError::InvalidPinType,
                 "INVALID_PIN_TYPE rejected"))
        return false;

      const PinSpec oob_pin[] = {{"OOB", 999u, PinDirection::Output}};
      bad_desc.pins = oob_pin;
      auto r_oob = f.graph.add_node(bad_desc);
      if (!check(r_oob.is_err() && r_oob.unwrap_err() == GraphError::InvalidPinType, "unregistered type rejected"))
        return false;

      Vec<PinSpec> too_many;
      for (u32 i = 0; i < MAX_PINS_PER_SIDE + 1u; ++i)
        too_many.push_back({"In", ANY_TYPE, PinDirection::Input});
      NodeDesc many_desc;
      many_desc.title = "TooMany";
      many_desc.pins = Span<const PinSpec>(too_many.data(), too_many.size());
      auto r_many_in = f.graph.add_node(many_desc);
      if (!check(r_many_in.is_err() && r_many_in.unwrap_err() == GraphError::TooManyPins,
                 "MAX_PINS_PER_SIDE + 1 inputs rejected"))
        return false;

      too_many[0].type = INVALID_PIN_TYPE;
      auto r_both = f.graph.add_node(many_desc);
      if (!check(r_both.is_err() && r_both.unwrap_err() == GraphError::InvalidPinType,
                 "InvalidPinType reported before TooManyPins"))
        return false;

      Vec<PinSpec> max_both;
      for (u32 i = 0; i < MAX_PINS_PER_SIDE; ++i)
      {
        max_both.push_back({"In", ANY_TYPE, PinDirection::Input});
        max_both.push_back({"Out", ANY_TYPE, PinDirection::Output});
      }
      many_desc.pins = Span<const PinSpec>(max_both.data(), max_both.size());
      auto r_ok = f.graph.add_node(many_desc);
      return check(r_ok.is_ok(), "MAX_PINS_PER_SIDE on both sides accepted") &&
             check_eq(f.graph.node_count(), 1u, "only valid node added");
    }

    auto add_node_interleaved_pins() -> bool
    {
      GraphFixture f;
      const PinTypeId t_int = f.types.find("integer");
      const PinSpec pins[] = {
          {"Out0", EXEC_TYPE, PinDirection::Output},
          {"In0", EXEC_TYPE, PinDirection::Input},
          {"Out1", t_int, PinDirection::Output},
          {"In1", t_int, PinDirection::Input},
          {"In2", t_int, PinDirection::Input},
      };
      NodeDesc desc;
      desc.title = "Interleaved";
      desc.pins = pins;

      auto res = f.graph.add_node(desc);
      if (!check(res.is_ok(), "add_node with interleaved pins succeeds"))
        return false;
      const NodeId n = res.unwrap();
      const PinId p0 = f.graph.node_pin(n, 0u);
      const PinId p1 = f.graph.node_pin(n, 1u);
      const PinId p2 = f.graph.node_pin(n, 2u);
      const PinId p3 = f.graph.node_pin(n, 3u);
      const PinId p4 = f.graph.node_pin(n, 4u);

      return check_eq(f.graph.pin_row(p0), 0u, "Out0 row 0") &&
             check_eq(f.graph.pin_row(p1), 0u, "In0 row 0") &&
             check_eq(f.graph.pin_row(p2), 1u, "Out1 row 1") &&
             check_eq(f.graph.pin_row(p3), 1u, "In1 row 1") &&
             check_eq(f.graph.pin_row(p4), 2u, "In2 row 2") &&
             check_eq(f.graph.node_output(n, 0u), p0, "node_output 0 == p0") &&
             check_eq(f.graph.node_output(n, 1u), p2, "node_output 1 == p2") &&
             check_eq(f.graph.node_input(n, 0u), p1, "node_input 0 == p1") &&
             check_eq(f.graph.node_input(n, 1u), p3, "node_input 1 == p3") &&
             check_eq(f.graph.node_input(n, 2u), p4, "node_input 2 == p4");
    }

    auto layout_card_and_markers() -> bool
    {
      GraphFixture f;
      auto r_for = f.graph.instantiate(f.library, f.library.find("For Loop"), 10.0f, 20.0f);
      auto r_val = f.graph.instantiate(f.library, f.library.find("Integer Value"), 300.0f, 40.0f);
      if (!check(r_for.is_ok() && r_val.is_ok(), "instantiate nodes"))
        return false;

      const NodeId n_for = r_for.unwrap();
      const NodeId n_val = r_val.unwrap();
      const auto &sc = f.graph.scene();
      if (!check_eq(sc.card_count(), 2u, "2 cards in Scene2D"))
        return false;

      const f32 expected_h_for = compute_node_height(4u, 3u, false);
      const Aabb2D rect_for = f.graph.node_rect(n_for);
      const iavis::Card2D &c_for = sc.cards[n_for];
      if (!check_eq(rect_for.min_x, 10.0f, "rect min_x") ||
          !check_eq(rect_for.min_y, 20.0f, "rect min_y") ||
          !check_eq(rect_for.max_x, 10.0f + NODE_WIDTH, "rect max_x") ||
          !check_eq(rect_for.max_y, 20.0f + expected_h_for, "rect max_y") ||
          !check_eq(c_for.x, rect_for.min_x, "card x == rect.min_x") ||
          !check_eq(c_for.y, rect_for.min_y, "card y == rect.min_y") ||
          !check_eq(c_for.w, NODE_WIDTH, "card w == NODE_WIDTH") ||
          !check_eq(c_for.h, expected_h_for, "card h == compute_node_height") ||
          !check_eq(c_for.flags & iavis::CARD_FLAG_RECESSED_SLOT, 0u, "non-value node has no recessed slot") ||
          !check_eq(c_for.flags & iavis::CARD_FLAG_ERROR, 0u, "no error flag") ||
          !check_eq(c_for.marker_count, 7u, "card marker_count == 7"))
        return false;

      for (u32 i = 0; i < 7u; ++i)
      {
        const PinId pid = f.graph.node_pin(n_for, i);
        if (!check_eq(pid, c_for.marker_start + i, "pin id matches contiguous marker index"))
          return false;
        const iavis::Marker2D &m = sc.markers[pid];
        const bool is_out = (f.graph.pin_direction(pid) == PinDirection::Output);
        const bool is_exec = (f.graph.pin_type(pid) == EXEC_TYPE);
        const f32 exp_x = is_out ? (10.0f + NODE_WIDTH - PIN_MARGIN_X) : (10.0f + PIN_MARGIN_X);
        const f32 exp_y = 20.0f + NODE_HEADER_HEIGHT + (static_cast<f32>(f.graph.pin_row(pid)) + 0.5f) * PIN_ROW_HEIGHT;

        if (!check_approx(m.world_x, exp_x, "marker world_x") ||
            !check_approx(m.world_y, exp_y, "marker world_y") ||
            !check_eq(m.rgba, f.types.color(f.graph.pin_type(pid)), "marker rgba matches type color") ||
            !check_eq(iavis::marker_owner(m), n_for, "marker_owner matches node") ||
            !check_eq((m.marker_flags & iavis::MARKER_FLAG_RIGHT) != 0u, is_out, "MARKER_FLAG_RIGHT") ||
            !check_eq((m.marker_flags & iavis::MARKER_FLAG_CHEVRON) != 0u, is_exec, "MARKER_FLAG_CHEVRON") ||
            !check_eq(m.marker_flags & iavis::MARKER_FLAG_CONNECTED, 0u, "initially disconnected"))
          return false;
      }

      const f32 expected_h_val = compute_node_height(0u, 1u, true);
      const iavis::Card2D &c_val = sc.cards[n_val];
      return check_eq(c_val.h, expected_h_val, "value node height includes value row") &&
             check_neq(c_val.flags & iavis::CARD_FLAG_RECESSED_SLOT, 0u, "value node has CARD_FLAG_RECESSED_SLOT") &&
             check_eq(c_val.flags & iavis::CARD_FLAG_ERROR, 0u, "valid default has no error flag");
    }

    auto connect_both_orders_and_visuals() -> bool
    {
      GraphFixture f;
      auto r0 = f.graph.instantiate(f.library, f.library.find("Integer Value"), 0.0f, 0.0f);
      auto r1 = f.graph.instantiate(f.library, f.library.find("For Loop"), 300.0f, 0.0f);
      if (!check(r0.is_ok() && r1.is_ok(), "instantiate nodes"))
        return false;

      const PinId out = f.graph.node_output(r0.unwrap(), 0u);
      const PinId in1 = f.graph.node_input(r1.unwrap(), 1u); // First Index:integer
      const PinId in2 = f.graph.node_input(r1.unwrap(), 2u); // Last Index:integer

      auto e0_res = f.graph.connect(out, in1);
      if (!check(e0_res.is_ok(), "connect(out, in1) succeeds"))
        return false;
      const EdgeId e0 = e0_res.unwrap();

      const auto &sc = f.graph.scene();
      if (!check_eq(f.graph.edge_source(e0), out, "edge_source is out") ||
          !check_eq(f.graph.edge_target(e0), in1, "edge_target is in1") ||
          !check(f.graph.is_edge_live(e0), "e0 is live") ||
          !check_eq(f.graph.pin_edge_count(out), 1u, "out pin_edge_count == 1") ||
          !check_eq(f.graph.pin_edge_count(in1), 1u, "in1 pin_edge_count == 1") ||
          !check_neq(sc.markers[out].marker_flags & iavis::MARKER_FLAG_CONNECTED, 0u, "out lit") ||
          !check_neq(sc.markers[in1].marker_flags & iavis::MARKER_FLAG_CONNECTED, 0u, "in1 lit") ||
          !check_approx(sc.beziers[e0].x0, sc.markers[out].world_x, "bezier x0 == out.world_x") ||
          !check_approx(sc.beziers[e0].y0, sc.markers[out].world_y, "bezier y0 == out.world_y") ||
          !check_approx(sc.beziers[e0].x1, sc.markers[in1].world_x, "bezier x1 == in1.world_x") ||
          !check_approx(sc.beziers[e0].y1, sc.markers[in1].world_y, "bezier y1 == in1.world_y") ||
          !check_eq(sc.beziers[e0].rgba, f.types.color(f.types.find("integer")), "bezier rgba == output type color"))
        return false;

      // Reverse argument order (input, output) -> still stored source=output, target=input; output feeds 2 inputs.
      auto e1_res = f.graph.connect(in2, out);
      if (!check(e1_res.is_ok(), "connect(in2, out) succeeds"))
        return false;
      const EdgeId e1 = e1_res.unwrap();
      if (!check_eq(f.graph.edge_source(e1), out, "reversed connect still has source=out") ||
          !check_eq(f.graph.edge_target(e1), in2, "reversed connect still has target=in2") ||
          !check_eq(f.graph.pin_edge_count(out), 2u, "data output feeds 2 inputs"))
        return false;

      // Removing edges updates pin_edge_count and clears MARKER_FLAG_CONNECTED when count reaches 0.
      if (!check(f.graph.remove_edge(e0), "remove_edge(e0) succeeds") ||
          !check_not(f.graph.is_edge_live(e0), "e0 not live") ||
          !check_eq(f.graph.pin_edge_count(in1), 0u, "in1 count drops to 0") ||
          !check_eq(sc.markers[in1].marker_flags & iavis::MARKER_FLAG_CONNECTED, 0u, "in1 flag cleared") ||
          !check_neq(sc.markers[out].marker_flags & iavis::MARKER_FLAG_CONNECTED, 0u, "out still lit via e1"))
        return false;

      return check(f.graph.remove_edge(e1), "remove_edge(e1) succeeds") &&
             check_eq(f.graph.pin_edge_count(out), 0u, "out count drops to 0") &&
             check_eq(sc.markers[out].marker_flags & iavis::MARKER_FLAG_CONNECTED, 0u, "out flag cleared");
    }

    auto connect_exec_fan_in_out() -> bool
    {
      GraphFixture f;
      auto r0 = f.graph.instantiate(f.library, f.library.find("If-Else"), 0.0f, 0.0f);
      auto r1 = f.graph.instantiate(f.library, f.library.find("If-Else"), 0.0f, 200.0f);
      auto r2 = f.graph.instantiate(f.library, f.library.find("While Loop"), 300.0f, 100.0f);
      if (!check(r0.is_ok() && r1.is_ok() && r2.is_ok(), "instantiate control nodes"))
        return false;

      const PinId out0 = f.graph.node_output(r0.unwrap(), 0u); // True:exec
      const PinId out1 = f.graph.node_output(r1.unwrap(), 0u); // True:exec
      const PinId in2 = f.graph.node_input(r2.unwrap(), 0u);   // :exec
      const PinId in1 = f.graph.node_input(r1.unwrap(), 0u);   // :exec

      auto e0 = f.graph.connect(out0, in2);
      auto e1 = f.graph.connect(out1, in2); // exec input may have multiple incoming edges
      auto e_occupied = f.graph.connect(out0, in1); // exec output may only have one outgoing edge

      return check(e0.is_ok(), "first exec connection succeeds") &&
             check(e1.is_ok(), "exec input accepts second exec output") &&
             check_eq(f.graph.pin_edge_count(in2), 2u, "exec input has 2 live edges") &&
             check(e_occupied.is_err(), "exec output rejects second outgoing edge") &&
             check(e_occupied.unwrap_err() == GraphError::PinOccupied, "reports PinOccupied");
    }

    auto connect_errors_and_can_connect() -> bool
    {
      GraphFixture f;
      auto r_int0 = f.graph.instantiate(f.library, f.library.find("Integer Value"), 0.0f, 0.0f);
      auto r_int1 = f.graph.instantiate(f.library, f.library.find("Integer Value"), 0.0f, 120.0f);
      auto r_bool = f.graph.instantiate(f.library, f.library.find("Boolean Value"), 0.0f, 240.0f);
      auto r_for = f.graph.instantiate(f.library, f.library.find("For Loop"), 300.0f, 0.0f);
      auto r_cast = f.graph.instantiate(f.library, f.library.find("Cast"), 300.0f, 200.0f);
      auto r_dead = f.graph.instantiate(f.library, f.library.find("If-Else"), 600.0f, 0.0f);
      if (!check(r_int0.is_ok() && r_int1.is_ok() && r_bool.is_ok() && r_for.is_ok() && r_cast.is_ok() && r_dead.is_ok(),
                 "instantiate nodes"))
        return false;

      const PinId int0_out = f.graph.node_output(r_int0.unwrap(), 0u);
      const PinId int1_out = f.graph.node_output(r_int1.unwrap(), 0u);
      const PinId bool_out = f.graph.node_output(r_bool.unwrap(), 0u);
      const PinId for_in_exec = f.graph.node_input(r_for.unwrap(), 0u);
      const PinId for_in_int = f.graph.node_input(r_for.unwrap(), 1u);
      const PinId for_out_int = f.graph.node_output(r_for.unwrap(), 1u);
      const PinId for_out_exec = f.graph.node_output(r_for.unwrap(), 0u);
      const PinId cast_in_any = f.graph.node_input(r_cast.unwrap(), 0u);
      const PinId dead_in_exec = f.graph.node_input(r_dead.unwrap(), 0u);
      if (!check(f.graph.remove_node(r_dead.unwrap()), "remove dead node"))
        return false;

      // InvalidPin
      auto e_inv = f.graph.connect(int0_out, 9999u);
      if (!check(e_inv.is_err() && e_inv.unwrap_err() == GraphError::InvalidPin, "InvalidPin") ||
          !check_not(f.graph.can_connect(int0_out, 9999u), "can_connect false for InvalidPin"))
        return false;

      // DeadNode
      auto e_dead = f.graph.connect(for_out_exec, dead_in_exec);
      if (!check(e_dead.is_err() && e_dead.unwrap_err() == GraphError::DeadNode, "DeadNode") ||
          !check_not(f.graph.can_connect(for_out_exec, dead_in_exec), "can_connect false for DeadNode"))
        return false;

      // SameNode
      auto e_same = f.graph.connect(for_in_int, for_out_int);
      if (!check(e_same.is_err() && e_same.unwrap_err() == GraphError::SameNode, "SameNode") ||
          !check_not(f.graph.can_connect(for_in_int, for_out_int), "can_connect false for SameNode"))
        return false;

      // SameDirection
      auto e_dir_out = f.graph.connect(int0_out, int1_out);
      auto e_dir_in = f.graph.connect(for_in_int, cast_in_any);
      if (!check(e_dir_out.is_err() && e_dir_out.unwrap_err() == GraphError::SameDirection, "SameDirection outputs") ||
          !check(e_dir_in.is_err() && e_dir_in.unwrap_err() == GraphError::SameDirection, "SameDirection inputs") ||
          !check_not(f.graph.can_connect(int0_out, int1_out), "can_connect false for SameDirection"))
        return false;

      // IncompatibleTypes
      auto e_incompat1 = f.graph.connect(bool_out, for_in_int);
      auto e_incompat2 = f.graph.connect(int0_out, for_in_exec);
      auto e_incompat3 = f.graph.connect(for_out_exec, cast_in_any);
      if (!check(e_incompat1.is_err() && e_incompat1.unwrap_err() == GraphError::IncompatibleTypes,
                 "IncompatibleTypes bool->int") ||
          !check(e_incompat2.is_err() && e_incompat2.unwrap_err() == GraphError::IncompatibleTypes,
                 "IncompatibleTypes int->exec") ||
          !check(e_incompat3.is_err() && e_incompat3.unwrap_err() == GraphError::IncompatibleTypes,
                 "IncompatibleTypes exec->any") ||
          !check_not(f.graph.can_connect(bool_out, for_in_int), "can_connect false for IncompatibleTypes"))
        return false;

      // can_connect true for data -> any and int -> int
      if (!check(f.graph.can_connect(int0_out, cast_in_any), "can_connect true for int->any") ||
          !check(f.graph.can_connect(int0_out, for_in_int), "can_connect true for int->int"))
        return false;

      // Connect int0_out -> for_in_int, then test DuplicateEdge and PinOccupied
      if (!check(f.graph.connect(int0_out, for_in_int).is_ok(), "connect int0_out -> for_in_int"))
        return false;

      auto e_dup = f.graph.connect(int0_out, for_in_int);
      if (!check(e_dup.is_err() && e_dup.unwrap_err() == GraphError::DuplicateEdge,
                 "DuplicateEdge checked before PinOccupied") ||
          !check_not(f.graph.can_connect(int0_out, for_in_int), "can_connect false for DuplicateEdge"))
        return false;

      auto e_occ = f.graph.connect(int1_out, for_in_int);
      return check(e_occ.is_err() && e_occ.unwrap_err() == GraphError::PinOccupied,
                   "PinOccupied on data input") &&
             check_not(f.graph.can_connect(int1_out, for_in_int), "can_connect false for PinOccupied");
    }

    auto move_node_updates_geometry() -> bool
    {
      GraphFixture f;
      auto r0 = f.graph.instantiate(f.library, f.library.find("Integer Value"), 0.0f, 0.0f);
      auto r1 = f.graph.instantiate(f.library, f.library.find("For Loop"), 300.0f, 0.0f);
      if (!check(r0.is_ok() && r1.is_ok(), "instantiate nodes"))
        return false;
      const NodeId n0 = r0.unwrap();
      const PinId out = f.graph.node_output(n0, 0u);
      const PinId in = f.graph.node_input(r1.unwrap(), 1u);
      auto e_res = f.graph.connect(out, in);
      if (!check(e_res.is_ok(), "connect succeeds"))
        return false;
      const EdgeId e = e_res.unwrap();

      const auto &sc = f.graph.scene();
      const f32 in_x_before = sc.markers[in].world_x;
      const f32 in_y_before = sc.markers[in].world_y;

      if (!check(f.graph.move_node(n0, 50.0f, 80.0f), "move_node succeeds"))
        return false;

      const Aabb2D rect = f.graph.node_rect(n0);
      const f32 exp_mx = 50.0f + NODE_WIDTH - PIN_MARGIN_X;
      const f32 exp_my = 80.0f + NODE_HEADER_HEIGHT + 0.5f * PIN_ROW_HEIGHT;
      return check_eq(rect.min_x, 50.0f, "moved rect min_x") &&
             check_eq(rect.min_y, 80.0f, "moved rect min_y") &&
             check_approx(sc.cards[n0].x, 50.0f, "moved card x") &&
             check_approx(sc.cards[n0].y, 80.0f, "moved card y") &&
             check_approx(sc.markers[out].world_x, exp_mx, "moved marker x") &&
             check_approx(sc.markers[out].world_y, exp_my, "moved marker y") &&
             check_approx(sc.beziers[e].x0, exp_mx, "moved edge x0") &&
             check_approx(sc.beziers[e].y0, exp_my, "moved edge y0") &&
             check_approx(sc.beziers[e].x1, in_x_before, "unmoved edge x1") &&
             check_approx(sc.beziers[e].y1, in_y_before, "unmoved edge y1") &&
             check_not(f.graph.move_node(INVALID_INDEX, 0.0f, 0.0f), "move_node invalid returns false");
    }

    auto remove_and_restore() -> bool
    {
      GraphFixture f;
      auto r0 = f.graph.instantiate(f.library, f.library.find("Integer Value"), 0.0f, 0.0f);
      auto r1 = f.graph.instantiate(f.library, f.library.find("For Loop"), 300.0f, 0.0f);
      auto r2 = f.graph.instantiate(f.library, f.library.find("For Loop"), 300.0f, 200.0f);
      auto r3 = f.graph.instantiate(f.library, f.library.find("Integer Value"), 0.0f, 200.0f);
      if (!check(r0.is_ok() && r1.is_ok() && r2.is_ok() && r3.is_ok(), "instantiate 4 nodes"))
        return false;

      const NodeId n0 = r0.unwrap();
      const PinId out0 = f.graph.node_output(n0, 0u);
      const PinId in1 = f.graph.node_input(r1.unwrap(), 1u);
      const PinId in2 = f.graph.node_input(r2.unwrap(), 1u);
      const PinId out3 = f.graph.node_output(r3.unwrap(), 0u);

      auto e0_res = f.graph.connect(out0, in1);
      auto e1_res = f.graph.connect(out0, in2);
      if (!check(e0_res.is_ok() && e1_res.is_ok(), "connect e0 and e1"))
        return false;
      const EdgeId e0 = e0_res.unwrap();
      const EdgeId e1 = e1_res.unwrap();

      Vec<EdgeId> removed;
      if (!check(f.graph.remove_node(n0, &removed), "remove_node returns true") ||
          !check_eq(static_cast<u32>(removed.size()), 2u, "2 edges reported removed") ||
          !check_not(f.graph.is_node_live(n0), "n0 not live") ||
          !check_not(f.graph.is_edge_live(e0), "e0 not live") ||
          !check_not(f.graph.is_edge_live(e1), "e1 not live") ||
          !check_eq(f.graph.live_node_count(), 3u, "live_node_count == 3") ||
          !check_eq(f.graph.live_edge_count(), 0u, "live_edge_count == 0") ||
          !check_eq(f.graph.pin_edge_count(in1), 0u, "in1 pin_edge_count == 0") ||
          !check_not(f.graph.remove_node(n0), "second remove_node returns false") ||
          !check_not(f.graph.restore_edge(e0), "restore_edge fails while n0 removed") ||
          !check_not(f.graph.move_node(n0, 5.0f, 5.0f), "move_node fails while n0 removed"))
        return false;

      // Connect while n0 is removed must fail with DeadNode.
      auto dead_conn = f.graph.connect(out0, in1);
      if (!check(dead_conn.is_err() && dead_conn.unwrap_err() == GraphError::DeadNode, "connect to removed is DeadNode"))
        return false;

      // Occupy in2 with a new edge from r3 while n0 is removed.
      if (!check(f.graph.connect(out3, in2).is_ok(), "connect out3 -> in2 while n0 removed"))
        return false;

      // Restore n0: brings back node only, not edges.
      if (!check(f.graph.restore_node(n0), "restore_node returns true") ||
          !check_not(f.graph.restore_node(n0), "second restore_node returns false") ||
          !check(f.graph.is_node_live(n0), "n0 live again") ||
          !check_eq(f.graph.live_node_count(), 4u, "live_node_count == 4") ||
          !check_not(f.graph.is_edge_live(e0), "e0 stays removed after restore_node") ||
          !check_eq(f.graph.live_edge_count(), 1u, "only out3->in2 is live"))
        return false;

      // restore_edge(e0) succeeds, restore_edge(e1) fails because in2 is now occupied.
      return check(f.graph.restore_edge(e0), "restore_edge(e0) succeeds") &&
             check(f.graph.is_edge_live(e0), "e0 live again") &&
             check_eq(f.graph.live_edge_count(), 2u, "live_edge_count == 2") &&
             check_not(f.graph.restore_edge(e1), "restore_edge(e1) fails when target input occupied");
    }

    auto set_value_and_errors() -> bool
    {
      GraphFixture f;
      auto r_int = f.graph.instantiate(f.library, f.library.find("Integer Value"), 0.0f, 0.0f);
      auto r_flt = f.graph.instantiate(f.library, f.library.find("Float Value"), 0.0f, 120.0f);
      auto r_if = f.graph.instantiate(f.library, f.library.find("If-Else"), 0.0f, 240.0f);
      if (!check(r_int.is_ok() && r_flt.is_ok() && r_if.is_ok(), "instantiate nodes"))
        return false;

      const NodeId n_int = r_int.unwrap();
      const NodeId n_flt = r_flt.unwrap();
      const NodeId n_if = r_if.unwrap();
      const auto &sc = f.graph.scene();

      if (!check_eq(f.graph.error_node_count(), 0u, "initially 0 error nodes"))
        return false;

      // Invalid text stored and flags error.
      if (!check_not(f.graph.set_value(n_int, "abc"), "set_value invalid returns false") ||
          !check_eq(f.graph.node_value(n_int), "abc", "invalid value still stored") ||
          !check(f.graph.node_has_error(n_int), "node_has_error true") ||
          !check_neq(sc.cards[n_int].flags & iavis::CARD_FLAG_ERROR, 0u, "CARD_FLAG_ERROR set") ||
          !check_eq(f.graph.error_node_count(), 1u, "error_node_count == 1"))
        return false;

      if (!check_not(f.graph.set_value(n_flt, "1."), "set_value 1. invalid for float") ||
          !check_eq(f.graph.error_node_count(), 2u, "error_node_count == 2"))
        return false;

      // Removed error nodes do not count in error_node_count; restored ones count again.
      if (!check(f.graph.remove_node(n_int), "remove error node") ||
          !check_eq(f.graph.error_node_count(), 1u, "removed error node excluded from error_node_count") ||
          !check(f.graph.restore_node(n_int), "restore error node") ||
          !check_eq(f.graph.error_node_count(), 2u, "restored error node counted again"))
        return false;

      // Valid text clears error.
      if (!check(f.graph.set_value(n_int, "-42"), "set_value -42 valid") ||
          !check_eq(f.graph.node_value(n_int), "-42", "valid value stored") ||
          !check_not(f.graph.node_has_error(n_int), "node_has_error cleared") ||
          !check_eq(sc.cards[n_int].flags & iavis::CARD_FLAG_ERROR, 0u, "CARD_FLAG_ERROR cleared") ||
          !check_eq(f.graph.error_node_count(), 1u, "error_node_count == 1"))
        return false;

      // ValueType::None rejects set_value and stores nothing.
      if (!check_not(f.graph.set_value(n_if, "hello"), "set_value on None returns false") ||
          !check_eq(f.graph.node_value(n_if), "", "None node stores nothing") ||
          !check_not(f.graph.node_has_error(n_if), "None node has no error"))
        return false;

      // add_node with initially invalid value starts in error state.
      NodeDesc bad_init;
      bad_init.title = "BadInit";
      bad_init.value_type = ValueType::Boolean;
      bad_init.value = "TRUE";
      auto r_bad = f.graph.add_node(bad_init);
      if (!check(r_bad.is_ok(), "add_node with invalid initial value succeeds"))
        return false;
      const NodeId n_bad = r_bad.unwrap();
      return check(f.graph.node_has_error(n_bad), "bad initial value flagged as error") &&
             check_neq(sc.cards[n_bad].flags & iavis::CARD_FLAG_ERROR, 0u, "CARD_FLAG_ERROR set on add_node") &&
             check_eq(f.graph.error_node_count(), 2u, "error_node_count == 2");
    }

    auto counts_include_removed() -> bool
    {
      GraphFixture f;
      auto r0 = f.graph.instantiate(f.library, f.library.find("Integer Value"), 0.0f, 0.0f);
      auto r1 = f.graph.instantiate(f.library, f.library.find("For Loop"), 300.0f, 0.0f);
      if (!check(r0.is_ok() && r1.is_ok(), "instantiate 2 nodes"))
        return false;
      const NodeId n0 = r0.unwrap();
      const NodeId n1 = r1.unwrap();
      if (!check(f.graph.connect(f.graph.node_output(n0, 0u), f.graph.node_input(n1, 1u)).is_ok(), "connect"))
        return false;

      if (!check(f.graph.remove_node(n0), "remove n0"))
        return false;

      return check_eq(f.graph.node_count(), 2u, "node_count includes removed") &&
             check_eq(f.graph.pin_count(), 8u, "pin_count includes removed") &&
             check_eq(f.graph.edge_count(), 1u, "edge_count includes removed") &&
             check_eq(f.graph.live_node_count(), 1u, "live_node_count excludes removed") &&
             check_eq(f.graph.live_edge_count(), 0u, "live_edge_count excludes removed");
    }

    auto invalid_ids_defaults() -> bool
    {
      GraphFixture f;
      return check_not(f.graph.move_node(INVALID_INDEX, 1.0f, 2.0f), "move invalid") &&
             check_not(f.graph.remove_node(INVALID_INDEX), "remove_node invalid") &&
             check_not(f.graph.restore_node(INVALID_INDEX), "restore_node invalid") &&
             check_not(f.graph.remove_edge(INVALID_INDEX), "remove_edge invalid") &&
             check_not(f.graph.restore_edge(INVALID_INDEX), "restore_edge invalid") &&
             check_not(f.graph.set_value(INVALID_INDEX, "0"), "set_value invalid") &&
             check_not(f.graph.is_node_live(INVALID_INDEX), "is_node_live invalid") &&
             check_eq(f.graph.node_title(INVALID_INDEX), "", "node_title invalid") &&
             check_eq(f.graph.node_template(INVALID_INDEX), INVALID_TEMPLATE, "node_template invalid") &&
             check(f.graph.node_value_type(INVALID_INDEX) == ValueType::None, "node_value_type invalid") &&
             check_eq(f.graph.node_value(INVALID_INDEX), "", "node_value invalid") &&
             check_not(f.graph.node_has_error(INVALID_INDEX), "node_has_error invalid") &&
             check_not(f.graph.node_rect(INVALID_INDEX).is_valid(), "node_rect invalid") &&
             check_eq(f.graph.node_pin_count(INVALID_INDEX), 0u, "node_pin_count invalid") &&
             check_eq(f.graph.node_pin(INVALID_INDEX, 0u), INVALID_INDEX, "node_pin invalid") &&
             check_eq(f.graph.node_input(INVALID_INDEX, 0u), INVALID_INDEX, "node_input invalid") &&
             check_eq(f.graph.node_output(INVALID_INDEX, 0u), INVALID_INDEX, "node_output invalid") &&
             check_eq(f.graph.pin_node(INVALID_INDEX), INVALID_INDEX, "pin_node invalid") &&
             check_eq(f.graph.pin_type(INVALID_INDEX), INVALID_PIN_TYPE, "pin_type invalid") &&
             check(f.graph.pin_direction(INVALID_INDEX) == PinDirection::Input, "pin_direction invalid") &&
             check_eq(f.graph.pin_name(INVALID_INDEX), "", "pin_name invalid") &&
             check_eq(f.graph.pin_row(INVALID_INDEX), 0u, "pin_row invalid") &&
             check_eq(f.graph.pin_edge_count(INVALID_INDEX), 0u, "pin_edge_count invalid") &&
             check_not(f.graph.is_edge_live(INVALID_INDEX), "is_edge_live invalid") &&
             check_eq(f.graph.edge_source(INVALID_INDEX), INVALID_INDEX, "edge_source invalid") &&
             check_eq(f.graph.edge_target(INVALID_INDEX), INVALID_INDEX, "edge_target invalid");
    }

    auto pin_edges_empty_and_appends() -> bool
    {
      GraphFixture f;
      auto r0 = f.graph.instantiate(f.library, f.library.find("Integer Value"), 0.0f, 0.0f);
      auto r1 = f.graph.instantiate(f.library, f.library.find("For Loop"), 400.0f, 0.0f);
      if (!check(r0.is_ok() && r1.is_ok(), "instantiate nodes"))
        return false;

      const PinId out0 = f.graph.node_output(r0.unwrap(), 0u);
      const PinId in1 = f.graph.node_input(r1.unwrap(), 1u);

      Vec<EdgeId> edges;
      f.graph.pin_edges(out0, edges);
      if (!check(edges.empty(), "unconnected pin produces no edges"))
        return false;

      f.graph.pin_edges(INVALID_INDEX, edges);
      f.graph.pin_edges(9999u, edges);
      if (!check(edges.empty(), "invalid pins produce no edges"))
        return false;

      auto e0_res = f.graph.connect(out0, in1);
      if (!check(e0_res.is_ok(), "connect out0 -> in1"))
        return false;
      const EdgeId e0 = e0_res.unwrap();

      edges.push_back(77u);
      f.graph.pin_edges(out0, edges);
      return check_eq(static_cast<u32>(edges.size()), 2u, "pin_edges appends without clearing") &&
             check_eq(edges[0], 77u, "existing element preserved") &&
             check_eq(edges[1], e0, "connected edge appended");
    }

    auto pin_edges_order_and_removed() -> bool
    {
      GraphFixture f;
      auto r0 = f.graph.instantiate(f.library, f.library.find("Integer Value"), 0.0f, 0.0f);
      auto r1 = f.graph.instantiate(f.library, f.library.find("For Loop"), 400.0f, 0.0f);
      auto r2 = f.graph.instantiate(f.library, f.library.find("For Loop"), 400.0f, 400.0f);
      if (!check(r0.is_ok() && r1.is_ok() && r2.is_ok(), "instantiate nodes"))
        return false;

      const NodeId n1 = r1.unwrap();
      const PinId out0 = f.graph.node_output(r0.unwrap(), 0u);
      const PinId in1 = f.graph.node_input(n1, 1u);
      const PinId in2 = f.graph.node_input(r2.unwrap(), 1u);

      auto e0_res = f.graph.connect(out0, in1);
      auto e1_res = f.graph.connect(out0, in2);
      if (!check(e0_res.is_ok() && e1_res.is_ok(), "connect out0 to two inputs"))
        return false;
      const EdgeId e0 = e0_res.unwrap();
      const EdgeId e1 = e1_res.unwrap();

      Vec<EdgeId> edges;
      f.graph.pin_edges(out0, edges);
      if (!check_eq(static_cast<u32>(edges.size()), 2u, "output lists 2 edges") ||
          !check_eq(edges[0], e0, "first edge in ascending id order") ||
          !check_eq(edges[1], e1, "second edge in ascending id order"))
        return false;

      // Removed edge is not listed.
      if (!check(f.graph.remove_edge(e0), "remove e0"))
        return false;
      edges.clear();
      f.graph.pin_edges(out0, edges);
      if (!check_eq(static_cast<u32>(edges.size()), 1u, "removed edge excluded") ||
          !check_eq(edges[0], e1, "remaining edge e1 listed"))
        return false;

      // Edges of a removed node are not listed.
      if (!check(f.graph.restore_edge(e0), "restore e0") ||
          !check(f.graph.remove_node(n1), "remove n1"))
        return false;
      edges.clear();
      f.graph.pin_edges(out0, edges);
      if (!check_eq(static_cast<u32>(edges.size()), 1u, "edge of removed node excluded from out0") ||
          !check_eq(edges[0], e1, "only live edge e1 remains"))
        return false;

      edges.clear();
      f.graph.pin_edges(in1, edges);
      return check(edges.empty(), "removed node pin lists no edges");
    }

    auto can_connect_replacing_occupied() -> bool
    {
      GraphFixture f;
      auto r_int0 = f.graph.instantiate(f.library, f.library.find("Integer Value"), 0.0f, 0.0f);
      auto r_int1 = f.graph.instantiate(f.library, f.library.find("Integer Value"), 0.0f, 400.0f);
      auto r_for = f.graph.instantiate(f.library, f.library.find("For Loop"), 400.0f, 0.0f);
      auto r_if = f.graph.instantiate(f.library, f.library.find("If-Else"), 400.0f, 400.0f);
      auto r_while = f.graph.instantiate(f.library, f.library.find("While Loop"), 800.0f, 400.0f);
      if (!check(r_int0.is_ok() && r_int1.is_ok() && r_for.is_ok() && r_if.is_ok() && r_while.is_ok(),
                 "instantiate nodes"))
        return false;

      const PinId int0_out = f.graph.node_output(r_int0.unwrap(), 0u);
      const PinId int1_out = f.graph.node_output(r_int1.unwrap(), 0u);
      const PinId for_in_int = f.graph.node_input(r_for.unwrap(), 1u);
      const PinId for_in_exec = f.graph.node_input(r_for.unwrap(), 0u);
      const PinId if_out_exec = f.graph.node_output(r_if.unwrap(), 0u);
      const PinId while_in_exec = f.graph.node_input(r_while.unwrap(), 0u);

      if (!check(f.graph.can_connect(int0_out, for_in_int), "can_connect true initially") ||
          !check(f.graph.can_connect_replacing(int0_out, for_in_int),
                 "can_connect_replacing true where can_connect is"))
        return false;

      if (!check(f.graph.connect(int0_out, for_in_int).is_ok(), "occupy data input") ||
          !check(f.graph.connect(if_out_exec, for_in_exec).is_ok(), "occupy exec output"))
        return false;

      return check_not(f.graph.can_connect(int1_out, for_in_int), "can_connect false for occupied data input") &&
             check(f.graph.can_connect_replacing(int1_out, for_in_int),
                   "can_connect_replacing true for occupied data input") &&
             check(f.graph.can_connect_replacing(for_in_int, int1_out),
                   "can_connect_replacing true in reverse order for occupied data input") &&
             check_not(f.graph.can_connect(if_out_exec, while_in_exec),
                       "can_connect false for occupied exec output") &&
             check(f.graph.can_connect_replacing(if_out_exec, while_in_exec),
                   "can_connect_replacing true for occupied exec output");
    }

    auto can_connect_replacing_errors() -> bool
    {
      GraphFixture f;
      auto r_int0 = f.graph.instantiate(f.library, f.library.find("Integer Value"), 0.0f, 0.0f);
      auto r_int1 = f.graph.instantiate(f.library, f.library.find("Integer Value"), 0.0f, 400.0f);
      auto r_bool = f.graph.instantiate(f.library, f.library.find("Boolean Value"), 0.0f, 800.0f);
      auto r_for = f.graph.instantiate(f.library, f.library.find("For Loop"), 400.0f, 0.0f);
      auto r_dead = f.graph.instantiate(f.library, f.library.find("If-Else"), 800.0f, 0.0f);
      if (!check(r_int0.is_ok() && r_int1.is_ok() && r_bool.is_ok() && r_for.is_ok() && r_dead.is_ok(),
                 "instantiate nodes"))
        return false;

      const PinId int0_out = f.graph.node_output(r_int0.unwrap(), 0u);
      const PinId int1_out = f.graph.node_output(r_int1.unwrap(), 0u);
      const PinId bool_out = f.graph.node_output(r_bool.unwrap(), 0u);
      const PinId for_in_int = f.graph.node_input(r_for.unwrap(), 1u);
      const PinId for_out_int = f.graph.node_output(r_for.unwrap(), 1u);
      const PinId for_out_exec = f.graph.node_output(r_for.unwrap(), 0u);
      const PinId dead_in_exec = f.graph.node_input(r_dead.unwrap(), 0u);

      if (!check(f.graph.remove_node(r_dead.unwrap()), "remove dead node") ||
          !check(f.graph.connect(int0_out, for_in_int).is_ok(), "connect int0_out -> for_in_int"))
        return false;

      return check_not(f.graph.can_connect_replacing(int0_out, INVALID_INDEX), "false for INVALID_INDEX") &&
             check_not(f.graph.can_connect_replacing(int0_out, 9999u), "false for out-of-range pin") &&
             check_not(f.graph.can_connect_replacing(for_out_exec, dead_in_exec), "false for DeadNode") &&
             check_not(f.graph.can_connect_replacing(for_in_int, for_out_int), "false for SameNode") &&
             check_not(f.graph.can_connect_replacing(int0_out, int1_out), "false for SameDirection") &&
             check_not(f.graph.can_connect_replacing(bool_out, for_in_int), "false for IncompatibleTypes") &&
             check_not(f.graph.can_connect_replacing(int0_out, for_in_int), "false for DuplicateEdge");
    }

    auto node_kind_and_symbol() -> bool
    {
      GraphFixture f;
      auto r_inst = f.graph.instantiate(f.library, f.library.find("Integer Value"), 0.0f, 0.0f);
      if (!check(r_inst.is_ok(), "instantiate succeeds"))
        return false;
      const NodeId n_inst = r_inst.unwrap();

      NodeDesc desc;
      desc.title = "MyFn";
      desc.kind = NodeKind::Call;
      desc.symbol = 7u;
      auto r_call = f.graph.add_node(desc);
      if (!check(r_call.is_ok(), "add_node with Call and symbol succeeds"))
        return false;
      const NodeId n_call = r_call.unwrap();

      return check(f.graph.node_kind(n_inst) == NodeKind::Builtin, "instantiate defaults to Builtin") &&
             check_eq(f.graph.node_symbol(n_inst), INVALID_SYMBOL, "instantiate defaults to INVALID_SYMBOL") &&
             check(f.graph.node_kind(n_call) == NodeKind::Call, "add_node stores NodeKind::Call") &&
             check_eq(f.graph.node_symbol(n_call), 7u, "add_node stores symbol 7") &&
             check(f.graph.node_kind(INVALID_INDEX) == NodeKind::Builtin, "invalid id kind is Builtin") &&
             check(f.graph.node_kind(999u) == NodeKind::Builtin, "out-of-range id kind is Builtin") &&
             check_eq(f.graph.node_symbol(INVALID_INDEX), INVALID_SYMBOL, "invalid id symbol is INVALID_SYMBOL") &&
             check_eq(f.graph.node_symbol(999u), INVALID_SYMBOL, "out-of-range id symbol is INVALID_SYMBOL");
    }

    auto set_node_title() -> bool
    {
      GraphFixture f;
      auto r_node = f.graph.instantiate(f.library, f.library.find("If-Else"), 0.0f, 0.0f);
      if (!check(r_node.is_ok(), "instantiate succeeds"))
        return false;
      const NodeId n = r_node.unwrap();

      if (!check(f.graph.set_node_title(n, "Branch"), "set_node_title succeeds on live node") ||
          !check_eq(f.graph.node_title(n), "Branch", "node_title updated"))
        return false;

      if (!check(f.graph.remove_node(n), "remove_node succeeds") ||
          !check(f.graph.set_node_title(n, "HiddenBranch"), "set_node_title succeeds on removed node") ||
          !check_eq(f.graph.node_title(n), "HiddenBranch", "removed node title updated") ||
          !check(f.graph.restore_node(n), "restore_node succeeds") ||
          !check_eq(f.graph.node_title(n), "HiddenBranch", "restored node keeps new title"))
        return false;

      return check_not(f.graph.set_node_title(INVALID_INDEX, "Nope"), "false for INVALID_INDEX") &&
             check_not(f.graph.set_node_title(999u, "Nope"), "false for out-of-range id");
    }
  };

  const test::AutoRegister<GraphBlock> _registered;
} // namespace
