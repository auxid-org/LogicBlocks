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
  struct GroupFixture
  {
    TypeRegistry types;
    NodeLibrary library;
    Graph graph;
    History history;
    Editor editor;

    GroupFixture() : graph(types), editor(graph, history, library)
    {
      add_builtin_templates(library, types);
    }
  };

  struct ChainSetup
  {
    NodeId a = INVALID_INDEX;
    NodeId b = INVALID_INDEX;
    NodeId c = INVALID_INDEX;
    NodeId d_int = INVALID_INDEX;
    NodeId d_bool = INVALID_INDEX;
    NodeId d_exec = INVALID_INDEX;
    NodeId e_out = INVALID_INDEX;
    NodeId x0 = INVALID_INDEX;
    NodeId x1 = INVALID_INDEX;

    EdgeId e_ab_exec = INVALID_INDEX;
    EdgeId e_bc_exec = INVALID_INDEX;
    EdgeId e_bc_data = INVALID_INDEX;
    EdgeId e_d_exec_a = INVALID_INDEX;
    EdgeId e_d_bool_a = INVALID_INDEX;
    EdgeId e_d_int_b = INVALID_INDEX;
    EdgeId e_c_e_exec = INVALID_INDEX;
    EdgeId e_outside = INVALID_INDEX;
  };

  auto build_chain_setup(Graph &g, const NodeLibrary &lib, ChainSetup &out) -> bool
  {
    const TemplateId tmpl_if = lib.find("If-Else");
    const TemplateId tmpl_for = lib.find("For Loop");
    const TemplateId tmpl_int = lib.find("Integer Value");
    const TemplateId tmpl_bool = lib.find("Boolean Value");
    const TemplateId tmpl_while = lib.find("While Loop");
    if (tmpl_if == INVALID_TEMPLATE || tmpl_for == INVALID_TEMPLATE || tmpl_int == INVALID_TEMPLATE ||
        tmpl_bool == INVALID_TEMPLATE || tmpl_while == INVALID_TEMPLATE)
      return false;

    auto ra = g.instantiate(lib, tmpl_if, 100.0f, 200.0f);
    auto rb = g.instantiate(lib, tmpl_for, 400.0f, 100.0f);
    auto rc = g.instantiate(lib, tmpl_for, 700.0f, 150.0f);
    auto rd_int = g.instantiate(lib, tmpl_int, 0.0f, 300.0f);
    auto rd_bool = g.instantiate(lib, tmpl_bool, 0.0f, 150.0f);
    auto rd_exec = g.instantiate(lib, tmpl_if, -200.0f, 200.0f);
    auto re_out = g.instantiate(lib, tmpl_while, 1000.0f, 150.0f);
    auto rx0 = g.instantiate(lib, tmpl_int, 0.0f, 500.0f);
    auto rx1 = g.instantiate(lib, tmpl_for, 300.0f, 500.0f);
    if (ra.is_err() || rb.is_err() || rc.is_err() || rd_int.is_err() || rd_bool.is_err() || rd_exec.is_err() ||
        re_out.is_err() || rx0.is_err() || rx1.is_err())
      return false;

    out.a = ra.unwrap();
    out.b = rb.unwrap();
    out.c = rc.unwrap();
    out.d_int = rd_int.unwrap();
    out.d_bool = rd_bool.unwrap();
    out.d_exec = rd_exec.unwrap();
    out.e_out = re_out.unwrap();
    out.x0 = rx0.unwrap();
    out.x1 = rx1.unwrap();

    if (!g.set_node_title(out.a, "A") || !g.set_node_title(out.b, "B") || !g.set_node_title(out.c, "C"))
      return false;

    auto e0 = g.connect(g.node_output(out.a, 0u), g.node_input(out.b, 0u));       // A.True -> B.exec
    auto e1 = g.connect(g.node_output(out.b, 2u), g.node_input(out.c, 0u));       // B.Completed -> C.exec
    auto e2 = g.connect(g.node_output(out.b, 1u), g.node_input(out.c, 1u));       // B.Index -> C.First Index
    auto e3 = g.connect(g.node_output(out.d_exec, 0u), g.node_input(out.a, 0u));  // D_exec.True -> A.""
    auto e4 = g.connect(g.node_output(out.d_bool, 0u), g.node_input(out.a, 1u));  // D_bool -> A.Condition
    auto e5 = g.connect(g.node_output(out.d_int, 0u), g.node_input(out.b, 1u));   // D_int -> B.First Index
    auto e6 = g.connect(g.node_output(out.c, 2u), g.node_input(out.e_out, 0u));   // C.Completed -> E.exec
    auto e7 = g.connect(g.node_output(out.x0, 0u), g.node_input(out.x1, 1u));     // X0 -> X1.First Index
    if (e0.is_err() || e1.is_err() || e2.is_err() || e3.is_err() || e4.is_err() || e5.is_err() || e6.is_err() ||
        e7.is_err())
      return false;

    out.e_ab_exec = e0.unwrap();
    out.e_bc_exec = e1.unwrap();
    out.e_bc_data = e2.unwrap();
    out.e_d_exec_a = e3.unwrap();
    out.e_d_bool_a = e4.unwrap();
    out.e_d_int_b = e5.unwrap();
    out.e_c_e_exec = e6.unwrap();
    out.e_outside = e7.unwrap();
    return true;
  }

  struct GroupBlock final : test::Block
  {
    [[nodiscard]] auto get_name() const -> const char * override
    {
      return "lb::group";
    }

    auto declare_tests() -> void override
    {
      // Graph tests
      add_test("add_group_basic", [this] { return add_group_basic(); });
      add_test("add_group_errors", [this] { return add_group_errors(); });
      add_test("add_group_after_ungroup", [this] { return add_group_after_ungroup(); });
      add_test("collapse_proxy_node_and_counts", [this] { return collapse_proxy_node_and_counts(); });
      add_test("collapse_proxy_pins_and_edges", [this] { return collapse_proxy_pins_and_edges(); });
      add_test("collapse_errors", [this] { return collapse_errors(); });
      add_test("expand_restores_graph_and_reuses_proxy", [this] { return expand_restores_graph_and_reuses_proxy(); });
      add_test("proxy_and_collapsed_restrictions", [this] { return proxy_and_collapsed_restrictions(); });
      add_test("move_proxy_moves_members", [this] { return move_proxy_moves_members(); });
      add_test("ungroup_and_regroup", [this] { return ungroup_and_regroup(); });
      add_test("set_group_title", [this] { return set_group_title(); });
      add_test("two_collapsed_groups_proxy_edge", [this] { return two_collapsed_groups_proxy_edge(); });
      add_test("replace_group_member", [this] { return replace_group_member(); });

      // History / Editor tests
      add_test("editor_group_selection", [this] { return editor_group_selection(); });
      add_test("editor_group_selection_empty", [this] { return editor_group_selection_empty(); });
      add_test("editor_toggle_group", [this] { return editor_toggle_group(); });
      add_test("editor_ungroup", [this] { return editor_ungroup(); });
      add_test("editor_delete_selection_skips_proxy", [this] { return editor_delete_selection_skips_proxy(); });
      add_test("editor_pick_proxy_pin_returns_node", [this] { return editor_pick_proxy_pin_returns_node(); });

      // Project additions
      add_test("project_find_usages_collapsed_group", [this] { return project_find_usages_collapsed_group(); });
      add_test("project_set_signature_collapsed_group", [this] { return project_set_signature_collapsed_group(); });
    }

    auto add_group_basic() -> bool
    {
      GroupFixture f;
      const TemplateId tmpl_int = f.library.find("Integer Value");
      const NodeId n0 = f.graph.instantiate(f.library, tmpl_int, 0.0f, 0.0f).unwrap();
      const NodeId n1 = f.graph.instantiate(f.library, tmpl_int, 200.0f, 0.0f).unwrap();
      const NodeId n2 = f.graph.instantiate(f.library, tmpl_int, 400.0f, 0.0f).unwrap();
      const NodeId n3 = f.graph.instantiate(f.library, tmpl_int, 600.0f, 0.0f).unwrap();

      const NodeId m0[] = {n1, n0};
      auto r0 = f.graph.add_group(Span<const NodeId>(m0, 2u), "First");
      if (!check(r0.is_ok(), "add_group First succeeds"))
        return false;
      const GroupId g0 = r0.unwrap();

      const NodeId m1[] = {n2};
      auto r1 = f.graph.add_group(Span<const NodeId>(m1, 1u), "Second");
      if (!check(r1.is_ok(), "add_group Second succeeds"))
        return false;
      const GroupId g1 = r1.unwrap();

      if (!check_eq(g0, 0u, "dense GroupId 0") ||
          !check_eq(g1, 1u, "dense GroupId 1") ||
          !check_eq(f.graph.group_count(), 2u, "group_count == 2") ||
          !check_eq(f.graph.group_title(g0), "First", "g0 title") ||
          !check_eq(f.graph.group_title(g1), "Second", "g1 title") ||
          !check_not(f.graph.is_group_collapsed(g0), "g0 starts expanded") ||
          !check_not(f.graph.is_group_dissolved(g0), "g0 not dissolved") ||
          !check_eq(f.graph.group_proxy(g0), INVALID_INDEX, "expanded proxy INVALID_INDEX") ||
          !check_eq(f.graph.node_group(n0), g0, "n0 in g0") ||
          !check_eq(f.graph.node_group(n1), g0, "n1 in g0") ||
          !check_eq(f.graph.node_group(n2), g1, "n2 in g1") ||
          !check_eq(f.graph.node_group(n3), INVALID_GROUP, "n3 ungrouped"))
        return false;

      const Span<const NodeId> gm0 = f.graph.group_members(g0);
      return check_eq(static_cast<u32>(gm0.size()), 2u, "g0 has 2 members") &&
             check_eq(gm0[0], n1, "g0 member order preserved [0]") &&
             check_eq(gm0[1], n0, "g0 member order preserved [1]");
    }

    auto add_group_errors() -> bool
    {
      GroupFixture f;
      const TemplateId tmpl_int = f.library.find("Integer Value");
      const NodeId n0 = f.graph.instantiate(f.library, tmpl_int, 0.0f, 0.0f).unwrap();
      const NodeId n1 = f.graph.instantiate(f.library, tmpl_int, 200.0f, 0.0f).unwrap();
      const NodeId n_rem = f.graph.instantiate(f.library, tmpl_int, 400.0f, 0.0f).unwrap();
      if (!check(f.graph.remove_node(n_rem), "remove n_rem"))
        return false;

      auto r_empty = f.graph.add_group(Span<const NodeId>{}, "Empty");
      if (!check(r_empty.is_err() && r_empty.unwrap_err() == GroupError::Empty, "empty -> Empty"))
        return false;

      const NodeId inv_id[] = {99u};
      auto r_oob = f.graph.add_group(Span<const NodeId>(inv_id, 1u), "OOB");
      if (!check(r_oob.is_err() && r_oob.unwrap_err() == GroupError::InvalidNode, "oob id -> InvalidNode"))
        return false;

      const NodeId inv_sentinel[] = {INVALID_INDEX};
      auto r_sent = f.graph.add_group(Span<const NodeId>(inv_sentinel, 1u), "Sentinel");
      if (!check(r_sent.is_err() && r_sent.unwrap_err() == GroupError::InvalidNode, "INVALID_INDEX -> InvalidNode"))
        return false;

      const NodeId rem_list[] = {n0, n_rem};
      auto r_rem = f.graph.add_group(Span<const NodeId>(rem_list, 2u), "Removed");
      if (!check(r_rem.is_err() && r_rem.unwrap_err() == GroupError::InvalidNode, "removed node -> InvalidNode"))
        return false;

      const NodeId dup_list[] = {n0, n1, n0};
      auto r_dup = f.graph.add_group(Span<const NodeId>(dup_list, 3u), "Dup");
      if (!check(r_dup.is_err() && r_dup.unwrap_err() == GroupError::InvalidNode, "duplicate in list -> InvalidNode"))
        return false;

      const NodeId valid_list[] = {n0};
      auto r_ok = f.graph.add_group(Span<const NodeId>(valid_list, 1u), "G");
      if (!check(r_ok.is_ok(), "add_group n0 succeeds"))
        return false;
      const GroupId g = r_ok.unwrap();

      const NodeId already_list[] = {n1, n0};
      auto r_already = f.graph.add_group(Span<const NodeId>(already_list, 2u), "Overlap");
      if (!check(r_already.is_err() && r_already.unwrap_err() == GroupError::AlreadyGrouped,
                 "grouped member -> AlreadyGrouped"))
        return false;

      if (!check(f.graph.collapse(g), "collapse g"))
        return false;
      const NodeId proxy = f.graph.group_proxy(g);
      const NodeId proxy_list[] = {proxy};
      auto r_proxy = f.graph.add_group(Span<const NodeId>(proxy_list, 1u), "Proxy");
      return check(r_proxy.is_err() && r_proxy.unwrap_err() == GroupError::InvalidNode, "proxy -> InvalidNode") &&
             check_eq(f.graph.group_count(), 1u, "failed add_groups did not add records");
    }

    auto add_group_after_ungroup() -> bool
    {
      GroupFixture f;
      const TemplateId tmpl_int = f.library.find("Integer Value");
      const NodeId n0 = f.graph.instantiate(f.library, tmpl_int, 0.0f, 0.0f).unwrap();
      const NodeId n1 = f.graph.instantiate(f.library, tmpl_int, 200.0f, 0.0f).unwrap();

      const NodeId m0[] = {n0};
      auto r0 = f.graph.add_group(Span<const NodeId>(m0, 1u), "G0");
      if (!check(r0.is_ok(), "add_group G0 succeeds"))
        return false;
      const GroupId g0 = r0.unwrap();
      if (!check(f.graph.ungroup(g0), "ungroup g0") ||
          !check(f.graph.is_group_dissolved(g0), "g0 dissolved") ||
          !check_eq(f.graph.node_group(n0), INVALID_GROUP, "n0 freed"))
        return false;

      const NodeId m1[] = {n0, n1};
      auto r1 = f.graph.add_group(Span<const NodeId>(m1, 2u), "G1");
      return check(r1.is_ok(), "dissolved member may join new group") &&
             check_eq(r1.unwrap(), 1u, "new group id == 1") &&
             check_eq(f.graph.node_group(n0), 1u, "n0 now in g1") &&
             check_eq(f.graph.node_group(n1), 1u, "n1 now in g1");
    }

    auto collapse_proxy_node_and_counts() -> bool
    {
      GroupFixture f;
      ChainSetup s;
      if (!check(build_chain_setup(f.graph, f.library, s), "build chain"))
        return false;

      // Put an error value on an outside node (x0) and an invalid value on an inside node (none has value, so add
      // an Integer Value member with error).
      const NodeId err_member = f.graph.instantiate(f.library, f.library.find("Integer Value"), 450.0f, 300.0f).unwrap();
      f.graph.set_value(err_member, "bad");
      f.graph.set_value(s.x0, "bad_outside");
      if (!check_eq(f.graph.live_node_count(), 10u, "10 live nodes before collapse") ||
          !check_eq(f.graph.live_edge_count(), 8u, "8 live edges before collapse") ||
          !check_eq(f.graph.error_node_count(), 2u, "2 error nodes before collapse"))
        return false;

      const NodeId members[] = {s.a, s.b, s.c, err_member};
      auto rg = f.graph.add_group(Span<const NodeId>(members, 4u), "Chain");
      if (!check(rg.is_ok(), "add_group Chain succeeds"))
        return false;
      const GroupId g = rg.unwrap();

      if (!check(f.graph.collapse(g), "collapse succeeds") ||
          !check(f.graph.is_group_collapsed(g), "group is collapsed"))
        return false;

      for (NodeId m : members)
      {
        if (!check(f.graph.node_state(m) == RecordState::Collapsed, "member state Collapsed") ||
            !check_not(f.graph.is_node_live(m), "member not live"))
          return false;
      }

      const NodeId proxy = f.graph.group_proxy(g);
      if (!check_neq(proxy, INVALID_INDEX, "proxy assigned") ||
          !check(f.graph.is_node_live(proxy), "proxy is live") ||
          !check(f.graph.is_proxy_node(proxy), "is_proxy_node") ||
          !check(f.graph.node_kind(proxy) == NodeKind::Group, "proxy NodeKind::Group") ||
          !check_eq(f.graph.node_group(proxy), g, "node_group(proxy) == g") ||
          !check_eq(f.graph.node_title(proxy), "Chain", "proxy title matches group") ||
          !check_eq(f.graph.scene().cards[proxy].header_rgba, GROUP_HEADER_RGBA, "proxy header GROUP_HEADER_RGBA"))
        return false;

      // Live counts exclude Collapsed records and proxies.
      if (!check_eq(f.graph.live_node_count(), 6u, "6 outside live nodes only") ||
          !check_eq(f.graph.live_edge_count(), 1u, "only e_outside counted in live_edge_count") ||
          !check_eq(f.graph.error_node_count(), 1u, "only outside error node counted"))
        return false;

      // Proxy top-left = min corner of members: a at (100,200), b at (400,100), c at (700,150), err at (450,300) -> (100,100).
      // Boundary pins: A in "" (exec), A in "Condition" (bool), B in "First Index" (int), C out "Completed" (exec) -> 3 in, 1 out.
      const Aabb2D pr = f.graph.node_rect(proxy);
      const f32 expected_h = compute_node_height(3u, 1u, false);
      return check_approx(pr.min_x, 100.0f, "proxy min_x == 100") &&
             check_approx(pr.min_y, 100.0f, "proxy min_y == 100") &&
             check_approx(pr.max_x - pr.min_x, NODE_WIDTH, "proxy width == NODE_WIDTH") &&
             check_approx(pr.max_y - pr.min_y, expected_h, "proxy height matches boundary pin rows");
    }

    auto collapse_proxy_pins_and_edges() -> bool
    {
      GroupFixture f;
      ChainSetup s;
      if (!check(build_chain_setup(f.graph, f.library, s), "build chain"))
        return false;

      const NodeId members[] = {s.a, s.b, s.c};
      auto rg = f.graph.add_group(Span<const NodeId>(members, 3u), "Chain");
      if (!check(rg.is_ok(), "add_group Chain succeeds"))
        return false;
      const GroupId g = rg.unwrap();
      if (!check(f.graph.collapse(g), "collapse succeeds"))
        return false;

      const NodeId proxy = f.graph.group_proxy(g);
      if (!check_eq(f.graph.node_pin_count(proxy), 4u, "4 boundary pins on proxy"))
        return false;

      const PinId a_in_exec = f.graph.node_input(s.a, 0u);
      const PinId a_in_cond = f.graph.node_input(s.a, 1u);
      const PinId b_in_first = f.graph.node_input(s.b, 1u);
      const PinId c_out_comp = f.graph.node_output(s.c, 2u);

      const PinId pp0 = f.graph.node_pin(proxy, 0u);
      const PinId pp1 = f.graph.node_pin(proxy, 1u);
      const PinId pp2 = f.graph.node_pin(proxy, 2u);
      const PinId pp3 = f.graph.node_pin(proxy, 3u);

      if (!check_eq(f.graph.pin_name(pp0), "A", "empty pin name becomes member title only") ||
          !check(f.graph.pin_direction(pp0) == PinDirection::Input, "pp0 Input") ||
          !check_eq(f.graph.pin_type(pp0), EXEC_TYPE, "pp0 exec") ||
          !check_eq(f.graph.proxy_pin_source(pp0), a_in_exec, "pp0 source") ||

          !check_eq(f.graph.pin_name(pp1), "A: Condition", "pp1 name") ||
          !check(f.graph.pin_direction(pp1) == PinDirection::Input, "pp1 Input") ||
          !check_eq(f.graph.pin_type(pp1), f.types.find("boolean"), "pp1 boolean") ||
          !check_eq(f.graph.proxy_pin_source(pp1), a_in_cond, "pp1 source") ||

          !check_eq(f.graph.pin_name(pp2), "B: First Index", "pp2 name") ||
          !check(f.graph.pin_direction(pp2) == PinDirection::Input, "pp2 Input") ||
          !check_eq(f.graph.pin_type(pp2), f.types.find("integer"), "pp2 integer") ||
          !check_eq(f.graph.proxy_pin_source(pp2), b_in_first, "pp2 source") ||

          !check_eq(f.graph.pin_name(pp3), "C: Completed", "pp3 name") ||
          !check(f.graph.pin_direction(pp3) == PinDirection::Output, "pp3 Output") ||
          !check_eq(f.graph.pin_type(pp3), EXEC_TYPE, "pp3 exec") ||
          !check_eq(f.graph.proxy_pin_source(pp3), c_out_comp, "pp3 source"))
        return false;

      // Non-proxy pin maps to itself.
      const PinId d_int_out = f.graph.node_output(s.d_int, 0u);
      if (!check_eq(f.graph.proxy_pin_source(d_int_out), d_int_out, "non-proxy pin_source returns self"))
        return false;

      // Internal edges are Collapsed and hidden.
      if (!check(f.graph.edge_state(s.e_ab_exec) == RecordState::Collapsed, "e_ab_exec Collapsed") ||
          !check(f.graph.edge_state(s.e_bc_exec) == RecordState::Collapsed, "e_bc_exec Collapsed") ||
          !check(f.graph.edge_state(s.e_bc_data) == RecordState::Collapsed, "e_bc_data Collapsed") ||
          !check_not(f.graph.is_edge_live(s.e_ab_exec), "e_ab_exec not live") ||
          !check_not(f.graph.is_edge_live(s.e_bc_exec), "e_bc_exec not live") ||
          !check_not(f.graph.is_edge_live(s.e_bc_data), "e_bc_data not live"))
        return false;

      // Boundary edges are Collapsed and replaced by live proxy edges.
      if (!check(f.graph.edge_state(s.e_d_int_b) == RecordState::Collapsed, "e_d_int_b Collapsed") ||
          !check_not(f.graph.is_edge_live(s.e_d_int_b), "e_d_int_b not live") ||
          !check(f.graph.edge_state(s.e_c_e_exec) == RecordState::Collapsed, "e_c_e_exec Collapsed") ||
          !check_not(f.graph.is_edge_live(s.e_c_e_exec), "e_c_e_exec not live"))
        return false;

      Vec<EdgeId> pe_in;
      f.graph.pin_edges(pp2, pe_in);
      if (!check_eq(static_cast<u32>(pe_in.size()), 1u, "pp2 has 1 proxy edge") ||
          !check(f.graph.is_edge_live(pe_in[0]), "proxy edge in live") ||
          !check(f.graph.is_proxy_edge(pe_in[0]), "is_proxy_edge true") ||
          !check_eq(f.graph.edge_source(pe_in[0]), d_int_out, "proxy edge source is D_int out") ||
          !check_eq(f.graph.edge_target(pe_in[0]), pp2, "proxy edge target is pp2"))
        return false;

      Vec<EdgeId> pe_out;
      f.graph.pin_edges(pp3, pe_out);
      const PinId e_out_in = f.graph.node_input(s.e_out, 0u);
      return check_eq(static_cast<u32>(pe_out.size()), 1u, "pp3 has 1 proxy edge") &&
             check(f.graph.is_edge_live(pe_out[0]), "proxy edge out live") &&
             check(f.graph.is_proxy_edge(pe_out[0]), "is_proxy_edge out true") &&
             check_eq(f.graph.edge_source(pe_out[0]), pp3, "proxy edge source is pp3") &&
             check_eq(f.graph.edge_target(pe_out[0]), e_out_in, "proxy edge target is E in") &&
             check_eq(f.graph.live_edge_count(), 1u, "live_edge_count excludes proxy edges");
    }

    auto collapse_errors() -> bool
    {
      GroupFixture f;
      const TemplateId tmpl_int = f.library.find("Integer Value");
      const NodeId n0 = f.graph.instantiate(f.library, tmpl_int, 0.0f, 0.0f).unwrap();
      const NodeId n1 = f.graph.instantiate(f.library, tmpl_int, 200.0f, 0.0f).unwrap();

      if (!check_not(f.graph.collapse(0u), "invalid id 0 -> false") ||
          !check_not(f.graph.collapse(INVALID_GROUP), "INVALID_GROUP -> false"))
        return false;

      const NodeId m0[] = {n0};
      auto r0 = f.graph.add_group(Span<const NodeId>(m0, 1u), "G0");
      if (!check(r0.is_ok(), "add_group G0 succeeds"))
        return false;
      const GroupId g0 = r0.unwrap();
      if (!check(f.graph.collapse(g0), "first collapse succeeds") ||
          !check_not(f.graph.collapse(g0), "already collapsed -> false"))
        return false;

      if (!check(f.graph.ungroup(g0), "ungroup g0") ||
          !check_not(f.graph.collapse(g0), "dissolved -> false"))
        return false;

      const NodeId m1[] = {n1};
      auto r1 = f.graph.add_group(Span<const NodeId>(m1, 1u), "G1");
      if (!check(r1.is_ok(), "add_group G1 succeeds"))
        return false;
      const GroupId g1 = r1.unwrap();
      return check(f.graph.remove_node(n1), "remove lone member") &&
             check_not(f.graph.collapse(g1), "no live member -> false");
    }

    auto expand_restores_graph_and_reuses_proxy() -> bool
    {
      GroupFixture f;
      ChainSetup s;
      if (!check(build_chain_setup(f.graph, f.library, s), "build chain"))
        return false;

      const NodeId m_dead = f.graph.instantiate(f.library, f.library.find("Integer Value"), 200.0f, 300.0f).unwrap();
      const NodeId members[] = {s.a, s.b, s.c, m_dead};
      auto rg = f.graph.add_group(Span<const NodeId>(members, 4u), "G");
      if (!check(rg.is_ok(), "add_group G succeeds"))
        return false;
      const GroupId g = rg.unwrap();
      if (!check(f.graph.remove_node(m_dead), "remove m_dead while expanded"))
        return false;

      const u32 orig_live_nodes = f.graph.live_node_count();
      const u32 orig_live_edges = f.graph.live_edge_count();

      if (!check_not(f.graph.expand(g), "expand while expanded -> false") ||
          !check_not(f.graph.expand(INVALID_GROUP), "expand invalid -> false"))
        return false;

      if (!check(f.graph.collapse(g), "first collapse"))
        return false;
      const NodeId proxy1 = f.graph.group_proxy(g);
      const PinId pp2 = f.graph.node_pin(proxy1, 2u);
      Vec<EdgeId> pe;
      f.graph.pin_edges(pp2, pe);
      if (!check_eq(static_cast<u32>(pe.size()), 1u, "pp2 proxy edge present"))
        return false;
      const EdgeId proxy_edge1 = pe[0];

      if (!check(f.graph.expand(g), "expand succeeds") ||
          !check_not(f.graph.is_group_collapsed(g), "not collapsed after expand") ||
          !check_eq(f.graph.group_proxy(g), INVALID_INDEX, "group_proxy INVALID_INDEX while expanded") ||
          !check_not(f.graph.is_node_live(proxy1), "proxy hidden on expand") ||
          !check_not(f.graph.is_edge_live(proxy_edge1), "proxy edge hidden on expand"))
        return false;

      if (!check(f.graph.node_state(s.a) == RecordState::Live && f.graph.is_node_live(s.a), "a live") ||
          !check(f.graph.node_state(s.b) == RecordState::Live && f.graph.is_node_live(s.b), "b live") ||
          !check(f.graph.node_state(s.c) == RecordState::Live && f.graph.is_node_live(s.c), "c live") ||
          !check(f.graph.node_state(m_dead) == RecordState::Removed && !f.graph.is_node_live(m_dead),
                 "removed member stays Removed") ||
          !check(f.graph.edge_state(s.e_ab_exec) == RecordState::Live && f.graph.is_edge_live(s.e_ab_exec),
                 "internal edge live") ||
          !check(f.graph.edge_state(s.e_d_int_b) == RecordState::Live && f.graph.is_edge_live(s.e_d_int_b),
                 "boundary edge live") ||
          !check_eq(f.graph.live_node_count(), orig_live_nodes, "live_node_count restored") ||
          !check_eq(f.graph.live_edge_count(), orig_live_edges, "live_edge_count restored"))
        return false;

      // Collapse again with same boundary -> reuses proxy1.
      if (!check(f.graph.collapse(g), "second collapse") ||
          !check_eq(f.graph.group_proxy(g), proxy1, "same boundary reuses proxy NodeId"))
        return false;

      // Expand, add a new boundary edge (x0 -> B.Last Index), collapse again -> new proxy.
      if (!check(f.graph.expand(g), "second expand") ||
          !check(f.graph.connect(f.graph.node_output(s.x0, 0u), f.graph.node_input(s.b, 2u)).is_ok(),
                 "connect new boundary edge") ||
          !check(f.graph.collapse(g), "third collapse"))
        return false;

      const NodeId proxy2 = f.graph.group_proxy(g);
      return check_neq(proxy2, INVALID_INDEX, "new proxy valid") &&
             check_neq(proxy2, proxy1, "changed boundary creates new proxy");
    }

    auto proxy_and_collapsed_restrictions() -> bool
    {
      GroupFixture f;
      ChainSetup s;
      if (!check(build_chain_setup(f.graph, f.library, s), "build chain"))
        return false;

      const NodeId m_dead = f.graph.instantiate(f.library, f.library.find("Integer Value"), 0.0f, 400.0f).unwrap();
      const NodeId members[] = {s.a, s.b, s.c, m_dead};
      auto rg = f.graph.add_group(Span<const NodeId>(members, 4u), "G");
      if (!check(rg.is_ok(), "add_group G succeeds"))
        return false;
      const GroupId g = rg.unwrap();
      if (!check(f.graph.remove_node(m_dead), "remove m_dead") ||
          !check(f.graph.collapse(g), "collapse g"))
        return false;

      const NodeId proxy = f.graph.group_proxy(g);
      const PinId proxy_out_pin = f.graph.node_pin(proxy, 3u); // C: Completed (exec output)
      const PinId outside_exec_in = f.graph.node_input(s.x1, 0u);

      auto r_conn = f.graph.connect(proxy_out_pin, outside_exec_in);
      if (!check(r_conn.is_err() && r_conn.unwrap_err() == GraphError::GroupPin, "connect on proxy pin -> GroupPin") ||
          !check_not(f.graph.can_connect(proxy_out_pin, outside_exec_in), "can_connect false on proxy pin") ||
          !check_not(f.graph.can_connect_replacing(proxy_out_pin, outside_exec_in),
                     "can_connect_replacing false on proxy pin"))
        return false;

      Vec<EdgeId> pe;
      f.graph.pin_edges(proxy_out_pin, pe);
      if (!check_eq(static_cast<u32>(pe.size()), 1u, "proxy_out_pin has 1 proxy edge"))
        return false;
      const EdgeId proxy_edge = pe[0];

      return check_not(f.graph.remove_node(s.a), "remove_node on Collapsed member -> false") &&
             check_not(f.graph.remove_edge(s.e_ab_exec), "remove_edge on Collapsed internal edge -> false") &&
             check_not(f.graph.remove_edge(s.e_c_e_exec), "remove_edge on Collapsed boundary edge -> false") &&
             check_not(f.graph.restore_node(m_dead), "restore_node on Removed member while collapsed -> false") &&
             check_not(f.graph.remove_node(proxy), "remove_node on proxy -> false") &&
             check_not(f.graph.restore_node(proxy), "restore_node on proxy -> false") &&
             check_not(f.graph.set_value(proxy, "1"), "set_value on proxy -> false") &&
             check_not(f.graph.set_node_title(proxy, "X"), "set_node_title on proxy -> false") &&
             check_not(f.graph.remove_edge(proxy_edge), "remove_edge on proxy edge -> false") &&
             check_not(f.graph.restore_edge(proxy_edge), "restore_edge on proxy edge -> false");
    }

    auto move_proxy_moves_members() -> bool
    {
      GroupFixture f;
      const TemplateId tmpl_int = f.library.find("Integer Value");
      const NodeId n0 = f.graph.instantiate(f.library, tmpl_int, 100.0f, 200.0f).unwrap();
      const NodeId n1 = f.graph.instantiate(f.library, tmpl_int, 300.0f, 150.0f).unwrap();

      const NodeId members[] = {n0, n1};
      auto rg = f.graph.add_group(Span<const NodeId>(members, 2u), "MoveG");
      if (!check(rg.is_ok(), "add_group MoveG succeeds"))
        return false;
      const GroupId g = rg.unwrap();
      if (!check(f.graph.collapse(g), "collapse"))
        return false;

      const NodeId proxy = f.graph.group_proxy(g);
      const Aabb2D pr_before = f.graph.node_rect(proxy);
      const f32 dx = 45.0f;
      const f32 dy = -30.0f;
      if (!check(f.graph.move_node(proxy, pr_before.min_x + dx, pr_before.min_y + dy), "move_node on proxy"))
        return false;

      const Aabb2D pr_after = f.graph.node_rect(proxy);
      if (!check_approx(pr_after.min_x, pr_before.min_x + dx, "proxy moved in x") ||
          !check_approx(pr_after.min_y, pr_before.min_y + dy, "proxy moved in y"))
        return false;

      if (!check(f.graph.expand(g), "expand after moving proxy"))
        return false;

      const Aabb2D r0 = f.graph.node_rect(n0);
      const Aabb2D r1 = f.graph.node_rect(n1);
      return check_approx(r0.min_x, 100.0f + dx, "n0 min_x moved by dx") &&
             check_approx(r0.min_y, 200.0f + dy, "n0 min_y moved by dy") &&
             check_approx(r1.min_x, 300.0f + dx, "n1 min_x moved by dx") &&
             check_approx(r1.min_y, 150.0f + dy, "n1 min_y moved by dy");
    }

    auto ungroup_and_regroup() -> bool
    {
      GroupFixture f;
      const TemplateId tmpl_int = f.library.find("Integer Value");
      const NodeId n0 = f.graph.instantiate(f.library, tmpl_int, 0.0f, 0.0f).unwrap();
      const NodeId n1 = f.graph.instantiate(f.library, tmpl_int, 200.0f, 0.0f).unwrap();

      const NodeId members[] = {n0, n1};
      auto rg = f.graph.add_group(Span<const NodeId>(members, 2u), "G");
      if (!check(rg.is_ok(), "add_group G succeeds"))
        return false;
      const GroupId g = rg.unwrap();
      if (!check(f.graph.collapse(g), "collapse"))
        return false;
      const NodeId proxy = f.graph.group_proxy(g);

      if (!check(f.graph.ungroup(g), "ungroup on collapsed group") ||
          !check(f.graph.is_group_dissolved(g), "group dissolved") ||
          !check_not(f.graph.is_group_collapsed(g), "not collapsed after ungroup") ||
          !check_eq(f.graph.group_proxy(g), INVALID_INDEX, "proxy INVALID_INDEX") ||
          !check_not(f.graph.is_node_live(proxy), "proxy hidden") ||
          !check(f.graph.is_node_live(n0) && f.graph.is_node_live(n1), "members live again") ||
          !check_eq(f.graph.node_group(n0), INVALID_GROUP, "n0 ungrouped") ||
          !check_eq(f.graph.node_group(n1), INVALID_GROUP, "n1 ungrouped"))
        return false;

      if (!check_not(f.graph.ungroup(g), "ungroup twice -> false") ||
          !check_not(f.graph.ungroup(INVALID_GROUP), "ungroup invalid -> false"))
        return false;

      if (!check(f.graph.regroup(g), "regroup succeeds") ||
          !check_not(f.graph.is_group_dissolved(g), "no longer dissolved") ||
          !check_not(f.graph.is_group_collapsed(g), "regroup comes back expanded") ||
          !check_eq(f.graph.node_group(n0), g, "n0 back in g") ||
          !check_eq(f.graph.node_group(n1), g, "n1 back in g") ||
          !check_not(f.graph.regroup(g), "regroup on non-dissolved -> false"))
        return false;

      // Dissolve again, let n0 join another group, then regroup(g) must fail.
      if (!check(f.graph.ungroup(g), "ungroup g second time"))
        return false;
      const NodeId other[] = {n0};
      auto rg2 = f.graph.add_group(Span<const NodeId>(other, 1u), "Other");
      if (!check(rg2.is_ok(), "add_group Other succeeds"))
        return false;
      const GroupId g2 = rg2.unwrap();
      return check_not(f.graph.regroup(g), "regroup fails when member joined another group") &&
             check(f.graph.is_group_dissolved(g), "g stays dissolved") &&
             check_eq(f.graph.node_group(n0), g2, "n0 stays in g2");
    }

    auto set_group_title() -> bool
    {
      GroupFixture f;
      const TemplateId tmpl_int = f.library.find("Integer Value");
      const NodeId n0 = f.graph.instantiate(f.library, tmpl_int, 0.0f, 0.0f).unwrap();
      const NodeId m[] = {n0};
      auto rg = f.graph.add_group(Span<const NodeId>(m, 1u), "Old");
      if (!check(rg.is_ok(), "add_group Old succeeds"))
        return false;
      const GroupId g = rg.unwrap();

      if (!check(f.graph.collapse(g), "collapse g"))
        return false;
      const NodeId proxy = f.graph.group_proxy(g);

      if (!check(f.graph.set_group_title(g, "New"), "set_group_title while collapsed") ||
          !check_eq(f.graph.group_title(g), "New", "group_title updated") ||
          !check_eq(f.graph.node_title(proxy), "New", "live proxy retitled"))
        return false;

      if (!check(f.graph.expand(g), "expand g") ||
          !check(f.graph.set_group_title(g, "Later"), "set_group_title while expanded") ||
          !check_eq(f.graph.group_title(g), "Later", "group_title updated while expanded") ||
          !check(f.graph.collapse(g), "re-collapse g") ||
          !check_eq(f.graph.node_title(f.graph.group_proxy(g)), "Later", "reused proxy retitled"))
        return false;

      if (!check(f.graph.ungroup(g), "ungroup g"))
        return false;
      return check_not(f.graph.set_group_title(g, "Dead"), "dissolved set_group_title -> false") &&
             check_not(f.graph.set_group_title(INVALID_GROUP, "X"), "invalid set_group_title -> false");
    }

    auto two_collapsed_groups_proxy_edge() -> bool
    {
      GroupFixture f;
      const NodeId a = f.graph.instantiate(f.library, f.library.find("Integer Value"), 0.0f, 0.0f).unwrap();
      const NodeId b = f.graph.instantiate(f.library, f.library.find("For Loop"), 400.0f, 0.0f).unwrap();
      const EdgeId real_e = f.graph.connect(f.graph.node_output(a, 0u), f.graph.node_input(b, 1u)).unwrap();

      const NodeId ma[] = {a};
      const NodeId mb[] = {b};
      auto rga = f.graph.add_group(Span<const NodeId>(ma, 1u), "GA");
      auto rgb = f.graph.add_group(Span<const NodeId>(mb, 1u), "GB");
      if (!check(rga.is_ok() && rgb.is_ok(), "add_group GA and GB succeed"))
        return false;
      const GroupId ga = rga.unwrap();
      const GroupId gb = rgb.unwrap();

      if (!check(f.graph.collapse(ga), "collapse ga") ||
          !check(f.graph.collapse(gb), "collapse gb"))
        return false;

      const NodeId pa = f.graph.group_proxy(ga);
      const NodeId pb = f.graph.group_proxy(gb);
      if (!check_neq(pa, INVALID_INDEX, "pa valid") ||
          !check_neq(pb, INVALID_INDEX, "pb valid") ||
          !check_eq(f.graph.node_pin_count(pa), 1u, "pa has 1 pin") ||
          !check_eq(f.graph.node_pin_count(pb), 1u, "pb has 1 pin") ||
          !check(f.graph.edge_state(real_e) == RecordState::Collapsed, "real_e Collapsed") ||
          !check_not(f.graph.is_edge_live(real_e), "real_e not live"))
        return false;

      const PinId ppa = f.graph.node_pin(pa, 0u);
      const PinId ppb = f.graph.node_pin(pb, 0u);
      Vec<EdgeId> edges_a;
      Vec<EdgeId> edges_b;
      f.graph.pin_edges(ppa, edges_a);
      f.graph.pin_edges(ppb, edges_b);
      return check_eq(static_cast<u32>(edges_a.size()), 1u, "ppa has 1 edge") &&
             check_eq(static_cast<u32>(edges_b.size()), 1u, "ppb has 1 edge") &&
             check_eq(edges_a[0], edges_b[0], "same proxy edge joins pa and pb") &&
             check(f.graph.is_edge_live(edges_a[0]), "proxy edge is live") &&
             check(f.graph.is_proxy_edge(edges_a[0]), "is_proxy_edge true") &&
             check_eq(f.graph.edge_source(edges_a[0]), ppa, "source is ppa") &&
             check_eq(f.graph.edge_target(edges_a[0]), ppb, "target is ppb") &&
             check_eq(f.graph.live_edge_count(), 0u, "live_edge_count == 0");
    }

    auto replace_group_member() -> bool
    {
      GroupFixture f;
      const TemplateId tmpl_int = f.library.find("Integer Value");
      const NodeId a = f.graph.instantiate(f.library, tmpl_int, 0.0f, 0.0f).unwrap();
      const NodeId b = f.graph.instantiate(f.library, tmpl_int, 200.0f, 0.0f).unwrap();
      const NodeId c = f.graph.instantiate(f.library, tmpl_int, 400.0f, 0.0f).unwrap();
      const NodeId d = f.graph.instantiate(f.library, tmpl_int, 600.0f, 0.0f).unwrap();
      const NodeId rem = f.graph.instantiate(f.library, tmpl_int, 800.0f, 0.0f).unwrap();
      (void)f.graph.remove_node(rem);

      const NodeId mg1[] = {a, b};
      auto rg1 = f.graph.add_group(Span<const NodeId>(mg1, 2u), "G1");
      const NodeId mg2[] = {d};
      auto rg2 = f.graph.add_group(Span<const NodeId>(mg2, 1u), "G2");
      if (!check(rg1.is_ok() && rg2.is_ok(), "add_group G1 and G2 succeed"))
        return false;
      const GroupId g1 = rg1.unwrap();
      const GroupId g2 = rg2.unwrap();
      (void)g2;

      if (!check(f.graph.collapse(g1), "collapse g1") ||
          !check_not(f.graph.replace_group_member(a, c), "fails while collapsed"))
        return false;

      if (!check(f.graph.expand(g1), "expand g1") ||
          !check_not(f.graph.replace_group_member(a, d), "fails if replacement already grouped") ||
          !check_not(f.graph.replace_group_member(a, rem), "fails if replacement removed") ||
          !check_not(f.graph.replace_group_member(a, INVALID_INDEX), "fails if replacement invalid") ||
          !check_not(f.graph.replace_group_member(c, rem), "fails if old_member ungrouped"))
        return false;

      if (!check(f.graph.replace_group_member(a, c), "replace_group_member succeeds while expanded") ||
          !check_eq(f.graph.node_group(a), INVALID_GROUP, "old member ungrouped") ||
          !check_eq(f.graph.node_group(c), g1, "replacement joined g1"))
        return false;

      const Span<const NodeId> members_after = f.graph.group_members(g1);
      if (!check_eq(static_cast<u32>(members_after.size()), 2u, "2 members") ||
          !check_eq(members_after[0], c, "replacement at old position 0") ||
          !check_eq(members_after[1], b, "other member kept at 1"))
        return false;

      return check(f.graph.ungroup(g1), "dissolve g1") &&
             check_not(f.graph.replace_group_member(c, a), "fails when dissolved");
    }

    auto editor_group_selection() -> bool
    {
      GroupFixture f;
      const TemplateId tmpl_int = f.library.find("Integer Value");
      const NodeId n0 = f.graph.instantiate(f.library, tmpl_int, 0.0f, 0.0f).unwrap();
      const NodeId n1 = f.graph.instantiate(f.library, tmpl_int, 250.0f, 0.0f).unwrap();

      (void)f.editor.pointer_down(90.0f, 10.0f, false);
      f.editor.pointer_up(90.0f, 10.0f);
      (void)f.editor.pointer_down(340.0f, 10.0f, true);

      const GroupId g = f.editor.group_selection("Grp");
      if (!check_neq(g, INVALID_GROUP, "group_selection returns valid GroupId") ||
          !check(f.graph.is_group_collapsed(g), "group collapsed") ||
          !check_not(f.graph.is_group_dissolved(g), "group active"))
        return false;

      const NodeId proxy = f.graph.group_proxy(g);
      const auto &sc = f.graph.scene();
      if (!check_neq(proxy, INVALID_INDEX, "proxy valid") ||
          !check(f.graph.is_node_live(proxy), "proxy live") ||
          !check_eq(static_cast<u32>(sc.selection.size()), 1u, "only 1 node selected") ||
          !check_eq(sc.selection[0], proxy, "proxy selected") ||
          !check_eq(sc.primary, proxy, "proxy is primary"))
        return false;

      const Edit *e = f.history.peek_undo();
      if (!check_eq(f.history.undo_count(), 1u, "1 edit recorded") ||
          !check(e != nullptr && e->kind == EditKind::Group, "EditKind::Group") ||
          !check_eq(e->group, g, "edit.group == g"))
        return false;

      if (!check(f.editor.undo(), "undo group_selection") ||
          !check(f.graph.is_group_dissolved(g), "group dissolved on undo") ||
          !check(f.graph.is_node_live(n0) && f.graph.is_node_live(n1), "members live on undo") ||
          !check_eq(f.graph.node_group(n0), INVALID_GROUP, "n0 ungrouped on undo"))
        return false;

      return check(f.editor.redo(), "redo group_selection") &&
             check_not(f.graph.is_group_dissolved(g), "group active on redo") &&
             check(f.graph.is_group_collapsed(g), "group collapsed on redo") &&
             check_eq(f.graph.node_group(n0), g, "same GroupId restored on redo") &&
             check_neq(f.graph.group_proxy(g), INVALID_INDEX, "proxy live on redo");
    }

    auto editor_group_selection_empty() -> bool
    {
      GroupFixture f;
      if (!check_eq(f.editor.group_selection("Empty"), INVALID_GROUP, "empty selection -> INVALID_GROUP") ||
          !check_eq(f.history.undo_count(), 0u, "nothing recorded") ||
          !check_eq(f.graph.group_count(), 0u, "no group created"))
        return false;

      // Selecting only a proxy node should also skip proxies -> empty -> INVALID_GROUP.
      const NodeId n0 = f.graph.instantiate(f.library, f.library.find("Integer Value"), 0.0f, 0.0f).unwrap();
      f.graph.scene().select_only(n0);
      const GroupId g = f.editor.group_selection("G");
      if (!check_neq(g, INVALID_GROUP, "first group succeeds"))
        return false;
      const NodeId proxy = f.graph.group_proxy(g);
      f.graph.scene().select_only(proxy);

      return check_eq(f.editor.group_selection("ProxyOnly"), INVALID_GROUP, "proxy-only selection -> INVALID_GROUP") &&
             check_eq(f.history.undo_count(), 1u, "still only 1 edit recorded") &&
             check_eq(f.graph.group_count(), 1u, "still only 1 group");
    }

    auto editor_toggle_group() -> bool
    {
      GroupFixture f;
      const TemplateId tmpl_int = f.library.find("Integer Value");
      const NodeId n0 = f.graph.instantiate(f.library, tmpl_int, 0.0f, 0.0f).unwrap();
      const NodeId n1 = f.graph.instantiate(f.library, tmpl_int, 250.0f, 0.0f).unwrap();

      if (!check_not(f.editor.toggle_group(n1), "toggle on ungrouped node -> false") ||
          !check_not(f.editor.toggle_group(INVALID_INDEX), "toggle on INVALID_INDEX -> false") ||
          !check_eq(f.history.undo_count(), 0u, "failed toggles record nothing"))
        return false;

      f.graph.scene().select_only(n0);
      const GroupId g = f.editor.group_selection("G");
      if (!check_neq(g, INVALID_GROUP, "group_selection succeeds"))
        return false;
      const NodeId proxy = f.graph.group_proxy(g);

      // Toggle on proxy -> expands.
      if (!check(f.editor.toggle_group(proxy), "toggle_group on proxy expands") ||
          !check_not(f.graph.is_group_collapsed(g), "group expanded") ||
          !check_eq(f.history.undo_count(), 2u, "Expand recorded"))
        return false;
      const Edit *e_exp = f.history.peek_undo();
      if (!check(e_exp != nullptr && e_exp->kind == EditKind::Expand, "EditKind::Expand") ||
          !check_eq(e_exp->group, g, "Expand edit group"))
        return false;

      if (!check(f.editor.undo(), "undo Expand") ||
          !check(f.graph.is_group_collapsed(g), "collapsed after undo Expand") ||
          !check(f.editor.redo(), "redo Expand") ||
          !check_not(f.graph.is_group_collapsed(g), "expanded after redo Expand"))
        return false;

      // Toggle on live member of expanded group -> collapses.
      if (!check(f.editor.toggle_group(n0), "toggle_group on member collapses") ||
          !check(f.graph.is_group_collapsed(g), "group collapsed") ||
          !check_eq(f.history.undo_count(), 3u, "Collapse recorded"))
        return false;
      const Edit *e_col = f.history.peek_undo();
      if (!check(e_col != nullptr && e_col->kind == EditKind::Collapse, "EditKind::Collapse") ||
          !check_eq(e_col->group, g, "Collapse edit group"))
        return false;

      return check(f.editor.undo(), "undo Collapse") &&
             check_not(f.graph.is_group_collapsed(g), "expanded after undo Collapse") &&
             check(f.editor.redo(), "redo Collapse") &&
             check(f.graph.is_group_collapsed(g), "collapsed after redo Collapse");
    }

    auto editor_ungroup() -> bool
    {
      GroupFixture f;
      const TemplateId tmpl_int = f.library.find("Integer Value");
      const NodeId n0 = f.graph.instantiate(f.library, tmpl_int, 0.0f, 0.0f).unwrap();
      const NodeId n1 = f.graph.instantiate(f.library, tmpl_int, 250.0f, 0.0f).unwrap();

      if (!check_not(f.editor.ungroup(n1), "ungroup on ungrouped -> false") ||
          !check_eq(f.history.undo_count(), 0u, "nothing recorded"))
        return false;

      f.graph.scene().select_only(n0);
      const GroupId g = f.editor.group_selection("G");
      if (!check_neq(g, INVALID_GROUP, "group_selection succeeds"))
        return false;
      const NodeId proxy = f.graph.group_proxy(g);

      // Ungroup on proxy (was collapsed).
      if (!check(f.editor.ungroup(proxy), "ungroup on proxy") ||
          !check(f.graph.is_group_dissolved(g), "dissolved"))
        return false;
      const Edit *eu1 = f.history.peek_undo();
      if (!check(eu1 != nullptr && eu1->kind == EditKind::Ungroup, "EditKind::Ungroup") ||
          !check_eq(eu1->group, g, "edit.group == g") ||
          !check(eu1->was_collapsed, "was_collapsed true"))
        return false;

      if (!check(f.editor.undo(), "undo Ungroup (was collapsed)") ||
          !check_not(f.graph.is_group_dissolved(g), "active again") ||
          !check(f.graph.is_group_collapsed(g), "collapsed state restored on undo") ||
          !check(f.editor.redo(), "redo Ungroup") ||
          !check(f.graph.is_group_dissolved(g), "dissolved on redo"))
        return false;

      // Undo back to collapsed, expand, then ungroup on member (was_collapsed == false).
      if (!check(f.editor.undo(), "undo back to collapsed") ||
          !check(f.editor.toggle_group(f.graph.group_proxy(g)), "expand"))
        return false;

      if (!check(f.editor.ungroup(n0), "ungroup on member while expanded") ||
          !check(f.graph.is_group_dissolved(g), "dissolved"))
        return false;
      const Edit *eu2 = f.history.peek_undo();
      if (!check(eu2 != nullptr && eu2->kind == EditKind::Ungroup, "EditKind::Ungroup 2") ||
          !check_not(eu2->was_collapsed, "was_collapsed false"))
        return false;

      return check(f.editor.undo(), "undo Ungroup (was expanded)") &&
             check_not(f.graph.is_group_dissolved(g), "active again") &&
             check_not(f.graph.is_group_collapsed(g), "stays expanded on undo");
    }

    auto editor_delete_selection_skips_proxy() -> bool
    {
      GroupFixture f;
      const TemplateId tmpl_int = f.library.find("Integer Value");
      const NodeId n0 = f.graph.instantiate(f.library, tmpl_int, 0.0f, 0.0f).unwrap();
      const NodeId n1 = f.graph.instantiate(f.library, tmpl_int, 250.0f, 0.0f).unwrap();

      f.graph.scene().select_only(n0);
      const GroupId g = f.editor.group_selection("G");
      if (!check_neq(g, INVALID_GROUP, "group_selection succeeds"))
        return false;
      const NodeId proxy = f.graph.group_proxy(g);

      // Proxy is currently the only selected node.
      if (!check_not(f.editor.delete_selection(), "delete_selection with only proxy -> false") ||
          !check(f.graph.is_node_live(proxy), "proxy still live") ||
          !check_eq(f.history.undo_count(), 1u, "no edit recorded"))
        return false;

      // Multi-select proxy and n1 -> only n1 is deleted.
      (void)f.editor.pointer_down(340.0f, 10.0f, true);
      if (!check(f.editor.delete_selection(), "delete_selection removes n1") ||
          !check_not(f.graph.is_node_live(n1), "n1 removed") ||
          !check(f.graph.is_node_live(proxy), "proxy still live"))
        return false;

      const Edit *e = f.history.peek_undo();
      return check(e != nullptr && e->kind == EditKind::RemoveNodes, "EditKind::RemoveNodes") &&
             check_eq(static_cast<u32>(e->nodes.size()), 1u, "only n1 in RemoveNodes") &&
             check_eq(e->nodes[0], n1, "deleted node is n1");
    }

    auto editor_pick_proxy_pin_returns_node() -> bool
    {
      GroupFixture f;
      const NodeId a = f.graph.instantiate(f.library, f.library.find("Integer Value"), 0.0f, 0.0f).unwrap();
      const NodeId b = f.graph.instantiate(f.library, f.library.find("For Loop"), 400.0f, 0.0f).unwrap();
      (void)f.graph.connect(f.graph.node_output(a, 0u), f.graph.node_input(b, 1u)).unwrap();

      f.graph.scene().select_only(a);
      const GroupId g = f.editor.group_selection("G");
      if (!check_neq(g, INVALID_GROUP, "group_selection succeeds"))
        return false;
      const NodeId proxy = f.graph.group_proxy(g);
      if (!check_eq(f.graph.node_pin_count(proxy), 1u, "proxy has 1 boundary pin"))
        return false;

      const PinId ppin = f.graph.node_pin(proxy, 0u);
      const f32 px = f.graph.scene().markers[ppin].world_x;
      const f32 py = f.graph.scene().markers[ppin].world_y;

      const Pick hit = f.editor.pick(px, py);
      if (!check(hit.target == PointerTarget::Node, "proxy pin picked as Node") ||
          !check_eq(hit.node, proxy, "picked node is proxy") ||
          !check_eq(hit.pin, INVALID_INDEX, "pin is INVALID_INDEX") ||
          !check_eq(hit.edge, INVALID_INDEX, "edge is INVALID_INDEX"))
        return false;

      const PointerTarget down_t = f.editor.pointer_down(px, py, false);
      f.editor.pointer_up(px, py);
      return check(down_t == PointerTarget::Node, "pointer_down on proxy pin targets Node") &&
             check_not(f.editor.wire().active, "no wire started from proxy pin");
    }

    auto project_find_usages_collapsed_group() -> bool
    {
      Project p;
      const PinTypeId t_int = p.types().find("integer");
      Signature sig;
      sig.inputs.push_back({"x", t_int});
      sig.outputs.push_back({"y", t_int});
      const SymbolId fn = p.add_function("F", sig).unwrap();

      Graph *g = p.graph(MAIN_GRAPH);
      const NodeId n_val = g->instantiate(p.library(), p.library().find("Integer Value"), 0.0f, 0.0f).unwrap();
      const NodeId n_call = p.add_call(MAIN_GRAPH, fn, 300.0f, 0.0f).unwrap();
      g = p.graph(MAIN_GRAPH);

      const NodeId members[] = {n_val, n_call};
      auto rg = g->add_group(Span<const NodeId>(members, 2u), "G");
      if (!check(rg.is_ok(), "add_group succeeds") ||
          !check(g->collapse(rg.unwrap()), "collapse succeeds") ||
          !check(g->node_state(n_call) == RecordState::Collapsed, "call node is Collapsed") ||
          !check_not(g->is_node_live(n_call), "call node not live"))
        return false;

      const Vec<CallSite> usages = p.find_usages(fn);
      return check_eq(static_cast<u32>(usages.size()), 1u, "find_usages includes Collapsed call") &&
             check_eq(usages[0].graph, MAIN_GRAPH, "usage in MAIN_GRAPH") &&
             check_eq(usages[0].node, n_call, "usage node == n_call");
    }

    auto project_set_signature_collapsed_group() -> bool
    {
      Project p;
      const PinTypeId t_int = p.types().find("integer");
      const PinTypeId t_str = p.types().find("string");

      Signature s1;
      s1.inputs.push_back({"a", t_int});
      s1.outputs.push_back({"r", t_int});
      const SymbolId fn = p.add_function("F", s1).unwrap();

      Graph *g = p.graph(MAIN_GRAPH);
      const NodeId n_val = g->instantiate(p.library(), p.library().find("Integer Value"), 0.0f, 0.0f).unwrap();
      const NodeId old_call = p.add_call(MAIN_GRAPH, fn, 300.0f, 0.0f).unwrap();
      const NodeId n_loop = g->instantiate(p.library(), p.library().find("For Loop"), 600.0f, 0.0f).unwrap();
      g = p.graph(MAIN_GRAPH);

      if (!check(g->connect(g->node_output(n_val, 0u), g->node_input(old_call, 1u)).is_ok(), "val -> call.a") ||
          !check(g->connect(g->node_output(old_call, 1u), g->node_input(n_loop, 1u)).is_ok(), "call.r -> loop"))
        return false;

      const NodeId members[] = {n_val, old_call};
      auto rg = g->add_group(Span<const NodeId>(members, 2u), "G");
      if (!check(rg.is_ok(), "add_group succeeds"))
        return false;
      const GroupId grp = rg.unwrap();
      if (!check(g->collapse(grp), "collapse succeeds"))
        return false;

      Signature s2;
      s2.inputs.push_back({"a", t_int});
      s2.inputs.push_back({"b", t_str});
      s2.outputs.push_back({"r", t_int});
      auto r_set = p.set_signature(fn, s2);
      if (!check(r_set.is_ok(), "set_signature succeeds"))
        return false;
      const SignatureChange ch = r_set.unwrap();

      const Vec<CallSite> usages = p.find_usages(fn);
      if (!check_eq(static_cast<u32>(usages.size()), 1u, "1 usage after set_signature"))
        return false;
      const NodeId new_call = usages[0].node;

      if (!check_neq(new_call, old_call, "call replaced") ||
          !check(g->is_group_collapsed(grp), "group is collapsed again afterwards") ||
          !check(g->node_state(old_call) == RecordState::Removed, "old_call is Removed") ||
          !check_not(g->is_node_live(old_call), "old_call not live") ||
          !check(g->node_state(new_call) == RecordState::Collapsed, "new_call is Collapsed inside group") ||
          !check_eq(g->node_group(new_call), grp, "new_call belongs to grp") ||
          !check_eq(g->node_group(old_call), INVALID_GROUP, "old_call no longer in grp") ||
          !check_eq(ch.nodes_replaced, 3u, "Entry, Return, call replaced") ||
          !check_eq(ch.edges_kept, 3u, "Entry->Return exec, val->a, r->loop kept") ||
          !check_eq(ch.edges_dropped, 0u, "0 edges dropped"))
        return false;

      const Span<const NodeId> gm = g->group_members(grp);
      return check_eq(static_cast<u32>(gm.size()), 2u, "group still has 2 members") &&
             check_eq(gm[0], n_val, "member 0 unchanged") &&
             check_eq(gm[1], new_call, "member 1 is replacement call");
    }
  };

  const test::AutoRegister<GroupBlock> _registered;
} // namespace
