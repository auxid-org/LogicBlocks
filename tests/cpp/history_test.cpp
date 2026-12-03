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
  struct HistoryFixture
  {
    TypeRegistry types;
    NodeLibrary library;
    Graph graph;
    History history;

    HistoryFixture() : graph(types)
    {
      add_builtin_templates(library, types);
    }
  };

  struct HistoryBlock final : test::Block
  {
    [[nodiscard]] auto get_name() const -> const char * override
    {
      return "lb::history";
    }

    auto declare_tests() -> void override
    {
      add_test("empty_history", [this] { return empty_history(); });
      add_test("push_clears_redo", [this] { return push_clears_redo(); });
      add_test("limit_drops_oldest", [this] { return limit_drops_oldest(); });
      add_test("limit_zero_keeps_nothing", [this] { return limit_zero_keeps_nothing(); });
      add_test("edit_add_nodes", [this] { return edit_add_nodes(); });
      add_test("edit_remove_nodes", [this] { return edit_remove_nodes(); });
      add_test("edit_move_nodes", [this] { return edit_move_nodes(); });
      add_test("edit_add_edge", [this] { return edit_add_edge(); });
      add_test("edit_add_edge_replacing", [this] { return edit_add_edge_replacing(); });
      add_test("edit_remove_edges", [this] { return edit_remove_edges(); });
      add_test("edit_set_value", [this] { return edit_set_value(); });
      add_test("undo_redo_round_trip", [this] { return undo_redo_round_trip(); });
      add_test("clear_empties_both_stacks", [this] { return clear_empties_both_stacks(); });
    }

    auto empty_history() -> bool
    {
      HistoryFixture f;
      return check_not(f.history.can_undo(), "can_undo false") &&
             check_not(f.history.can_redo(), "can_redo false") &&
             check_not(f.history.undo(f.graph), "undo returns false") &&
             check_not(f.history.redo(f.graph), "redo returns false") &&
             check_eq(f.history.undo_count(), 0u, "undo_count == 0") &&
             check_eq(f.history.redo_count(), 0u, "redo_count == 0") &&
             check_eq(f.history.peek_undo(), static_cast<const Edit *>(nullptr), "peek_undo nullptr") &&
             check_eq(f.history.peek_redo(), static_cast<const Edit *>(nullptr), "peek_redo nullptr") &&
             check_eq(f.history.limit(), History::DEFAULT_LIMIT, "limit == DEFAULT_LIMIT");
    }

    auto push_clears_redo() -> bool
    {
      HistoryFixture f;
      auto r0 = f.graph.instantiate(f.library, f.library.find("Integer Value"), 0.0f, 0.0f);
      if (!check(r0.is_ok(), "instantiate n0"))
        return false;
      const NodeId n0 = r0.unwrap();

      Edit e0;
      e0.kind = EditKind::AddNodes;
      e0.nodes.push_back(n0);
      f.history.push(e0);

      if (!check(f.history.undo(f.graph), "undo succeeds") ||
          !check(f.history.can_redo(), "can_redo after undo") ||
          !check_eq(f.history.redo_count(), 1u, "redo_count == 1"))
        return false;

      auto r1 = f.graph.instantiate(f.library, f.library.find("Integer Value"), 400.0f, 0.0f);
      if (!check(r1.is_ok(), "instantiate n1"))
        return false;
      Edit e1;
      e1.kind = EditKind::AddNodes;
      e1.nodes.push_back(r1.unwrap());
      f.history.push(e1);

      return check_not(f.history.can_redo(), "can_redo false after push") &&
             check_eq(f.history.redo_count(), 0u, "redo_count == 0 after push") &&
             check_eq(f.history.peek_redo(), static_cast<const Edit *>(nullptr), "peek_redo nullptr") &&
             check_eq(f.history.undo_count(), 1u, "undo_count == 1");
    }

    auto limit_drops_oldest() -> bool
    {
      HistoryFixture f;
      History limited(3u);
      if (!check_eq(limited.limit(), 3u, "limit == 3"))
        return false;

      auto r0 = f.graph.instantiate(f.library, f.library.find("Integer Value"), 0.0f, 0.0f);
      if (!check(r0.is_ok(), "instantiate n0"))
        return false;
      const NodeId n0 = r0.unwrap();

      const char *vals[] = {"0", "1", "2", "3", "4", "5"};
      for (u32 i = 0; i < 5u; ++i)
      {
        if (!check(f.graph.set_value(n0, vals[i + 1u]), "set_value succeeds"))
          return false;
        Edit e;
        e.kind = EditKind::SetValue;
        e.nodes.push_back(n0);
        e.before = vals[i];
        e.after = vals[i + 1u];
        limited.push(e);
      }

      if (!check_eq(limited.undo_count(), 3u, "undo_count capped at 3"))
        return false;

      if (!check(limited.undo(f.graph), "undo 1") || !check_eq(f.graph.node_value(n0), "4", "value -> 4") ||
          !check(limited.undo(f.graph), "undo 2") || !check_eq(f.graph.node_value(n0), "3", "value -> 3") ||
          !check(limited.undo(f.graph), "undo 3") || !check_eq(f.graph.node_value(n0), "2", "value -> 2"))
        return false;

      return check_not(limited.can_undo(), "oldest two dropped") &&
             check_not(limited.undo(f.graph), "4th undo returns false");
    }

    auto limit_zero_keeps_nothing() -> bool
    {
      HistoryFixture f;
      History zero(0u);
      if (!check_eq(zero.limit(), 0u, "limit == 0"))
        return false;

      auto r0 = f.graph.instantiate(f.library, f.library.find("Integer Value"), 0.0f, 0.0f);
      if (!check(r0.is_ok(), "instantiate n0"))
        return false;

      Edit e;
      e.kind = EditKind::AddNodes;
      e.nodes.push_back(r0.unwrap());
      zero.push(e);

      return check_not(zero.can_undo(), "can_undo false with limit 0") &&
             check_eq(zero.undo_count(), 0u, "undo_count == 0") &&
             check_eq(zero.peek_undo(), static_cast<const Edit *>(nullptr), "peek_undo nullptr") &&
             check_not(zero.undo(f.graph), "undo returns false");
    }

    auto edit_add_nodes() -> bool
    {
      HistoryFixture f;
      auto r0 = f.graph.instantiate(f.library, f.library.find("Integer Value"), 0.0f, 0.0f);
      auto r1 = f.graph.instantiate(f.library, f.library.find("For Loop"), 400.0f, 0.0f);
      if (!check(r0.is_ok() && r1.is_ok(), "instantiate nodes"))
        return false;
      const NodeId n0 = r0.unwrap();
      const NodeId n1 = r1.unwrap();

      auto e0_res = f.graph.connect(f.graph.node_output(n0, 0u), f.graph.node_input(n1, 1u));
      if (!check(e0_res.is_ok(), "connect n0 -> n1"))
        return false;
      const EdgeId e0 = e0_res.unwrap();

      Edit edit;
      edit.kind = EditKind::AddNodes;
      edit.nodes.push_back(n1);
      edit.edges.push_back(e0);
      f.history.push(edit);

      if (!check(f.history.undo(f.graph), "undo AddNodes") ||
          !check(f.graph.is_node_live(n0), "existing n0 remains live") ||
          !check_not(f.graph.is_node_live(n1), "added n1 removed on undo") ||
          !check_not(f.graph.is_edge_live(e0), "edge e0 hidden on undo") ||
          !check_eq(f.graph.live_node_count(), 1u, "live_node_count == 1") ||
          !check_eq(f.graph.live_edge_count(), 0u, "live_edge_count == 0"))
        return false;

      return check(f.history.redo(f.graph), "redo AddNodes") &&
             check(f.graph.is_node_live(n1), "n1 restored on redo") &&
             check(f.graph.is_edge_live(e0), "e0 restored on redo") &&
             check_eq(f.graph.live_node_count(), 2u, "live_node_count == 2") &&
             check_eq(f.graph.live_edge_count(), 1u, "live_edge_count == 1");
    }

    auto edit_remove_nodes() -> bool
    {
      HistoryFixture f;
      auto r0 = f.graph.instantiate(f.library, f.library.find("Integer Value"), 0.0f, 0.0f);
      auto r1 = f.graph.instantiate(f.library, f.library.find("For Loop"), 400.0f, 0.0f);
      auto r2 = f.graph.instantiate(f.library, f.library.find("For Loop"), 400.0f, 400.0f);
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

      Edit edit;
      edit.kind = EditKind::RemoveNodes;
      edit.nodes.push_back(n0);
      if (!check(f.graph.remove_node(n0, &edit.edges), "remove n0"))
        return false;
      f.history.push(edit);

      if (!check_not(f.graph.is_node_live(n0), "n0 dead") ||
          !check_eq(f.graph.live_edge_count(), 0u, "edges dead"))
        return false;

      if (!check(f.history.undo(f.graph), "undo RemoveNodes") ||
          !check(f.graph.is_node_live(n0), "n0 restored on undo") ||
          !check(f.graph.is_edge_live(e0), "e0 restored on undo") ||
          !check(f.graph.is_edge_live(e1), "e1 restored on undo") ||
          !check_eq(f.graph.live_node_count(), 3u, "live_node_count == 3") ||
          !check_eq(f.graph.live_edge_count(), 2u, "live_edge_count == 2"))
        return false;

      return check(f.history.redo(f.graph), "redo RemoveNodes") &&
             check_not(f.graph.is_node_live(n0), "n0 removed again on redo") &&
             check_not(f.graph.is_edge_live(e0), "e0 hidden again on redo") &&
             check_not(f.graph.is_edge_live(e1), "e1 hidden again on redo") &&
             check_eq(f.graph.live_node_count(), 2u, "live_node_count == 2") &&
             check_eq(f.graph.live_edge_count(), 0u, "live_edge_count == 0");
    }

    auto edit_move_nodes() -> bool
    {
      HistoryFixture f;
      auto r0 = f.graph.instantiate(f.library, f.library.find("Integer Value"), 10.0f, 20.0f);
      auto r1 = f.graph.instantiate(f.library, f.library.find("Integer Value"), 410.0f, 20.0f);
      if (!check(r0.is_ok() && r1.is_ok(), "instantiate nodes"))
        return false;
      const NodeId n0 = r0.unwrap();
      const NodeId n1 = r1.unwrap();

      if (!check(f.graph.move_node(n0, 40.0f, 65.0f), "move n0") ||
          !check(f.graph.move_node(n1, 440.0f, 65.0f), "move n1"))
        return false;

      Edit edit;
      edit.kind = EditKind::MoveNodes;
      edit.nodes.push_back(n0);
      edit.nodes.push_back(n1);
      edit.dx = 30.0f;
      edit.dy = 45.0f;
      f.history.push(edit);

      if (!check(f.history.undo(f.graph), "undo MoveNodes"))
        return false;
      const Aabb2D u0 = f.graph.node_rect(n0);
      const Aabb2D u1 = f.graph.node_rect(n1);
      if (!check_approx(u0.min_x, 10.0f, "n0 min_x back to 10") ||
          !check_approx(u0.min_y, 20.0f, "n0 min_y back to 20") ||
          !check_approx(u1.min_x, 410.0f, "n1 min_x back to 410") ||
          !check_approx(u1.min_y, 20.0f, "n1 min_y back to 20"))
        return false;

      if (!check(f.history.redo(f.graph), "redo MoveNodes"))
        return false;
      const Aabb2D d0 = f.graph.node_rect(n0);
      const Aabb2D d1 = f.graph.node_rect(n1);
      return check_approx(d0.min_x, 40.0f, "n0 min_x forward to 40") &&
             check_approx(d0.min_y, 65.0f, "n0 min_y forward to 65") &&
             check_approx(d1.min_x, 440.0f, "n1 min_x forward to 440") &&
             check_approx(d1.min_y, 65.0f, "n1 min_y forward to 65");
    }

    auto edit_add_edge() -> bool
    {
      HistoryFixture f;
      auto r0 = f.graph.instantiate(f.library, f.library.find("Integer Value"), 0.0f, 0.0f);
      auto r1 = f.graph.instantiate(f.library, f.library.find("For Loop"), 400.0f, 0.0f);
      if (!check(r0.is_ok() && r1.is_ok(), "instantiate nodes"))
        return false;

      auto e_res = f.graph.connect(f.graph.node_output(r0.unwrap(), 0u), f.graph.node_input(r1.unwrap(), 1u));
      if (!check(e_res.is_ok(), "connect e0"))
        return false;
      const EdgeId e0 = e_res.unwrap();

      Edit edit;
      edit.kind = EditKind::AddEdge;
      edit.edges.push_back(e0);
      f.history.push(edit);

      if (!check(f.history.undo(f.graph), "undo AddEdge") ||
          !check_not(f.graph.is_edge_live(e0), "e0 removed on undo") ||
          !check_eq(f.graph.live_edge_count(), 0u, "live_edge_count == 0"))
        return false;

      return check(f.history.redo(f.graph), "redo AddEdge") &&
             check(f.graph.is_edge_live(e0), "e0 restored on redo") &&
             check_eq(f.graph.live_edge_count(), 1u, "live_edge_count == 1");
    }

    auto edit_add_edge_replacing() -> bool
    {
      HistoryFixture f;
      auto r0 = f.graph.instantiate(f.library, f.library.find("Integer Value"), 0.0f, 0.0f);
      auto r1 = f.graph.instantiate(f.library, f.library.find("Integer Value"), 0.0f, 400.0f);
      auto r2 = f.graph.instantiate(f.library, f.library.find("For Loop"), 400.0f, 0.0f);
      if (!check(r0.is_ok() && r1.is_ok() && r2.is_ok(), "instantiate nodes"))
        return false;

      const PinId out0 = f.graph.node_output(r0.unwrap(), 0u);
      const PinId out1 = f.graph.node_output(r1.unwrap(), 0u);
      const PinId in1 = f.graph.node_input(r2.unwrap(), 1u);

      auto e_old_res = f.graph.connect(out0, in1);
      if (!check(e_old_res.is_ok(), "connect old edge"))
        return false;
      const EdgeId e_old = e_old_res.unwrap();

      if (!check(f.graph.remove_edge(e_old), "remove old edge"))
        return false;
      auto e_new_res = f.graph.connect(out1, in1);
      if (!check(e_new_res.is_ok(), "connect new edge"))
        return false;
      const EdgeId e_new = e_new_res.unwrap();

      Edit edit;
      edit.kind = EditKind::AddEdge;
      edit.edges.push_back(e_new);
      edit.replaced = e_old;
      f.history.push(edit);

      if (!check(f.history.undo(f.graph), "undo AddEdge with replaced") ||
          !check(f.graph.is_edge_live(e_old), "old edge live after undo") ||
          !check_not(f.graph.is_edge_live(e_new), "new edge removed after undo") ||
          !check_eq(f.graph.live_edge_count(), 1u, "live_edge_count == 1"))
        return false;

      return check(f.history.redo(f.graph), "redo AddEdge with replaced") &&
             check_not(f.graph.is_edge_live(e_old), "old edge removed again on redo") &&
             check(f.graph.is_edge_live(e_new), "new edge live again on redo") &&
             check_eq(f.graph.live_edge_count(), 1u, "live_edge_count == 1");
    }

    auto edit_remove_edges() -> bool
    {
      HistoryFixture f;
      auto r0 = f.graph.instantiate(f.library, f.library.find("Integer Value"), 0.0f, 0.0f);
      auto r1 = f.graph.instantiate(f.library, f.library.find("For Loop"), 400.0f, 0.0f);
      if (!check(r0.is_ok() && r1.is_ok(), "instantiate nodes"))
        return false;

      const PinId out0 = f.graph.node_output(r0.unwrap(), 0u);
      auto e0_res = f.graph.connect(out0, f.graph.node_input(r1.unwrap(), 1u));
      auto e1_res = f.graph.connect(out0, f.graph.node_input(r1.unwrap(), 2u));
      if (!check(e0_res.is_ok() && e1_res.is_ok(), "connect two edges"))
        return false;
      const EdgeId e0 = e0_res.unwrap();
      const EdgeId e1 = e1_res.unwrap();

      if (!check(f.graph.remove_edge(e0), "remove e0") ||
          !check(f.graph.remove_edge(e1), "remove e1"))
        return false;

      Edit edit;
      edit.kind = EditKind::RemoveEdges;
      edit.edges.push_back(e0);
      edit.edges.push_back(e1);
      f.history.push(edit);

      if (!check(f.history.undo(f.graph), "undo RemoveEdges") ||
          !check(f.graph.is_edge_live(e0), "e0 restored") ||
          !check(f.graph.is_edge_live(e1), "e1 restored") ||
          !check_eq(f.graph.live_edge_count(), 2u, "live_edge_count == 2"))
        return false;

      return check(f.history.redo(f.graph), "redo RemoveEdges") &&
             check_not(f.graph.is_edge_live(e0), "e0 removed again") &&
             check_not(f.graph.is_edge_live(e1), "e1 removed again") &&
             check_eq(f.graph.live_edge_count(), 0u, "live_edge_count == 0");
    }

    auto edit_set_value() -> bool
    {
      HistoryFixture f;
      auto r0 = f.graph.instantiate(f.library, f.library.find("Integer Value"), 0.0f, 0.0f);
      if (!check(r0.is_ok(), "instantiate Integer Value"))
        return false;
      const NodeId n0 = r0.unwrap();

      (void)f.graph.set_value(n0, "abc");
      Edit edit;
      edit.kind = EditKind::SetValue;
      edit.nodes.push_back(n0);
      edit.before = "0";
      edit.after = "abc";
      f.history.push(edit);

      if (!check_eq(f.graph.node_value(n0), "abc", "initial after stored") ||
          !check(f.graph.node_has_error(n0), "error flag set on abc"))
        return false;

      if (!check(f.history.undo(f.graph), "undo SetValue") ||
          !check_eq(f.graph.node_value(n0), "0", "value restored to 0") ||
          !check_not(f.graph.node_has_error(n0), "error flag cleared on undo"))
        return false;

      return check(f.history.redo(f.graph), "redo SetValue") &&
             check_eq(f.graph.node_value(n0), "abc", "value re-applied to abc") &&
             check(f.graph.node_has_error(n0), "error flag restored on redo");
    }

    auto undo_redo_round_trip() -> bool
    {
      HistoryFixture f;
      auto r0 = f.graph.instantiate(f.library, f.library.find("Integer Value"), 0.0f, 0.0f);
      if (!check(r0.is_ok(), "instantiate n0"))
        return false;
      const NodeId n0 = r0.unwrap();

      Edit e1;
      e1.kind = EditKind::AddNodes;
      e1.nodes.push_back(n0);
      f.history.push(e1);

      if (!check(f.graph.move_node(n0, 50.0f, 25.0f), "move n0"))
        return false;
      Edit e2;
      e2.kind = EditKind::MoveNodes;
      e2.nodes.push_back(n0);
      e2.dx = 50.0f;
      e2.dy = 25.0f;
      f.history.push(e2);

      if (!check(f.graph.set_value(n0, "7"), "set_value 7"))
        return false;
      Edit e3;
      e3.kind = EditKind::SetValue;
      e3.nodes.push_back(n0);
      e3.before = "0";
      e3.after = "7";
      f.history.push(e3);

      if (!check_eq(f.history.undo_count(), 3u, "undo_count == 3") ||
          !check_eq(f.history.redo_count(), 0u, "redo_count == 0") ||
          !check(f.history.peek_undo() != nullptr && f.history.peek_undo()->kind == EditKind::SetValue,
                 "peek_undo SetValue") ||
          !check_eq(f.history.peek_redo(), static_cast<const Edit *>(nullptr), "peek_redo nullptr"))
        return false;

      if (!check(f.history.undo(f.graph), "undo 1 (SetValue)") ||
          !check_eq(f.history.undo_count(), 2u, "undo_count == 2") ||
          !check_eq(f.history.redo_count(), 1u, "redo_count == 1") ||
          !check(f.history.peek_undo() != nullptr && f.history.peek_undo()->kind == EditKind::MoveNodes,
                 "peek_undo MoveNodes") ||
          !check(f.history.peek_redo() != nullptr && f.history.peek_redo()->kind == EditKind::SetValue,
                 "peek_redo SetValue") ||
          !check_eq(f.graph.node_value(n0), "0", "value back to 0"))
        return false;

      if (!check(f.history.undo(f.graph), "undo 2 (MoveNodes)") ||
          !check_eq(f.history.undo_count(), 1u, "undo_count == 1") ||
          !check_eq(f.history.redo_count(), 2u, "redo_count == 2") ||
          !check(f.history.peek_undo() != nullptr && f.history.peek_undo()->kind == EditKind::AddNodes,
                 "peek_undo AddNodes") ||
          !check(f.history.peek_redo() != nullptr && f.history.peek_redo()->kind == EditKind::MoveNodes,
                 "peek_redo MoveNodes") ||
          !check_approx(f.graph.node_rect(n0).min_x, 0.0f, "x back to 0") ||
          !check_approx(f.graph.node_rect(n0).min_y, 0.0f, "y back to 0"))
        return false;

      if (!check(f.history.undo(f.graph), "undo 3 (AddNodes)") ||
          !check_eq(f.history.undo_count(), 0u, "undo_count == 0") ||
          !check_eq(f.history.redo_count(), 3u, "redo_count == 3") ||
          !check_eq(f.history.peek_undo(), static_cast<const Edit *>(nullptr), "peek_undo nullptr") ||
          !check(f.history.peek_redo() != nullptr && f.history.peek_redo()->kind == EditKind::AddNodes,
                 "peek_redo AddNodes") ||
          !check_not(f.graph.is_node_live(n0), "n0 removed"))
        return false;

      if (!check(f.history.redo(f.graph), "redo 1 (AddNodes)") ||
          !check(f.history.redo(f.graph), "redo 2 (MoveNodes)") ||
          !check(f.history.redo(f.graph), "redo 3 (SetValue)"))
        return false;

      return check_eq(f.history.undo_count(), 3u, "undo_count == 3 after redo") &&
             check_eq(f.history.redo_count(), 0u, "redo_count == 0 after redo") &&
             check(f.graph.is_node_live(n0), "n0 live again") &&
             check_approx(f.graph.node_rect(n0).min_x, 50.0f, "x restored to 50") &&
             check_approx(f.graph.node_rect(n0).min_y, 25.0f, "y restored to 25") &&
             check_eq(f.graph.node_value(n0), "7", "value restored to 7");
    }

    auto clear_empties_both_stacks() -> bool
    {
      HistoryFixture f;
      auto r0 = f.graph.instantiate(f.library, f.library.find("Integer Value"), 0.0f, 0.0f);
      if (!check(r0.is_ok(), "instantiate n0"))
        return false;
      const NodeId n0 = r0.unwrap();

      Edit e1;
      e1.kind = EditKind::AddNodes;
      e1.nodes.push_back(n0);
      f.history.push(e1);

      if (!check(f.graph.set_value(n0, "9"), "set_value 9"))
        return false;
      Edit e2;
      e2.kind = EditKind::SetValue;
      e2.nodes.push_back(n0);
      e2.before = "0";
      e2.after = "9";
      f.history.push(e2);

      if (!check(f.history.undo(f.graph), "undo one edit") ||
          !check_eq(f.history.undo_count(), 1u, "undo_count == 1") ||
          !check_eq(f.history.redo_count(), 1u, "redo_count == 1"))
        return false;

      f.history.clear();
      return check_not(f.history.can_undo(), "can_undo false after clear") &&
             check_not(f.history.can_redo(), "can_redo false after clear") &&
             check_eq(f.history.undo_count(), 0u, "undo_count == 0 after clear") &&
             check_eq(f.history.redo_count(), 0u, "redo_count == 0 after clear") &&
             check_eq(f.history.peek_undo(), static_cast<const Edit *>(nullptr), "peek_undo nullptr after clear") &&
             check_eq(f.history.peek_redo(), static_cast<const Edit *>(nullptr), "peek_redo nullptr after clear");
    }
  };

  const test::AutoRegister<HistoryBlock> _registered;
} // namespace
