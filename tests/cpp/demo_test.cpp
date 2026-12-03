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
  };

  const test::AutoRegister<DemoBlock> _registered;
} // namespace
