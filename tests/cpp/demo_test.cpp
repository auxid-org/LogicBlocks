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
  struct DemoFixture
  {
    TypeRegistry types;
    NodeLibrary library;
    Graph graph;

    DemoFixture() : graph(types)
    {
      add_builtin_templates(library, types);
    }
  };

  struct EmptyLibraryFixture
  {
    TypeRegistry types;
    NodeLibrary library;
    Graph graph;

    EmptyLibraryFixture() : graph(types)
    {
    }
  };

  struct ExpectedTileNode
  {
    const char *title;
    const char *value;
    f32 offset_x;
    f32 offset_y;
  };

  struct ExpectedTileEdge
  {
    NodeId src_node;
    u32 out_row;
    NodeId dst_node;
    u32 in_row;
  };

  constexpr ExpectedTileNode TILE_NODES[DEMO_TILE_NODES] = {
      {"Integer Value", "0", 0.0f, 0.0f},
      {"Integer Value", "9", 0.0f, 110.0f},
      {"Integer Value", "1", 0.0f, 220.0f},
      {"Boolean Value", "true", 0.0f, 330.0f},
      {"String Value", "item ", 0.0f, 440.0f},
      {"For Loop", "", 260.0f, 0.0f},
      {"Cast", "", 520.0f, 0.0f},
      {"If-Else", "", 520.0f, 200.0f},
      {"Concat Strings", "", 780.0f, 0.0f},
  };

  constexpr ExpectedTileEdge TILE_EDGES[DEMO_TILE_EDGES] = {
      {0u, 0u, 5u, 1u},
      {1u, 0u, 5u, 2u},
      {2u, 0u, 5u, 3u},
      {5u, 1u, 6u, 0u},
      {6u, 3u, 8u, 0u},
      {4u, 0u, 8u, 1u},
      {5u, 0u, 7u, 0u},
      {3u, 0u, 7u, 1u},
  };

  auto has_live_edge(const Graph &g, PinId src, PinId dst) -> bool
  {
    Vec<EdgeId> edges;
    g.pin_edges(src, edges);
    for (EdgeId e : edges)
    {
      if (g.is_edge_live(e) && g.edge_source(e) == src && g.edge_target(e) == dst)
        return true;
    }
    return false;
  }

  auto find_live_node(const Graph &g, StringView title, f32 x, f32 y) -> NodeId
  {
    for (NodeId n = 0u; n < g.node_count(); ++n)
    {
      if (!g.is_node_live(n) || g.node_title(n) != title)
        continue;
      const Aabb2D r = g.node_rect(n);
      const f32 dx = r.min_x - x;
      const f32 dy = r.min_y - y;
      if (dx >= -0.001f && dx <= 0.001f && dy >= -0.001f && dy <= 0.001f)
        return n;
    }
    return INVALID_INDEX;
  }

  struct DemoBlock final : test::Block
  {
    [[nodiscard]] auto get_name() const -> const char * override
    {
      return "lb::demo";
    }

    auto declare_tests() -> void override
    {
      add_test("empty_library", [this] { return empty_library(); });
      add_test("graph_not_empty", [this] { return graph_not_empty(); });
      add_test("error_order", [this] { return error_order(); });
      add_test("zero_tiles", [this] { return zero_tiles(); });
      add_test("single_tile_counts", [this] { return single_tile_counts(); });
      add_test("single_tile_nodes", [this] { return single_tile_nodes(); });
      add_test("single_tile_edges", [this] { return single_tile_edges(); });
      add_test("for_loop_inputs_wired", [this] { return for_loop_inputs_wired(); });
      add_test("tiles_do_not_overlap_inside", [this] { return tiles_do_not_overlap_inside(); });
      add_test("multi_tile_ids_and_origins", [this] { return multi_tile_ids_and_origins(); });
      add_test("nodes_inside_their_tile", [this] { return nodes_inside_their_tile(); });
      add_test("error_tiles", [this] { return error_tiles(); });
      add_test("default_layout", [this] { return default_layout(); });
      add_test("deterministic", [this] { return deterministic(); });
      add_test("project_counts_and_functions", [this] { return project_counts_and_functions(); });
      add_test("project_describe_graph", [this] { return project_describe_graph(); });
      add_test("project_count_up_graph", [this] { return project_count_up_graph(); });
      add_test("project_main_graph", [this] { return project_main_graph(); });
      add_test("project_errors", [this] { return project_errors(); });
    }

    auto empty_library() -> bool
    {
      EmptyLibraryFixture f;
      auto res = build_demo_graph(f.graph, f.library, DemoLayout{1u, 1u});
      if (!check(res.is_err(), "empty library fails"))
        return false;
      return check(res.unwrap_err() == DemoError::MissingTemplate, "reports MissingTemplate") &&
             check_eq(f.graph.node_count(), 0u, "graph stays empty");
    }

    auto graph_not_empty() -> bool
    {
      DemoFixture f;
      auto r_add = f.graph.instantiate(f.library, f.library.find("Integer Value"), 0.0f, 0.0f);
      if (!check(r_add.is_ok(), "instantiate initial node"))
        return false;
      const NodeId n = r_add.unwrap();

      auto r1 = build_demo_graph(f.graph, f.library, DemoLayout{1u, 1u});
      if (!check(r1.is_err(), "non-empty graph fails") ||
          !check(r1.unwrap_err() == DemoError::GraphNotEmpty, "reports GraphNotEmpty") ||
          !check_eq(f.graph.node_count(), 1u, "node_count unchanged"))
        return false;

      if (!check(f.graph.remove_node(n), "remove initial node") ||
          !check_eq(f.graph.live_node_count(), 0u, "live_node_count == 0"))
        return false;

      auto r2 = build_demo_graph(f.graph, f.library, DemoLayout{1u, 1u});
      if (!check(r2.is_err(), "graph with removed node fails"))
        return false;
      return check(r2.unwrap_err() == DemoError::GraphNotEmpty, "still reports GraphNotEmpty after remove") &&
             check_eq(f.graph.node_count(), 1u, "node_count remains unchanged");
    }

    auto error_order() -> bool
    {
      EmptyLibraryFixture f;
      NodeDesc desc;
      desc.title = "Existing";
      auto r_add = f.graph.add_node(desc);
      if (!check(r_add.is_ok(), "add node to empty-library graph"))
        return false;

      auto res = build_demo_graph(f.graph, f.library, DemoLayout{1u, 1u});
      if (!check(res.is_err(), "non-empty graph with empty library fails"))
        return false;
      return check(res.unwrap_err() == DemoError::GraphNotEmpty, "GraphNotEmpty reported before MissingTemplate") &&
             check_eq(f.graph.node_count(), 1u, "node_count unchanged");
    }

    auto zero_tiles() -> bool
    {
      DemoFixture f_zx;
      auto r_zx = build_demo_graph(f_zx.graph, f_zx.library, DemoLayout{0u, 5u});
      if (!check(r_zx.is_ok(), "{0, 5} succeeds") ||
          !check_eq(r_zx.unwrap(), 0u, "{0, 5} returns 0") ||
          !check_eq(f_zx.graph.node_count(), 0u, "{0, 5} adds no nodes") ||
          !check_eq(f_zx.graph.edge_count(), 0u, "{0, 5} adds no edges"))
        return false;

      DemoFixture f_zy;
      auto r_zy = build_demo_graph(f_zy.graph, f_zy.library, DemoLayout{5u, 0u});
      if (!check(r_zy.is_ok(), "{5, 0} succeeds"))
        return false;
      return check_eq(r_zy.unwrap(), 0u, "{5, 0} returns 0") &&
             check_eq(f_zy.graph.node_count(), 0u, "{5, 0} adds no nodes") &&
             check_eq(f_zy.graph.edge_count(), 0u, "{5, 0} adds no edges");
    }

    auto single_tile_counts() -> bool
    {
      DemoFixture f;
      auto res = build_demo_graph(f.graph, f.library, DemoLayout{1u, 1u});
      if (!check(res.is_ok(), "{1, 1} succeeds"))
        return false;
      return check_eq(res.unwrap(), 9u, "returns 9") &&
             check_eq(f.graph.node_count(), DEMO_TILE_NODES, "node_count == DEMO_TILE_NODES") &&
             check_eq(f.graph.live_node_count(), DEMO_TILE_NODES, "live_node_count == DEMO_TILE_NODES") &&
             check_eq(f.graph.edge_count(), DEMO_TILE_EDGES, "edge_count == DEMO_TILE_EDGES") &&
             check_eq(f.graph.live_edge_count(), DEMO_TILE_EDGES, "live_edge_count == DEMO_TILE_EDGES") &&
             check_eq(f.graph.error_node_count(), 0u, "error_node_count == 0");
    }

    auto single_tile_nodes() -> bool
    {
      DemoFixture f;
      auto res = build_demo_graph(f.graph, f.library, DemoLayout{1u, 1u});
      if (!check(res.is_ok(), "{1, 1} succeeds"))
        return false;

      for (u32 k = 0; k < DEMO_TILE_NODES; ++k)
      {
        const ExpectedTileNode &exp = TILE_NODES[k];
        const TemplateId tid = f.library.find(exp.title);
        const Aabb2D rect = f.graph.node_rect(k);
        if (!check_eq(f.graph.node_title(k), exp.title, "node title matches template") ||
            !check_eq(f.graph.node_template(k), tid, "node template matches library.find") ||
            !check_eq(f.graph.node_value(k), exp.value, "node value matches spec") ||
            !check_approx(rect.min_x, exp.offset_x, "node rect min_x matches offset") ||
            !check_approx(rect.min_y, exp.offset_y, "node rect min_y matches offset"))
          return false;
      }
      return true;
    }

    auto single_tile_edges() -> bool
    {
      DemoFixture f;
      auto res = build_demo_graph(f.graph, f.library, DemoLayout{1u, 1u});
      if (!check(res.is_ok(), "{1, 1} succeeds"))
        return false;

      for (u32 e = 0; e < DEMO_TILE_EDGES; ++e)
      {
        const ExpectedTileEdge &exp = TILE_EDGES[e];
        const PinId src_pin = f.graph.node_output(exp.src_node, exp.out_row);
        const PinId dst_pin = f.graph.node_input(exp.dst_node, exp.in_row);
        if (!check(f.graph.is_edge_live(e), "edge is live") ||
            !check_eq(f.graph.edge_source(e), src_pin, "edge_source matches documented output") ||
            !check_eq(f.graph.edge_target(e), dst_pin, "edge_target matches documented input"))
          return false;
      }
      return true;
    }

    auto for_loop_inputs_wired() -> bool
    {
      DemoFixture f;
      auto res = build_demo_graph(f.graph, f.library, DemoLayout{1u, 1u});
      if (!check(res.is_ok(), "{1, 1} succeeds"))
        return false;

      constexpr NodeId for_loop = 5u;
      return check_eq(f.graph.pin_edge_count(f.graph.node_input(for_loop, 0u)), 0u, "For Loop exec input has 0 edges") &&
             check_eq(f.graph.pin_edge_count(f.graph.node_input(for_loop, 1u)), 1u, "For Loop input 1 has 1 edge") &&
             check_eq(f.graph.pin_edge_count(f.graph.node_input(for_loop, 2u)), 1u, "For Loop input 2 has 1 edge") &&
             check_eq(f.graph.pin_edge_count(f.graph.node_input(for_loop, 3u)), 1u, "For Loop input 3 has 1 edge");
    }

    auto tiles_do_not_overlap_inside() -> bool
    {
      DemoFixture f;
      auto res = build_demo_graph(f.graph, f.library, DemoLayout{1u, 1u});
      if (!check(res.is_ok(), "{1, 1} succeeds"))
        return false;

      for (u32 a = 0; a < DEMO_TILE_NODES; ++a)
      {
        const Aabb2D ra = f.graph.node_rect(a);
        if (!check(ra.is_valid(), "node rect a valid"))
          return false;
        for (u32 b = a + 1u; b < DEMO_TILE_NODES; ++b)
        {
          const Aabb2D rb = f.graph.node_rect(b);
          if (!check(rb.is_valid(), "node rect b valid"))
            return false;
          const bool overlaps =
              ra.min_x < rb.max_x && ra.max_x > rb.min_x && ra.min_y < rb.max_y && ra.max_y > rb.min_y;
          if (!check_not(overlaps, "tile 0 nodes do not overlap"))
            return false;
        }
      }
      return true;
    }

    auto multi_tile_ids_and_origins() -> bool
    {
      DemoFixture f;
      constexpr u32 tiles_x = 3u;
      constexpr u32 tiles_y = 2u;
      auto res = build_demo_graph(f.graph, f.library, DemoLayout{tiles_x, tiles_y});
      if (!check(res.is_ok(), "{3, 2} succeeds") || !check_eq(res.unwrap(), 54u, "{3, 2} returns 54"))
        return false;

      constexpr u32 tile_count = tiles_x * tiles_y;
      for (u32 i = 0; i < tile_count; ++i)
      {
        const u32 tx = i % tiles_x;
        const u32 ty = i / tiles_x;
        const f32 origin_x = static_cast<f32>(tx) * DEMO_TILE_WIDTH;
        const f32 origin_y = static_cast<f32>(ty) * DEMO_TILE_HEIGHT;

        for (u32 k = 0; k < DEMO_TILE_NODES; ++k)
        {
          const NodeId nid = i * DEMO_TILE_NODES + k;
          const Aabb2D rect = f.graph.node_rect(nid);
          if (!check_approx(rect.min_x, origin_x + TILE_NODES[k].offset_x, "multi-tile node min_x") ||
              !check_approx(rect.min_y, origin_y + TILE_NODES[k].offset_y, "multi-tile node min_y") ||
              !check_eq(f.graph.node_title(nid), f.graph.node_title(k), "multi-tile node title matches tile 0"))
            return false;
        }

        for (u32 e = 0; e < DEMO_TILE_EDGES; ++e)
        {
          const EdgeId eid = i * DEMO_TILE_EDGES + e;
          const NodeId exp_src = i * DEMO_TILE_NODES + TILE_EDGES[e].src_node;
          const NodeId exp_dst = i * DEMO_TILE_NODES + TILE_EDGES[e].dst_node;
          if (!check_eq(f.graph.pin_node(f.graph.edge_source(eid)), exp_src, "multi-tile edge source node") ||
              !check_eq(f.graph.pin_node(f.graph.edge_target(eid)), exp_dst, "multi-tile edge target node"))
            return false;
        }
      }
      return true;
    }

    auto nodes_inside_their_tile() -> bool
    {
      DemoFixture f;
      constexpr u32 tiles_x = 4u;
      constexpr u32 tiles_y = 3u;
      auto res = build_demo_graph(f.graph, f.library, DemoLayout{tiles_x, tiles_y});
      if (!check(res.is_ok(), "{4, 3} succeeds"))
        return false;

      constexpr u32 tile_count = tiles_x * tiles_y;
      for (u32 i = 0; i < tile_count; ++i)
      {
        const u32 tx = i % tiles_x;
        const u32 ty = i / tiles_x;
        const f32 origin_x = static_cast<f32>(tx) * DEMO_TILE_WIDTH;
        const f32 origin_y = static_cast<f32>(ty) * DEMO_TILE_HEIGHT;

        for (u32 k = 0; k < DEMO_TILE_NODES; ++k)
        {
          const Aabb2D r = f.graph.node_rect(i * DEMO_TILE_NODES + k);
          if (!check(r.is_valid(), "node rect valid") ||
              !check(r.min_x >= origin_x, "node min_x >= tile origin_x") ||
              !check(r.min_y >= origin_y, "node min_y >= tile origin_y") ||
              !check(r.max_x <= origin_x + DEMO_TILE_WIDTH, "node max_x <= tile right") ||
              !check(r.max_y <= origin_y + DEMO_TILE_HEIGHT, "node max_y <= tile bottom"))
            return false;
        }
      }
      return true;
    }

    auto error_tiles() -> bool
    {
      DemoFixture f;
      constexpr u32 tiles_x = 5u;
      constexpr u32 tiles_y = 4u;
      constexpr u32 tile_count = tiles_x * tiles_y;
      auto res = build_demo_graph(f.graph, f.library, DemoLayout{tiles_x, tiles_y});
      if (!check(res.is_ok(), "{5, 4} succeeds"))
        return false;

      u32 expected_errors = 0u;
      for (u32 i = 0; i < tile_count; ++i)
      {
        if (i % DEMO_ERROR_STRIDE == DEMO_ERROR_OFFSET)
          ++expected_errors;
      }

      if (!check_eq(f.graph.error_node_count(), expected_errors, "error_node_count matches error tiles"))
        return false;

      for (u32 i = 0; i < tile_count; ++i)
      {
        const bool is_error_tile = (i % DEMO_ERROR_STRIDE) == DEMO_ERROR_OFFSET;
        for (u32 k = 0; k < DEMO_TILE_NODES; ++k)
        {
          const NodeId nid = i * DEMO_TILE_NODES + k;
          const bool expect_err = is_error_tile && (k == 2u);
          if (!check_eq(f.graph.node_has_error(nid), expect_err, "node_has_error matches error tile step"))
            return false;
          if (expect_err && !check_eq(f.graph.node_value(nid), "1.5", "error tile step value is 1.5"))
            return false;
        }
      }

      return check_eq(f.graph.node_value(2u), "1", "tile 0 step value is 1") &&
             check_not(f.graph.node_has_error(2u), "tile 0 step has no error");
    }

    auto default_layout() -> bool
    {
      DemoFixture f;
      const DemoLayout layout{};
      if (!check_eq(layout.tiles_x, 20u, "default tiles_x == 20") ||
          !check_eq(layout.tiles_y, 15u, "default tiles_y == 15"))
        return false;

      auto res = build_demo_graph(f.graph, f.library, layout);
      if (!check(res.is_ok(), "default layout succeeds"))
        return false;

      constexpr u32 expected_nodes = 300u * DEMO_TILE_NODES;
      constexpr u32 expected_edges = 300u * DEMO_TILE_EDGES;
      return check_eq(res.unwrap(), expected_nodes, "returns 300 * DEMO_TILE_NODES") &&
             check_eq(f.graph.node_count(), expected_nodes, "node_count == 300 * DEMO_TILE_NODES") &&
             check_eq(f.graph.live_node_count(), expected_nodes, "live_node_count == 300 * DEMO_TILE_NODES") &&
             check_eq(f.graph.edge_count(), expected_edges, "edge_count == 300 * DEMO_TILE_EDGES") &&
             check_eq(f.graph.live_edge_count(), expected_edges, "live_edge_count == 300 * DEMO_TILE_EDGES");
    }

    auto deterministic() -> bool
    {
      DemoFixture f1;
      DemoFixture f2;
      auto r1 = build_demo_graph(f1.graph, f1.library, DemoLayout{2u, 2u});
      auto r2 = build_demo_graph(f2.graph, f2.library, DemoLayout{2u, 2u});
      if (!check(r1.is_ok(), "first {2, 2} build succeeds") ||
          !check(r2.is_ok(), "second {2, 2} build succeeds") ||
          !check_eq(r1.unwrap(), r2.unwrap(), "same returned node count") ||
          !check_eq(f1.graph.node_count(), f2.graph.node_count(), "same node_count"))
        return false;

      const u32 count = f1.graph.node_count();
      for (u32 n = 0; n < count; ++n)
      {
        const Aabb2D rect1 = f1.graph.node_rect(n);
        const Aabb2D rect2 = f2.graph.node_rect(n);
        if (!check_eq(f1.graph.node_title(n), f2.graph.node_title(n), "deterministic node title") ||
            !check_eq(f1.graph.node_value(n), f2.graph.node_value(n), "deterministic node value") ||
            !check_approx(rect1.min_x, rect2.min_x, "deterministic rect min_x") ||
            !check_approx(rect1.min_y, rect2.min_y, "deterministic rect min_y") ||
            !check_approx(rect1.max_x, rect2.max_x, "deterministic rect max_x") ||
            !check_approx(rect1.max_y, rect2.max_y, "deterministic rect max_y"))
          return false;
      }
      return true;
    }

    auto project_counts_and_functions() -> bool
    {
      Project p;
      auto res = build_demo_project(p, DemoLayout{1u, 1u});
      if (!check(res.is_ok(), "build_demo_project {1, 1} succeeds"))
        return false;

      constexpr u32 expected_total = 9u + 3u + 5u + 5u;
      if (!check_eq(res.unwrap(), expected_total, "returns 22 total nodes") ||
          !check_eq(p.function_count(), 2u, "function_count == 2") ||
          !check_eq(p.graph_count(), 3u, "graph_count == 3"))
        return false;

      const SymbolId fn_describe = p.find_function("Describe");
      const SymbolId fn_count_up = p.find_function("Count Up");
      if (!check_eq(fn_describe, 0u, "Describe has SymbolId 0") ||
          !check_eq(p.function_graph(fn_describe), 1u, "Describe has GraphId 1") ||
          !check_eq(fn_count_up, 1u, "Count Up has SymbolId 1") ||
          !check_eq(p.function_graph(fn_count_up), 2u, "Count Up has GraphId 2"))
        return false;

      const Graph *g_main = p.graph(MAIN_GRAPH);
      const Graph *g_desc = p.graph(1u);
      const Graph *g_cu = p.graph(2u);
      return check(g_main != nullptr && g_desc != nullptr && g_cu != nullptr, "all 3 graphs exist") &&
             check_eq(g_main->node_count(), 12u, "Main has 9 tile + 3 extra nodes") &&
             check_eq(g_desc->node_count(), 5u, "Describe has 5 nodes") &&
             check_eq(g_cu->node_count(), 5u, "Count Up has 5 nodes");
    }

    auto project_describe_graph() -> bool
    {
      Project p;
      auto res = build_demo_project(p, DemoLayout{1u, 1u});
      if (!check(res.is_ok(), "build_demo_project {1, 1} succeeds"))
        return false;

      const SymbolId fn_desc = p.find_function("Describe");
      const Graph *g = p.graph(p.function_graph(fn_desc));
      if (!check(g != nullptr, "Describe graph exists"))
        return false;

      const NodeId entry = p.function_entry(fn_desc);
      const NodeId ret = p.function_return(fn_desc);
      const NodeId n_cast = find_live_node(*g, "Cast", 240.0f, 100.0f);
      const NodeId n_str = find_live_node(*g, "String Value", 240.0f, 300.0f);
      const NodeId n_concat = find_live_node(*g, "Concat Strings", 480.0f, 160.0f);

      if (!check_neq(n_cast, INVALID_INDEX, "Cast at (240, 100)") ||
          !check_neq(n_str, INVALID_INDEX, "String Value at (240, 300)") ||
          !check_neq(n_concat, INVALID_INDEX, "Concat Strings at (480, 160)") ||
          !check_eq(g->node_value(n_str), "item ", "String Value is \"item \"") ||
          !check_eq(g->live_edge_count(), 5u, "Describe has 5 live edges"))
        return false;

      return check(has_live_edge(*g, g->node_output(entry, 0u), g->node_input(ret, 0u)),
                   "Entry exec -> Return exec") &&
             check(has_live_edge(*g, g->node_output(entry, 1u), g->node_input(n_cast, 0u)),
                   "Entry index -> Cast in 0") &&
             check(has_live_edge(*g, g->node_output(n_str, 0u), g->node_input(n_concat, 0u)),
                   "String Value -> Concat A") &&
             check(has_live_edge(*g, g->node_output(n_cast, 3u), g->node_input(n_concat, 1u)),
                   "Cast String -> Concat B") &&
             check(has_live_edge(*g, g->node_output(n_concat, 0u), g->node_input(ret, 1u)),
                   "Concat Result -> Return text");
    }

    auto project_count_up_graph() -> bool
    {
      Project p;
      auto res = build_demo_project(p, DemoLayout{1u, 1u});
      if (!check(res.is_ok(), "build_demo_project {1, 1} succeeds"))
        return false;

      const SymbolId fn_desc = p.find_function("Describe");
      const SymbolId fn_cu = p.find_function("Count Up");
      const GraphId gid_cu = p.function_graph(fn_cu);
      const Graph *g = p.graph(gid_cu);
      if (!check(g != nullptr, "Count Up graph exists"))
        return false;

      const NodeId entry = p.function_entry(fn_cu);
      const NodeId ret = p.function_return(fn_cu);
      const NodeId n_loop = find_live_node(*g, "For Loop", 260.0f, 0.0f);
      const NodeId n_step = find_live_node(*g, "Integer Value", 0.0f, 200.0f);
      const NodeId n_call = find_live_node(*g, "Describe", 520.0f, 120.0f);

      if (!check_neq(n_loop, INVALID_INDEX, "For Loop at (260, 0)") ||
          !check_neq(n_step, INVALID_INDEX, "Integer Value at (0, 200)") ||
          !check_eq(g->node_value(n_step), "1", "Integer Value is \"1\"") ||
          !check_neq(n_call, INVALID_INDEX, "Describe call at (520, 120)") ||
          !check(g->node_kind(n_call) == NodeKind::Call, "Describe node is Call") ||
          !check_eq(g->node_symbol(n_call), fn_desc, "Describe call node_symbol == 0"))
        return false;

      const Vec<CallSite> desc_usages = p.find_usages(fn_desc);
      if (!check_eq(static_cast<u32>(desc_usages.size()), 1u, "1 usage of Describe") ||
          !check_eq(desc_usages[0].graph, gid_cu, "Describe usage in GraphId 2") ||
          !check_eq(desc_usages[0].node, n_call, "Describe usage node matches n_call"))
        return false;

      return check_not(has_live_edge(*g, g->node_output(entry, 0u), g->node_input(ret, 0u)),
                       "Entry exec -> Return exec removed") &&
             check_eq(g->live_edge_count(), 7u, "Count Up has 7 live edges") &&
             check(has_live_edge(*g, g->node_output(entry, 0u), g->node_input(n_loop, 0u)),
                   "Entry exec -> For Loop in 0") &&
             check(has_live_edge(*g, g->node_output(entry, 1u), g->node_input(n_loop, 1u)),
                   "Entry first -> For Loop in 1") &&
             check(has_live_edge(*g, g->node_output(entry, 2u), g->node_input(n_loop, 2u)),
                   "Entry last -> For Loop in 2") &&
             check(has_live_edge(*g, g->node_output(n_step, 0u), g->node_input(n_loop, 3u)),
                   "Integer Value -> For Loop in 3") &&
             check(has_live_edge(*g, g->node_output(n_loop, 0u), g->node_input(n_call, 0u)),
                   "For Loop Loop Body -> Describe exec in") &&
             check(has_live_edge(*g, g->node_output(n_loop, 1u), g->node_input(n_call, 1u)),
                   "For Loop Index -> Describe index") &&
             check(has_live_edge(*g, g->node_output(n_loop, 2u), g->node_input(ret, 0u)),
                   "For Loop Completed -> Return exec");
    }

    auto project_main_graph() -> bool
    {
      Project p;
      auto res = build_demo_project(p, DemoLayout{1u, 1u});
      if (!check(res.is_ok(), "build_demo_project {1, 1} succeeds"))
        return false;

      const Graph *g_main = p.graph(MAIN_GRAPH);
      if (!check(g_main != nullptr, "Main graph exists") ||
          !check_eq(g_main->node_count(), 12u, "Main has 12 nodes"))
        return false;

      // Tile nodes still occupy ids 0..8 (build_demo_graph runs first).
      for (u32 k = 0u; k < DEMO_TILE_NODES; ++k)
      {
        const Aabb2D rect = g_main->node_rect(k);
        if (!check_eq(g_main->node_title(k), TILE_NODES[k].title, "tile node id preserved") ||
            !check_approx(rect.min_x, TILE_NODES[k].offset_x, "tile node min_x preserved") ||
            !check_approx(rect.min_y, TILE_NODES[k].offset_y, "tile node min_y preserved"))
          return false;
      }

      const SymbolId fn_cu = p.find_function("Count Up");
      const NodeId n_first = find_live_node(*g_main, "Integer Value", -700.0f, 0.0f);
      const NodeId n_last = find_live_node(*g_main, "Integer Value", -700.0f, 110.0f);
      const NodeId n_call = find_live_node(*g_main, "Count Up", -440.0f, 0.0f);

      if (!check_neq(n_first, INVALID_INDEX, "first value at (-700, 0)") ||
          !check_neq(n_last, INVALID_INDEX, "last value at (-700, 110)") ||
          !check_eq(g_main->node_value(n_first), "0", "first value is \"0\"") ||
          !check_eq(g_main->node_value(n_last), "9", "last value is \"9\"") ||
          !check_neq(n_call, INVALID_INDEX, "Count Up call at (-440, 0)") ||
          !check(g_main->node_kind(n_call) == NodeKind::Call, "Count Up node is Call") ||
          !check_eq(g_main->node_symbol(n_call), fn_cu, "Count Up call symbol matches"))
        return false;

      const Vec<CallSite> cu_usages = p.find_usages(fn_cu);
      return check_eq(static_cast<u32>(cu_usages.size()), 1u, "1 usage of Count Up") &&
             check_eq(cu_usages[0].graph, MAIN_GRAPH, "Count Up usage in MAIN_GRAPH") &&
             check_eq(cu_usages[0].node, n_call, "Count Up usage node matches n_call") &&
             check(has_live_edge(*g_main, g_main->node_output(n_first, 0u), g_main->node_input(n_call, 1u)),
                   "first value wired to Count Up first") &&
             check(has_live_edge(*g_main, g_main->node_output(n_last, 0u), g_main->node_input(n_call, 2u)),
                   "last value wired to Count Up last");
    }

    auto project_errors() -> bool
    {
      // Main already has a node.
      Project p_node;
      auto r_inst =
          p_node.graph(MAIN_GRAPH)->instantiate(p_node.library(), p_node.library().find("Integer Value"), 0.0f, 0.0f);
      if (!check(r_inst.is_ok(), "instantiate node in Main"))
        return false;

      auto r_err1 = build_demo_project(p_node, DemoLayout{1u, 1u});
      if (!check(r_err1.is_err() && r_err1.unwrap_err() == DemoError::GraphNotEmpty,
                 "GraphNotEmpty when Main has a node") ||
          !check_eq(p_node.graph_count(), 1u, "graph_count unchanged on Main non-empty") ||
          !check_eq(p_node.function_count(), 0u, "function_count unchanged on Main non-empty") ||
          !check_eq(p_node.graph(MAIN_GRAPH)->node_count(), 1u, "Main node_count unchanged"))
        return false;

      // Main is empty, but a function already exists.
      Project p_fn;
      if (!check(p_fn.add_function("Existing", Signature{}).is_ok(), "add existing function"))
        return false;

      auto r_err2 = build_demo_project(p_fn, DemoLayout{1u, 1u});
      return check(r_err2.is_err() && r_err2.unwrap_err() == DemoError::GraphNotEmpty,
                   "GraphNotEmpty when a function already exists") &&
             check_eq(p_fn.graph_count(), 2u, "graph_count unchanged when function exists") &&
             check_eq(p_fn.function_count(), 1u, "function_count unchanged when function exists") &&
             check_eq(p_fn.graph(MAIN_GRAPH)->node_count(), 0u, "Main remains empty when function exists");
    }
  };

  const test::AutoRegister<DemoBlock> _registered;
} // namespace
