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
  auto check_view_eq(test::Block &block, const GraphView &actual, const GraphView &expected, const char *label) -> bool
  {
    return block.check_approx(actual.origin_x, expected.origin_x, label) &&
           block.check_approx(actual.origin_y, expected.origin_y, label) &&
           block.check_approx(actual.zoom, expected.zoom, label);
  }

  auto check_breadcrumb_eq(test::Block &block, Span<const GraphId> actual, Span<const GraphId> expected,
                           const char *label) -> bool
  {
    if (!block.check_eq(static_cast<u32>(actual.size()), static_cast<u32>(expected.size()), label))
      return false;
    for (usize i = 0u; i < expected.size(); ++i)
    {
      if (!block.check_eq(actual[i], expected[i], label))
        return false;
    }
    return true;
  }

  auto check_usages_eq(test::Block &block, const Vec<CallSite> &actual, const Vec<CallSite> &expected,
                       const char *label) -> bool
  {
    if (!block.check_eq(static_cast<u32>(actual.size()), static_cast<u32>(expected.size()), label))
      return false;
    for (usize i = 0u; i < expected.size(); ++i)
    {
      if (!block.check_eq(actual[i].graph, expected[i].graph, label) ||
          !block.check_eq(actual[i].node, expected[i].node, label))
        return false;
    }
    return true;
  }

  struct WorkspaceBlock final : test::Block
  {
    [[nodiscard]] auto get_name() const -> const char * override
    {
      return "lb::workspace";
    }

    auto declare_tests() -> void override
    {
      add_test("initial_state", [this] { return initial_state(); });
      add_test("history_per_graph", [this] { return history_per_graph(); });
      add_test("save_view_active_only", [this] { return save_view_active_only(); });
      add_test("open_graph", [this] { return open_graph(); });
      add_test("back_and_forward", [this] { return back_and_forward(); });
      add_test("open_at_centres_and_selects", [this] { return open_at_centres_and_selects(); });
      add_test("open_at_crumb_and_errors", [this] { return open_at_crumb_and_errors(); });
      add_test("enter_call_and_back", [this] { return enter_call_and_back(); });
      add_test("usages_of_nodes", [this] { return usages_of_nodes(); });
      add_test("set_signature_clears_affected_histories",
               [this] { return set_signature_clears_affected_histories(); });
    }

    auto initial_state() -> bool
    {
      Project p;
      Workspace w(p);
      const GraphId expected_crumb[] = {MAIN_GRAPH};
      return check(&w.project() == &p, "project() returns p") &&
             check_eq(w.active(), MAIN_GRAPH, "initial active == MAIN_GRAPH") &&
             check(&w.active_graph() == p.graph(MAIN_GRAPH), "active_graph() == p.graph(MAIN_GRAPH)") &&
             check_breadcrumb_eq(*this, w.breadcrumb(), expected_crumb, "initial breadcrumb [MAIN_GRAPH]") &&
             check_not(w.can_back(), "initial can_back false") &&
             check_not(w.can_forward(), "initial can_forward false") &&
             check_eq(w.version(), 0u, "initial version == 0") &&
             check_view_eq(*this, w.view(MAIN_GRAPH), DEFAULT_VIEW, "initial view equals DEFAULT_VIEW");
    }

    auto history_per_graph() -> bool
    {
      Project p;
      Workspace w(p);

      History *h_main = w.history(MAIN_GRAPH);
      if (!check(h_main != nullptr, "history(MAIN_GRAPH) non-null") ||
          !check(w.history(MAIN_GRAPH) == h_main, "history(MAIN_GRAPH) pointer stable") ||
          !check(&w.active_history() == h_main, "active_history() == history(MAIN_GRAPH)") ||
          !check(w.history(1u) == nullptr, "history(1) nullptr before adding graph") ||
          !check(w.history(INVALID_GRAPH) == nullptr, "history(INVALID_GRAPH) nullptr"))
        return false;

      auto r_sub = p.add_graph("Sub");
      if (!check(r_sub.is_ok(), "add Sub graph after workspace created"))
        return false;
      const GraphId sub = r_sub.unwrap();

      History *h_sub = w.history(sub);
      return check(h_sub != nullptr, "history(sub) non-null") &&
             check(h_sub != h_main, "distinct history per graph") &&
             check(w.history(sub) == h_sub, "history(sub) pointer stable") &&
             check(w.history(MAIN_GRAPH) == h_main, "history(MAIN_GRAPH) pointer stays stable");
    }

    auto save_view_active_only() -> bool
    {
      Project p;
      Workspace w(p);
      auto r_sub = p.add_graph("Sub");
      if (!check(r_sub.is_ok(), "add Sub"))
        return false;
      const GraphId sub = r_sub.unwrap();

      if (!check_view_eq(*this, w.view(sub), DEFAULT_VIEW, "unvisited graph view is DEFAULT_VIEW") ||
          !check_view_eq(*this, w.view(99u), DEFAULT_VIEW, "oob graph view is DEFAULT_VIEW") ||
          !check_view_eq(*this, w.view(INVALID_GRAPH), DEFAULT_VIEW, "INVALID_GRAPH view is DEFAULT_VIEW"))
        return false;

      const GraphView custom{120.0, -45.0, 1.5f};
      w.save_view(custom);

      return check_view_eq(*this, w.view(MAIN_GRAPH), custom, "save_view stores into active graph") &&
             check_view_eq(*this, w.view(sub), DEFAULT_VIEW, "other graph remains DEFAULT_VIEW") &&
             check_view_eq(*this, w.view(INVALID_GRAPH), DEFAULT_VIEW, "invalid graph remains DEFAULT_VIEW");
    }

    auto open_graph() -> bool
    {
      Project p;
      Workspace w(p);
      auto r_sub = p.add_graph("Sub");
      if (!check(r_sub.is_ok(), "add Sub"))
        return false;
      const GraphId sub = r_sub.unwrap();

      if (!check(w.open(sub), "open(sub) succeeds"))
        return false;
      const GraphId crumb_sub[] = {sub};
      if (!check_eq(w.active(), sub, "active switched to sub") ||
          !check(&w.active_graph() == p.graph(sub), "active_graph switched to sub") ||
          !check(&w.active_history() == w.history(sub), "active_history switched to sub") ||
          !check_breadcrumb_eq(*this, w.breadcrumb(), crumb_sub, "breadcrumb is [sub]") ||
          !check_eq(w.version(), 1u, "version incremented to 1") ||
          !check(w.can_back(), "can_back true after open") ||
          !check_not(w.can_forward(), "can_forward false after open"))
        return false;

      if (!check_not(w.open(99u), "open(99) returns false") ||
          !check_not(w.open(INVALID_GRAPH), "open(INVALID_GRAPH) returns false") ||
          !check_eq(w.active(), sub, "active unchanged on invalid open") ||
          !check_breadcrumb_eq(*this, w.breadcrumb(), crumb_sub, "breadcrumb unchanged on invalid open") ||
          !check_eq(w.version(), 1u, "version unchanged on invalid open") ||
          !check(w.can_back(), "can_back unchanged on invalid open") ||
          !check_not(w.can_forward(), "can_forward unchanged on invalid open"))
        return false;

      if (!check(w.open(sub), "open(active()) succeeds") ||
          !check_eq(w.active(), sub, "still on sub") ||
          !check_breadcrumb_eq(*this, w.breadcrumb(), crumb_sub, "breadcrumb still [sub]") ||
          !check_eq(w.version(), 2u, "open(active()) increments version") ||
          !check(w.can_back(), "can_back true"))
        return false;

      if (!check(w.back(), "back 1 succeeds (from open(active()))") ||
          !check_eq(w.active(), sub, "back 1 returns to sub") ||
          !check(w.can_forward(), "can_forward true after back") ||
          !check(w.back(), "back 2 succeeds (to MAIN_GRAPH)") ||
          !check_eq(w.active(), MAIN_GRAPH, "back 2 returns to MAIN_GRAPH"))
        return false;

      return check(w.open(sub), "open(sub) while can_forward true") &&
             check_not(w.can_forward(), "open clears forward stack");
    }

    auto back_and_forward() -> bool
    {
      Project p;
      Workspace w(p);
      auto r_a = p.add_graph("A");
      auto r_b = p.add_graph("B");
      if (!check(r_a.is_ok() && r_b.is_ok(), "add A and B"))
        return false;
      const GraphId g_a = r_a.unwrap();
      const GraphId g_b = r_b.unwrap();

      const GraphView v_main{10.0, 20.0, 0.5f};
      const GraphView v_a{100.0, 200.0, 1.25f};
      const GraphView v_b{-300.0, 450.0, 2.0f};

      w.save_view(v_main);
      if (!check(w.open(g_a), "open A"))
        return false;
      w.save_view(v_a);
      if (!check(w.open(g_b), "open B"))
        return false;
      w.save_view(v_b);

      const GraphId crumb_a[] = {g_a};
      const GraphId crumb_b[] = {g_b};
      const GraphId crumb_main[] = {MAIN_GRAPH};

      const u32 ver_before_back = w.version();
      if (!check(w.back(), "back from B to A") ||
          !check_eq(w.active(), g_a, "active is A") ||
          !check_view_eq(*this, w.view(g_a), v_a, "view(A) restored") ||
          !check_breadcrumb_eq(*this, w.breadcrumb(), crumb_a, "breadcrumb is [A]") ||
          !check(w.can_back(), "can_back true at A") ||
          !check(w.can_forward(), "can_forward true at A") ||
          !check_eq(w.version(), ver_before_back + 1u, "back increments version"))
        return false;

      if (!check(w.forward(), "forward from A to B") ||
          !check_eq(w.active(), g_b, "active is B") ||
          !check_view_eq(*this, w.view(g_b), v_b, "view saved on B before back() is kept") ||
          !check_breadcrumb_eq(*this, w.breadcrumb(), crumb_b, "breadcrumb is [B]") ||
          !check(w.can_back(), "can_back true at B") ||
          !check_not(w.can_forward(), "can_forward false at end"))
        return false;

      const u32 ver_at_end = w.version();
      if (!check_not(w.forward(), "forward at end returns false") ||
          !check_eq(w.version(), ver_at_end, "failed forward does not change version"))
        return false;

      if (!check(w.back(), "back to A") ||
          !check(w.back(), "back to Main") ||
          !check_eq(w.active(), MAIN_GRAPH, "active is Main") ||
          !check_view_eq(*this, w.view(MAIN_GRAPH), v_main, "view(Main) restored") ||
          !check_breadcrumb_eq(*this, w.breadcrumb(), crumb_main, "breadcrumb is [Main]") ||
          !check_not(w.can_back(), "can_back false at start") ||
          !check(w.can_forward(), "can_forward true at start"))
        return false;

      const u32 ver_at_start = w.version();
      return check_not(w.back(), "back at start returns false") &&
             check_eq(w.version(), ver_at_start, "failed back does not change version");
    }

    auto open_at_centres_and_selects() -> bool
    {
      Project p;
      Workspace w(p);
      auto r_g = p.add_graph("Focus");
      if (!check(r_g.is_ok(), "add Focus graph"))
        return false;
      const GraphId gid = r_g.unwrap();
      Graph *g = p.graph(gid);
      const TemplateId int_tmpl = p.library().find("Integer Value");

      auto r0 = g->instantiate(p.library(), int_tmpl, 100.0f, 200.0f);
      auto r1 = g->instantiate(p.library(), int_tmpl, 500.0f, 200.0f);
      if (!check(r0.is_ok() && r1.is_ok(), "instantiate nodes in Focus"))
        return false;
      const NodeId n0 = r0.unwrap();
      const NodeId n1 = r1.unwrap();

      // Save a lower zoom than FOCUS_MIN_ZOOM and select n1 so open_at must replace selection.
      if (!check(w.open(gid), "open Focus"))
        return false;
      w.save_view(GraphView{0.0, 0.0, 0.25f});
      g->scene().select_only(n1);
      if (!check(w.open(MAIN_GRAPH), "return to Main"))
        return false;

      if (!check(w.open_at(gid, n0, 800.0f, 600.0f), "open_at n0 succeeds") ||
          !check_eq(w.active(), gid, "active is gid"))
        return false;

      const GraphView v0 = w.view(gid);
      const Aabb2D rect0 = g->node_rect(n0);
      const f64 cx0 = static_cast<f64>(rect0.center_x());
      const f64 cy0 = static_cast<f64>(rect0.center_y());
      const f64 z0 = static_cast<f64>(FOCUS_MIN_ZOOM);

      Camera2D cam0;
      cam0.set_viewport(800.0f, 600.0f, 1.0f);
      cam0.origin_x = v0.origin_x;
      cam0.origin_y = v0.origin_y;
      cam0.zoom = v0.zoom;

      if (!check_approx(v0.zoom, FOCUS_MIN_ZOOM, "zoom clamped up to FOCUS_MIN_ZOOM") ||
          !check_approx(v0.origin_x, cx0 - (800.0 / 2.0) / z0, "origin_x centres n0") ||
          !check_approx(v0.origin_y, cy0 - (600.0 / 2.0) / z0, "origin_y centres n0") ||
          !check_approx(cam0.screen_to_world_x(400.0f), rect0.center_x(), "Camera2D x centres n0") ||
          !check_approx(cam0.screen_to_world_y(300.0f), rect0.center_y(), "Camera2D y centres n0") ||
          !check_eq(static_cast<u32>(g->scene().selection.size()), 1u, "only 1 node selected") ||
          !check_eq(g->scene().selection[0], n0, "selected node is n0") ||
          !check_not(g->scene().is_selected(n1), "n1 deselected"))
        return false;

      // Saved zoom higher than FOCUS_MIN_ZOOM is preserved.
      constexpr f32 high_zoom = 1.75f;
      w.save_view(GraphView{0.0, 0.0, high_zoom});
      if (!check(w.open_at(gid, n1, 800.0f, 600.0f), "open_at n1 with higher zoom succeeds"))
        return false;

      const GraphView v1 = w.view(gid);
      const Aabb2D rect1 = g->node_rect(n1);
      const f64 cx1 = static_cast<f64>(rect1.center_x());
      const f64 cy1 = static_cast<f64>(rect1.center_y());
      const f64 z1 = static_cast<f64>(high_zoom);

      Camera2D cam1;
      cam1.set_viewport(800.0f, 600.0f, 1.0f);
      cam1.origin_x = v1.origin_x;
      cam1.origin_y = v1.origin_y;
      cam1.zoom = v1.zoom;

      return check_approx(v1.zoom, high_zoom, "higher saved zoom preserved") &&
             check_approx(v1.origin_x, cx1 - (800.0 / 2.0) / z1, "origin_x centres n1") &&
             check_approx(v1.origin_y, cy1 - (600.0 / 2.0) / z1, "origin_y centres n1") &&
             check_approx(cam1.screen_to_world_x(400.0f), rect1.center_x(), "Camera2D x centres n1") &&
             check_approx(cam1.screen_to_world_y(300.0f), rect1.center_y(), "Camera2D y centres n1") &&
             check_eq(static_cast<u32>(g->scene().selection.size()), 1u, "only n1 selected") &&
             check_eq(g->scene().selection[0], n1, "selected node is n1");
    }

    auto open_at_crumb_and_errors() -> bool
    {
      Project p;
      Workspace w(p);
      auto r_g = p.add_graph("Sub");
      if (!check(r_g.is_ok(), "add Sub"))
        return false;
      const GraphId gid = r_g.unwrap();
      Graph *g = p.graph(gid);
      const TemplateId int_tmpl = p.library().find("Integer Value");

      auto r0 = g->instantiate(p.library(), int_tmpl, 50.0f, 60.0f);
      auto r_dead = g->instantiate(p.library(), int_tmpl, 300.0f, 60.0f);
      if (!check(r0.is_ok() && r_dead.is_ok(), "instantiate nodes"))
        return false;
      const NodeId n0 = r0.unwrap();
      const NodeId n_dead = r_dead.unwrap();
      if (!check(g->remove_node(n_dead), "remove n_dead"))
        return false;

      const GraphId crumb_pushed[] = {MAIN_GRAPH, gid};
      if (!check(w.open_at(gid, n0, 800.0f, 600.0f, true), "open_at with push_crumb=true succeeds") ||
          !check_breadcrumb_eq(*this, w.breadcrumb(), crumb_pushed, "push_crumb appends gid"))
        return false;

      const GraphId crumb_reset[] = {gid};
      if (!check(w.open_at(gid, n0, 800.0f, 600.0f), "open_at with default push_crumb=false succeeds") ||
          !check_breadcrumb_eq(*this, w.breadcrumb(), crumb_reset, "default push_crumb resets to [gid]"))
        return false;

      const u32 ver_before = w.version();
      const GraphView view_before = w.view(gid);
      return check_not(w.open_at(INVALID_GRAPH, n0, 800.0f, 600.0f), "invalid graph returns false") &&
             check_not(w.open_at(99u, n0, 800.0f, 600.0f), "oob graph returns false") &&
             check_not(w.open_at(gid, INVALID_INDEX, 800.0f, 600.0f), "INVALID_INDEX node returns false") &&
             check_not(w.open_at(gid, 99u, 800.0f, 600.0f), "oob node returns false") &&
             check_not(w.open_at(gid, n_dead, 800.0f, 600.0f), "removed node returns false") &&
             check_not(w.open_at(gid, n0, 0.0f, 600.0f), "zero viewport width returns false") &&
             check_not(w.open_at(gid, n0, 800.0f, -1.0f), "negative viewport height returns false") &&
             check_eq(w.active(), gid, "active unchanged on errors") &&
             check_breadcrumb_eq(*this, w.breadcrumb(), crumb_reset, "breadcrumb unchanged on errors") &&
             check_eq(w.version(), ver_before, "version unchanged on errors") &&
             check_view_eq(*this, w.view(gid), view_before, "view unchanged on errors");
    }

    auto enter_call_and_back() -> bool
    {
      Project p;
      Workspace w(p);

      auto r_f = p.add_function("FnF", Signature{});
      auto r_g = p.add_function("FnG", Signature{});
      if (!check(r_f.is_ok() && r_g.is_ok(), "add FnF and FnG"))
        return false;
      const SymbolId fn_f = r_f.unwrap();
      const SymbolId fn_g = r_g.unwrap();
      const GraphId gid_f = p.function_graph(fn_f);
      const GraphId gid_g = p.function_graph(fn_g);

      Graph *g_main = p.graph(MAIN_GRAPH);
      auto r_builtin = g_main->instantiate(p.library(), p.library().find("Integer Value"), 0.0f, 0.0f);
      auto r_cf = p.add_call(MAIN_GRAPH, fn_f, 300.0f, 100.0f);
      auto r_cdead = p.add_call(MAIN_GRAPH, fn_f, 300.0f, 300.0f);
      auto r_crec = p.add_call(gid_f, fn_f, 250.0f, 150.0f);
      auto r_cg = p.add_call(gid_f, fn_g, 250.0f, 350.0f);
      if (!check(r_builtin.is_ok() && r_cf.is_ok() && r_cdead.is_ok() && r_crec.is_ok() && r_cg.is_ok(),
                 "add test nodes"))
        return false;
      const NodeId builtin_n = r_builtin.unwrap();
      const NodeId c_f = r_cf.unwrap();
      const NodeId c_dead = r_cdead.unwrap();
      const NodeId c_rec = r_crec.unwrap();
      const NodeId c_g = r_cg.unwrap();
      if (!check(g_main->remove_node(c_dead), "remove c_dead"))
        return false;

      if (!check_not(w.enter(builtin_n, 800.0f, 600.0f), "enter on Builtin returns false") ||
          !check_not(w.enter(c_dead, 800.0f, 600.0f), "enter on removed Call returns false") ||
          !check_not(w.enter(99u, 800.0f, 600.0f), "enter on invalid id returns false") ||
          !check_not(w.enter(INVALID_INDEX, 800.0f, 600.0f), "enter on INVALID_INDEX returns false") ||
          !check_eq(w.active(), MAIN_GRAPH, "active stays MAIN_GRAPH") ||
          !check_eq(w.version(), 0u, "version stays 0") ||
          !check_not(w.can_back(), "can_back stays false"))
        return false;

      if (!check(w.enter(c_f, 800.0f, 600.0f), "enter c_f succeeds"))
        return false;
      const GraphId crumb_main_f[] = {MAIN_GRAPH, gid_f};
      const Graph *gf = p.graph(gid_f);
      if (!check_eq(w.active(), gid_f, "active is FnF graph") ||
          !check_breadcrumb_eq(*this, w.breadcrumb(), crumb_main_f, "breadcrumb [Main, FnF]") ||
          !check_eq(static_cast<u32>(gf->scene().selection.size()), 1u, "1 node selected in FnF") ||
          !check_eq(gf->scene().selection[0], p.function_entry(fn_f), "selected FnF Entry") ||
          !check(w.can_back(), "can_back true after enter"))
        return false;

      // Recursive enter appends gid_f again.
      if (!check(w.enter(c_rec, 800.0f, 600.0f), "enter recursive call succeeds"))
        return false;
      const GraphId crumb_main_ff[] = {MAIN_GRAPH, gid_f, gid_f};
      if (!check_eq(w.active(), gid_f, "active remains FnF graph") ||
          !check_breadcrumb_eq(*this, w.breadcrumb(), crumb_main_ff, "breadcrumb [Main, FnF, FnF]"))
        return false;

      if (!check(w.back(), "back from recursive enter") ||
          !check_eq(w.active(), gid_f, "back returns to FnF") ||
          !check_breadcrumb_eq(*this, w.breadcrumb(), crumb_main_f, "breadcrumb [Main, FnF]"))
        return false;

      // Enter call to another function G.
      if (!check(w.enter(c_g, 800.0f, 600.0f), "enter c_g succeeds"))
        return false;
      const GraphId crumb_main_fg[] = {MAIN_GRAPH, gid_f, gid_g};
      const Graph *gg = p.graph(gid_g);
      if (!check_eq(w.active(), gid_g, "active is FnG graph") ||
          !check_breadcrumb_eq(*this, w.breadcrumb(), crumb_main_fg, "breadcrumb [Main, FnF, FnG]") ||
          !check_eq(static_cast<u32>(gg->scene().selection.size()), 1u, "1 node selected in FnG") ||
          !check_eq(gg->scene().selection[0], p.function_entry(fn_g), "selected FnG Entry"))
        return false;

      const GraphId crumb_main[] = {MAIN_GRAPH};
      return check(w.back(), "back from FnG to FnF") &&
             check_eq(w.active(), gid_f, "active back at FnF") &&
             check_breadcrumb_eq(*this, w.breadcrumb(), crumb_main_f, "breadcrumb restored to [Main, FnF]") &&
             check(w.back(), "back from FnF to Main") &&
             check_eq(w.active(), MAIN_GRAPH, "active back at Main") &&
             check_breadcrumb_eq(*this, w.breadcrumb(), crumb_main, "breadcrumb restored to [Main]");
    }

    auto usages_of_nodes() -> bool
    {
      Project p;
      Workspace w(p);

      auto r_f = p.add_function("FnF", Signature{});
      auto r_g = p.add_function("FnG", Signature{});
      if (!check(r_f.is_ok() && r_g.is_ok(), "add FnF and FnG"))
        return false;
      const SymbolId fn_f = r_f.unwrap();
      const SymbolId fn_g = r_g.unwrap();
      const GraphId gid_f = p.function_graph(fn_f);
      const GraphId gid_g = p.function_graph(fn_g);

      Graph *g_main = p.graph(MAIN_GRAPH);
      auto r_b0 = g_main->instantiate(p.library(), p.library().find("Integer Value"), 0.0f, 0.0f);
      auto r_c0 = p.add_call(MAIN_GRAPH, fn_f, 200.0f, 0.0f);
      auto r_c1 = p.add_call(MAIN_GRAPH, fn_f, 200.0f, 150.0f);
      auto r_cdead = p.add_call(MAIN_GRAPH, fn_f, 200.0f, 300.0f);
      auto r_c2 = p.add_call(gid_g, fn_f, 250.0f, 150.0f);
      auto r_bfn = p.graph(gid_f)->instantiate(p.library(), p.library().find("Integer Value"), 250.0f, 200.0f);
      if (!check(r_b0.is_ok() && r_c0.is_ok() && r_c1.is_ok() && r_cdead.is_ok() && r_c2.is_ok() && r_bfn.is_ok(),
                 "add nodes and calls"))
        return false;
      if (!check(g_main->remove_node(r_cdead.unwrap()), "remove dead call"))
        return false;

      const Vec<CallSite> expected = p.find_usages(fn_f);
      if (!check_eq(static_cast<u32>(expected.size()), 3u, "3 live usages of FnF") ||
          !check_usages_eq(*this, w.usages_of(r_c0.unwrap()), expected, "usages_of(Call) matches find_usages") ||
          !check(w.usages_of(r_b0.unwrap()).empty(), "usages_of(Builtin) empty") ||
          !check(w.usages_of(INVALID_INDEX).empty(), "usages_of(INVALID_INDEX) empty") ||
          !check(w.usages_of(99u).empty(), "usages_of(oob) empty"))
        return false;

      return check(w.open(gid_f), "open FnF graph") &&
             check_usages_eq(*this, w.usages_of(p.function_entry(fn_f)), expected,
                             "usages_of(Entry) matches find_usages") &&
             check_usages_eq(*this, w.usages_of(p.function_return(fn_f)), expected,
                             "usages_of(Return) matches find_usages") &&
             check(w.usages_of(r_bfn.unwrap()).empty(), "usages_of(Builtin in FnF) empty");
    }

    auto set_signature_clears_affected_histories() -> bool
    {
      Project p;
      Workspace w(p);
      const PinTypeId t_int = p.types().find("integer");
      const PinTypeId t_str = p.types().find("string");
      if (!check_neq(t_int, INVALID_PIN_TYPE, "integer") || !check_neq(t_str, INVALID_PIN_TYPE, "string"))
        return false;

      Signature sig_f;
      sig_f.inputs.push_back({"a", t_int});
      sig_f.outputs.push_back({"r", t_int});
      auto r_f = p.add_function("FnF", sig_f);
      auto r_g = p.add_function("FnG", Signature{});
      auto r_other = p.add_graph("Other");
      if (!check(r_f.is_ok() && r_g.is_ok() && r_other.is_ok(), "add FnF, FnG, Other"))
        return false;
      const SymbolId fn_f = r_f.unwrap();
      const GraphId gid_f = p.function_graph(fn_f);
      const GraphId gid_g = p.function_graph(r_g.unwrap());
      const GraphId gid_other = r_other.unwrap();

      auto r_call = p.add_call(MAIN_GRAPH, fn_f, 300.0f, 100.0f);
      if (!check(r_call.is_ok(), "add call to FnF in Main"))
        return false;
      const NodeId old_call = r_call.unwrap();

      Edit dummy;
      dummy.kind = EditKind::MoveNodes;
      w.history(MAIN_GRAPH)->push(dummy);
      w.history(gid_f)->push(dummy);
      w.history(gid_g)->push(dummy);
      w.history(gid_other)->push(dummy);

      Signature new_sig;
      new_sig.inputs.push_back({"x", t_str});
      new_sig.outputs.push_back({"y", t_int});

      // Errors pass through and clear nothing.
      auto r_err_sym = w.set_signature(INVALID_SYMBOL, new_sig);
      if (!check(r_err_sym.is_err() && r_err_sym.unwrap_err() == ProjectError::InvalidSymbol,
                 "InvalidSymbol passes through") ||
          !check_eq(w.history(MAIN_GRAPH)->undo_count(), 1u, "Main history kept on InvalidSymbol") ||
          !check_eq(w.history(gid_f)->undo_count(), 1u, "FnF history kept on InvalidSymbol") ||
          !check_eq(w.history(gid_g)->undo_count(), 1u, "FnG history kept on InvalidSymbol") ||
          !check_eq(w.history(gid_other)->undo_count(), 1u, "Other history kept on InvalidSymbol"))
        return false;

      Signature bad_sig;
      bad_sig.inputs.push_back({"bad", EXEC_TYPE});
      auto r_err_type = w.set_signature(fn_f, bad_sig);
      if (!check(r_err_type.is_err() && r_err_type.unwrap_err() == ProjectError::InvalidPinType,
                 "InvalidPinType passes through") ||
          !check_eq(w.history(MAIN_GRAPH)->undo_count(), 1u, "Main history kept on InvalidPinType") ||
          !check_eq(w.history(gid_f)->undo_count(), 1u, "FnF history kept on InvalidPinType") ||
          !check_eq(w.history(gid_g)->undo_count(), 1u, "FnG history kept on InvalidPinType") ||
          !check_eq(w.history(gid_other)->undo_count(), 1u, "Other history kept on InvalidPinType"))
        return false;

      auto r_ok = w.set_signature(fn_f, new_sig);
      if (!check(r_ok.is_ok(), "set_signature succeeds"))
        return false;
      const SignatureChange ch = r_ok.unwrap();
      const Vec<CallSite> usages = p.find_usages(fn_f);

      return check_eq(static_cast<u32>(ch.graphs.size()), 2u, "2 graphs changed") &&
             check_eq(ch.graphs[0], MAIN_GRAPH, "ch.graphs[0] == MAIN_GRAPH") &&
             check_eq(ch.graphs[1], gid_f, "ch.graphs[1] == gid_f") &&
             check_eq(static_cast<u32>(usages.size()), 1u, "1 usage after set_signature") &&
             check_eq(usages[0].graph, MAIN_GRAPH, "usage in MAIN_GRAPH") &&
             check_neq(usages[0].node, old_call, "call node replaced with new id") &&
             check_eq(w.history(MAIN_GRAPH)->undo_count(), 0u, "Main history cleared") &&
             check_eq(w.history(gid_f)->undo_count(), 0u, "FnF history cleared") &&
             check_eq(w.history(gid_g)->undo_count(), 1u, "unrelated FnG history not cleared") &&
             check_eq(w.history(gid_other)->undo_count(), 1u, "unrelated Other history not cleared");
    }
  };

  const test::AutoRegister<WorkspaceBlock> _registered;
} // namespace
