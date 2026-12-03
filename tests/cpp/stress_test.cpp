// LogicBlocks: The Visual Logic Engine
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
// Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
//
// This source code is licensed under the Apache License, Version 2.0.
// A copy of this license is included in the LICENSE file at the root of this project,
// and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.

#include <auxid/macros.hpp>

#include <cstdio>
#include <utility>

import auxid;
import auxid.test;
import logicblocks;

using namespace au;
using namespace lb;

namespace
{
  auto next_xorshift32(u32 &state) noexcept -> u32
  {
    state ^= state << 13u;
    state ^= state >> 17u;
    state ^= state << 5u;
    return state;
  }

  auto make_name(char (&buf)[32], const char *prefix, u32 index) noexcept -> StringView
  {
    const int n = std::snprintf(buf, sizeof(buf), "%s%u", prefix, static_cast<unsigned>(index));
    if (n <= 0)
      return StringView();
    return StringView(buf, static_cast<usize>(n));
  }

  struct StressBlock final : test::Block
  {
    [[nodiscard]] auto get_name() const -> const char * override
    {
      return "lb::stress";
    }

    auto declare_tests() -> void override
    {
      add_test("counts", [this] { return counts(); });
      add_test("names_and_kinds", [this] { return names_and_kinds(); });
      add_test("tile_layout", [this] { return tile_layout(); });
      add_test("function_tiles_after_entry_return", [this] { return function_tiles_after_entry_return(); });
      add_test("calls", [this] { return calls(); });
      add_test("determinism", [this] { return determinism(); });
      add_test("seed_zero_matches_one", [this] { return seed_zero_matches_one(); });
      add_test("errors", [this] { return errors(); });
      add_test("round_trip", [this] { return round_trip(); });
    }

    auto counts() -> bool
    {
      Project p;
      const StressOptions opts{5u, 2u, 3u, 2u, 7u};
      auto r = build_stress_project(p, opts);
      if (!check(r.is_ok(), "build_stress_project succeeds"))
        return false;

      const StressReport rep = r.unwrap();
      if (!check_eq(rep.graphs, 5u, "report.graphs == 5") ||
          !check_eq(rep.functions, 2u, "report.functions == 2") ||
          !check_eq(rep.calls, 10u, "report.calls == 10") ||
          !check_eq(rep.nodes, 149u, "report.nodes == 149") ||
          !check_eq(rep.edges, 122u, "report.edges == 122") ||
          !check_eq(p.graph_count(), 5u, "project graph_count == 5") ||
          !check_eq(p.function_count(), 2u, "project function_count == 2"))
        return false;

      u32 total_live_nodes = 0u;
      u32 total_live_edges = 0u;
      for (GraphId gid = 0u; gid < p.graph_count(); ++gid)
      {
        const Graph *g = p.graph(gid);
        if (!check(g != nullptr, "graph non-null"))
          return false;
        total_live_nodes += g->live_node_count();
        total_live_edges += g->live_edge_count();
      }

      return check_eq(total_live_nodes, rep.nodes, "sum of live_node_count == report.nodes") &&
             check_eq(total_live_edges, rep.edges, "sum of live_edge_count == report.edges");
    }

    auto names_and_kinds() -> bool
    {
      Project p;
      const StressOptions opts{5u, 2u, 1u, 1u, 1u};
      auto r = build_stress_project(p, opts);
      if (!check(r.is_ok(), "build_stress_project succeeds"))
        return false;

      const PinTypeId t_int = p.types().find("integer");
      const PinTypeId t_str = p.types().find("string");
      if (!check_neq(t_int, INVALID_PIN_TYPE, "integer type exists") ||
          !check_neq(t_str, INVALID_PIN_TYPE, "string type exists"))
        return false;

      if (!check_eq(p.graph_name(MAIN_GRAPH), "Main", "graph 0 named Main") ||
          !check(p.graph_kind(MAIN_GRAPH) == GraphKind::Main, "graph 0 is Main") ||
          !check_eq(p.graph_symbol(MAIN_GRAPH), INVALID_SYMBOL, "graph 0 has INVALID_SYMBOL"))
        return false;

      char buf[32];
      for (u32 i = 0u; i < 2u; ++i)
      {
        const GraphId gid = 1u + i;
        const StringView expected_name = make_name(buf, "fn_", i);
        const SymbolId expected_sym = i;
        if (!check_eq(p.graph_name(gid), expected_name, "function graph name matches fn_<i>") ||
            !check(p.graph_kind(gid) == GraphKind::Function, "function graph kind is Function") ||
            !check_eq(p.graph_symbol(gid), expected_sym, "function graph symbol matches") ||
            !check_eq(p.function_name(expected_sym), expected_name, "function_name matches") ||
            !check_eq(p.function_graph(expected_sym), gid, "function_graph matches"))
          return false;

        const Signature *sig = p.function_signature(expected_sym);
        if (!check(sig != nullptr, "function signature non-null") ||
            !check_eq(static_cast<u32>(sig->inputs.size()), 1u, "1 input param") ||
            !check_eq(static_cast<u32>(sig->outputs.size()), 1u, "1 output param") ||
            !check_eq(sig->inputs[0].name, "index", "input 0 named index") ||
            !check_eq(sig->inputs[0].type, t_int, "input 0 type integer") ||
            !check_eq(sig->outputs[0].name, "text", "output 0 named text") ||
            !check_eq(sig->outputs[0].type, t_str, "output 0 type string"))
          return false;
      }

      for (GraphId gid = 3u; gid <= 4u; ++gid)
      {
        const StringView expected_name = make_name(buf, "graph_", gid);
        if (!check_eq(p.graph_name(gid), expected_name, "main graph name matches graph_<k>") ||
            !check(p.graph_kind(gid) == GraphKind::Main, "extra graph kind is Main") ||
            !check_eq(p.graph_symbol(gid), INVALID_SYMBOL, "extra graph symbol is INVALID_SYMBOL"))
          return false;
      }

      return true;
    }

    auto tile_layout() -> bool
    {
      Project p;
      const StressOptions opts{5u, 2u, 5u, 1u, 1u};
      auto r = build_stress_project(p, opts);
      if (!check(r.is_ok(), "build_stress_project succeeds"))
        return false;

      TypeRegistry ref_types;
      NodeLibrary ref_library;
      add_builtin_templates(ref_library, ref_types);
      Graph ref_graph(ref_types);
      auto r_ref = build_demo_graph(ref_graph, ref_library, DemoLayout{1u, 1u});
      if (!check(r_ref.is_ok(), "reference build_demo_graph {1, 1} succeeds"))
        return false;

      const Graph *g3 = p.graph(3u);
      const Graph *g0 = p.graph(MAIN_GRAPH);
      const Graph *g1 = p.graph(1u);
      if (!check(g3 != nullptr && g0 != nullptr && g1 != nullptr, "graphs non-null") ||
          !check(p.graph_kind(3u) == GraphKind::Main, "graph 3 is Main") ||
          !check_eq(g3->error_node_count(), 1u, "graph 3 has 1 error node (tile 3)") ||
          !check_eq(g0->error_node_count(), 1u, "graph 0 has 1 error node (tile 3)") ||
          !check_eq(g1->error_node_count(), 1u, "graph 1 has 1 error node (tile 3)") ||
          !check(g1->node_has_error(2u + 3u * DEMO_TILE_NODES + 2u),
                 "error tile i counted per graph in function graph 1"))
        return false;

      constexpr u32 width = 3u; // ceil(sqrt(5)) == 3
      for (u32 i = 0u; i < 5u; ++i)
      {
        const f32 origin_x = static_cast<f32>(i % width) * DEMO_TILE_WIDTH;
        const f32 origin_y = STRESS_TILES_TOP + static_cast<f32>(i / width) * DEMO_TILE_HEIGHT;
        const NodeId base_node = i * DEMO_TILE_NODES;

        const Aabb2D first_rect = g3->node_rect(base_node);
        if (!check_approx(first_rect.min_x, origin_x, "tile first node min_x") ||
            !check_approx(first_rect.min_y, origin_y, "tile first node min_y"))
          return false;

        const bool is_error_tile = (i % DEMO_ERROR_STRIDE) == DEMO_ERROR_OFFSET;
        for (u32 k = 0u; k < DEMO_TILE_NODES; ++k)
        {
          const NodeId nid = base_node + k;
          const Aabb2D ref_rect = ref_graph.node_rect(k);
          const Aabb2D act_rect = g3->node_rect(nid);
          const bool expect_err = is_error_tile && (k == 2u);
          if (!check_eq(g3->node_title(nid), ref_graph.node_title(k), "tile node title matches demo") ||
              !check_approx(act_rect.min_x, origin_x + ref_rect.min_x, "tile node min_x matches demo offset") ||
              !check_approx(act_rect.min_y, origin_y + ref_rect.min_y, "tile node min_y matches demo offset") ||
              !check_eq(g3->node_has_error(nid), expect_err, "tile node error flag matches"))
            return false;

          if (expect_err)
          {
            if (!check_eq(g3->node_value(nid), "1.5", "error tile step value is 1.5"))
              return false;
          }
          else
          {
            if (!check_eq(g3->node_value(nid), ref_graph.node_value(k), "tile node value matches demo"))
              return false;
          }
        }

        const EdgeId base_edge = i * DEMO_TILE_EDGES;
        for (u32 e = 0u; e < DEMO_TILE_EDGES; ++e)
        {
          const EdgeId eid = base_edge + e;
          const PinId ref_src = ref_graph.edge_source(e);
          const PinId ref_dst = ref_graph.edge_target(e);
          const NodeId exp_src_node = base_node + ref_graph.pin_node(ref_src);
          const NodeId exp_dst_node = base_node + ref_graph.pin_node(ref_dst);
          if (!check(g3->is_edge_live(eid), "tile edge is live") ||
              !check_eq(g3->pin_node(g3->edge_source(eid)), exp_src_node, "tile edge source node matches") ||
              !check_eq(g3->pin_node(g3->edge_target(eid)), exp_dst_node, "tile edge target node matches") ||
              !check_eq(g3->pin_row(g3->edge_source(eid)), ref_graph.pin_row(ref_src),
                        "tile edge source pin row matches") ||
              !check_eq(g3->pin_row(g3->edge_target(eid)), ref_graph.pin_row(ref_dst),
                        "tile edge target pin row matches"))
            return false;
        }
      }

      return true;
    }

    auto function_tiles_after_entry_return() -> bool
    {
      Project p;
      const StressOptions opts{3u, 1u, 2u, 1u, 1u};
      auto r = build_stress_project(p, opts);
      if (!check(r.is_ok(), "build_stress_project succeeds"))
        return false;

      const GraphId fn_gid = p.function_graph(0u);
      const Graph *g_fn = p.graph(fn_gid);
      if (!check(g_fn != nullptr, "function graph non-null") ||
          !check_eq(p.function_entry(0u), 0u, "Entry is node 0") ||
          !check_eq(p.function_return(0u), 1u, "Return is node 1") ||
          !check(g_fn->node_kind(0u) == NodeKind::Entry, "node 0 kind is Entry") ||
          !check(g_fn->node_kind(1u) == NodeKind::Return, "node 1 kind is Return") ||
          !check(g_fn->is_edge_live(0u), "edge 0 is live") ||
          !check_eq(g_fn->edge_source(0u), g_fn->node_output(0u, 0u), "edge 0 from Entry exec") ||
          !check_eq(g_fn->edge_target(0u), g_fn->node_input(1u, 0u), "edge 0 to Return exec"))
        return false;

      // Tile 0 starts at node 2; tile 1 starts at node 2 + DEMO_TILE_NODES.
      for (u32 i = 0u; i < 2u; ++i)
      {
        const NodeId first = 2u + i * DEMO_TILE_NODES;
        const Aabb2D rect = g_fn->node_rect(first);
        const f32 expected_x = static_cast<f32>(i) * DEMO_TILE_WIDTH;
        if (!check(g_fn->node_kind(first) == NodeKind::Builtin, "tile node kind is Builtin") ||
            !check_eq(g_fn->node_title(first), "Integer Value", "tile first node is Integer Value") ||
            !check_approx(rect.min_x, expected_x, "tile first node min_x") ||
            !check_approx(rect.min_y, STRESS_TILES_TOP, "tile first node min_y"))
          return false;
      }

      const NodeId call_nid = 2u + 2u * DEMO_TILE_NODES;
      return check(g_fn->node_kind(call_nid) == NodeKind::Call, "call node follows tiles");
    }

    auto calls() -> bool
    {
      Project p;
      const StressOptions opts{4u, 3u, 1u, 3u, 42u};
      auto r = build_stress_project(p, opts);
      if (!check(r.is_ok(), "build_stress_project succeeds"))
        return false;
      const StressReport rep = r.unwrap();

      u32 rng = opts.seed;
      for (GraphId gid = 0u; gid < opts.graphs; ++gid)
      {
        const Graph *g = p.graph(gid);
        if (!check(g != nullptr, "graph non-null"))
          return false;

        const u32 fn_offset = (p.graph_kind(gid) == GraphKind::Function) ? 2u : 0u;
        const NodeId call_base = fn_offset + opts.tiles_per_graph * DEMO_TILE_NODES;

        for (u32 c = 0u; c < opts.calls_per_graph; ++c)
        {
          const SymbolId expected_sym = next_xorshift32(rng) % opts.functions;
          const NodeId nid = call_base + c;
          const Aabb2D rect = g->node_rect(nid);
          const f32 expected_y = STRESS_TILES_TOP + static_cast<f32>(c) * STRESS_CALL_SPACING;

          if (!check(g->is_node_live(nid), "call node is live") ||
              !check(g->node_kind(nid) == NodeKind::Call, "node kind is Call") ||
              !check_eq(g->node_symbol(nid), expected_sym, "call symbol matches xorshift32") ||
              !check_eq(g->node_title(nid), p.function_name(expected_sym), "call title matches target function") ||
              !check_approx(rect.min_x, STRESS_CALLS_LEFT, "call min_x == STRESS_CALLS_LEFT") ||
              !check_approx(rect.min_y, expected_y, "call min_y matches spacing"))
            return false;
        }
      }

      u32 total_usages = 0u;
      for (SymbolId fn = 0u; fn < opts.functions; ++fn)
        total_usages += static_cast<u32>(p.find_usages(fn).size());

      return check_eq(total_usages, rep.calls, "sum of find_usages sizes == report.calls");
    }

    auto determinism() -> bool
    {
      const StressOptions opts_a{4u, 2u, 2u, 3u, 17u};
      Project p1;
      Project p2;
      if (!check(build_stress_project(p1, opts_a).is_ok(), "first build succeeds") ||
          !check(build_stress_project(p2, opts_a).is_ok(), "second build succeeds") ||
          !check_eq(p1.to_text(), p2.to_text(), "same options produce identical to_text()"))
        return false;

      const StressOptions opts_s1{9u, 8u, 1u, 4u, 1u};
      const StressOptions opts_s2{9u, 8u, 1u, 4u, 2u};
      Project ps1;
      Project ps2;
      if (!check(build_stress_project(ps1, opts_s1).is_ok(), "seed 1 build succeeds") ||
          !check(build_stress_project(ps2, opts_s2).is_ok(), "seed 2 build succeeds"))
        return false;

      bool any_target_differs = false;
      for (GraphId gid = 0u; gid < opts_s1.graphs; ++gid)
      {
        const Graph *g1 = ps1.graph(gid);
        const Graph *g2 = ps2.graph(gid);
        if (!check(g1 != nullptr && g2 != nullptr, "graphs non-null"))
          return false;
        const u32 fn_offset = (ps1.graph_kind(gid) == GraphKind::Function) ? 2u : 0u;
        const NodeId call_base = fn_offset + opts_s1.tiles_per_graph * DEMO_TILE_NODES;
        for (u32 c = 0u; c < opts_s1.calls_per_graph; ++c)
        {
          if (g1->node_symbol(call_base + c) != g2->node_symbol(call_base + c))
            any_target_differs = true;
        }
      }

      return check(any_target_differs, "different seeds produce different call targets") &&
             check_neq(ps1.to_text(), ps2.to_text(), "different seeds produce different to_text()");
    }

    auto seed_zero_matches_one() -> bool
    {
      Project p0;
      Project p1;
      const StressOptions opts0{4u, 2u, 2u, 3u, 0u};
      const StressOptions opts1{4u, 2u, 2u, 3u, 1u};
      if (!check(build_stress_project(p0, opts0).is_ok(), "seed 0 build succeeds") ||
          !check(build_stress_project(p1, opts1).is_ok(), "seed 1 build succeeds"))
        return false;

      return check_eq(p0.to_text(), p1.to_text(), "seed 0 produces identical to_text() to seed 1");
    }

    auto errors() -> bool
    {
      const StressOptions valid_opts{3u, 1u, 1u, 1u, 1u};

      // GraphNotEmpty: Main has a node (also beats InvalidOptions).
      {
        Project p;
        const TemplateId int_tmpl = p.library().find("Integer Value");
        if (!check(p.graph(MAIN_GRAPH)->instantiate(p.library(), int_tmpl, 0.0f, 0.0f).is_ok(),
                   "instantiate node in Main"))
          return false;

        auto r = build_stress_project(p, StressOptions{0u, 0u, 0u, 0u, 1u});
        if (!check(r.is_err() && r.unwrap_err() == StressError::GraphNotEmpty,
                   "GraphNotEmpty when Main has a node (checked before InvalidOptions)") ||
            !check_eq(p.graph_count(), 1u, "graph_count unchanged") ||
            !check_eq(p.function_count(), 0u, "function_count unchanged") ||
            !check_eq(p.graph(MAIN_GRAPH)->node_count(), 1u, "Main node_count unchanged"))
          return false;
      }

      // GraphNotEmpty: an extra Main graph exists.
      {
        Project p;
        if (!check(p.add_graph("Extra").is_ok(), "add extra graph"))
          return false;

        auto r = build_stress_project(p, valid_opts);
        if (!check(r.is_err() && r.unwrap_err() == StressError::GraphNotEmpty,
                   "GraphNotEmpty when extra graph exists") ||
            !check_eq(p.graph_count(), 2u, "graph_count unchanged") ||
            !check_eq(p.function_count(), 0u, "function_count unchanged") ||
            !check_eq(p.graph(MAIN_GRAPH)->node_count(), 0u, "Main node_count unchanged") ||
            !check_eq(p.graph(1u)->node_count(), 0u, "Extra node_count unchanged"))
          return false;
      }

      // GraphNotEmpty: a function exists.
      {
        Project p;
        if (!check(p.add_function("Existing", Signature{}).is_ok(), "add existing function"))
          return false;

        auto r = build_stress_project(p, valid_opts);
        if (!check(r.is_err() && r.unwrap_err() == StressError::GraphNotEmpty,
                   "GraphNotEmpty when a function exists") ||
            !check_eq(p.graph_count(), 2u, "graph_count unchanged") ||
            !check_eq(p.function_count(), 1u, "function_count unchanged") ||
            !check_eq(p.graph(MAIN_GRAPH)->node_count(), 0u, "Main node_count unchanged") ||
            !check_eq(p.graph(1u)->node_count(), 2u, "function node_count unchanged"))
          return false;
      }

      // InvalidOptions cases on fresh projects.
      const StressOptions invalid_cases[] = {
          StressOptions{0u, 0u, 1u, 0u, 1u}, // graphs == 0
          StressOptions{2u, 2u, 1u, 1u, 1u}, // functions == graphs
          StressOptions{2u, 3u, 1u, 1u, 1u}, // functions > graphs
          StressOptions{3u, 0u, 1u, 1u, 1u}, // calls_per_graph > 0 with functions == 0
      };
      for (const StressOptions &bad : invalid_cases)
      {
        Project p;
        auto r = build_stress_project(p, bad);
        if (!check(r.is_err() && r.unwrap_err() == StressError::InvalidOptions, "InvalidOptions reported") ||
            !check_eq(p.graph_count(), 1u, "graph_count unchanged on InvalidOptions") ||
            !check_eq(p.function_count(), 0u, "function_count unchanged on InvalidOptions") ||
            !check_eq(p.graph(MAIN_GRAPH)->node_count(), 0u, "Main node_count unchanged on InvalidOptions"))
          return false;
      }

      // functions == 0 with calls_per_graph == 0 succeeds: only Main-kind graphs exist.
      {
        Project p;
        auto r = build_stress_project(p, StressOptions{3u, 0u, 2u, 0u, 1u});
        if (!check(r.is_ok(), "functions == 0 with calls_per_graph == 0 succeeds"))
          return false;
        const StressReport rep = r.unwrap();
        if (!check_eq(rep.graphs, 3u, "report.graphs == 3") ||
            !check_eq(rep.functions, 0u, "report.functions == 0") ||
            !check_eq(rep.calls, 0u, "report.calls == 0") ||
            !check_eq(rep.nodes, 54u, "report.nodes == 3*2*9") ||
            !check_eq(rep.edges, 48u, "report.edges == 3*2*8") ||
            !check_eq(p.graph_count(), 3u, "graph_count == 3") ||
            !check_eq(p.function_count(), 0u, "function_count == 0"))
          return false;
        for (GraphId gid = 0u; gid < 3u; ++gid)
        {
          if (!check(p.graph_kind(gid) == GraphKind::Main, "all graphs are Main-kind"))
            return false;
        }
      }

      return true;
    }

    auto round_trip() -> bool
    {
      Project orig;
      const StressOptions opts{4u, 2u, 2u, 2u, 5u};
      auto r_build = build_stress_project(orig, opts);
      if (!check(r_build.is_ok(), "build_stress_project succeeds"))
        return false;

      Vec<u8> bytes;
      orig.save(bytes);
      const String orig_text = orig.to_text();
      if (!check(!bytes.empty(), "save produces bytes") || !check(!orig_text.empty(), "to_text non-empty"))
        return false;

      auto r_load = Project::load(Span<const u8>(bytes.data(), bytes.size()), true);
      if (!check(r_load.is_ok(), "lazy load succeeds"))
        return false;

      au::memory::Box<Project> loaded = std::move(r_load).unwrap();
      return check(loaded->is_graph_loaded(MAIN_GRAPH), "Main graph loaded") &&
             check_not(loaded->is_graph_loaded(1u), "graph 1 still lazy before to_text") &&
             check_eq(loaded->to_text(), orig_text, "loaded to_text() equals original");
    }
  };

  const test::AutoRegister<StressBlock> _registered;
} // namespace
