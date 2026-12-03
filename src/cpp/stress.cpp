// LogicBlocks: The Visual Logic Engine
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
// Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
//
// This source code is licensed under the Apache License, Version 2.0.
// A copy of this license is included in the LICENSE file at the root of this project,
// and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.

module;

#include <cmath>
#include <cstdio>

module logicblocks.stress;

import logicblocks.node_library;

namespace lb
{
  namespace
  {
    // Duplicated from src/cpp/demo.cpp so logicblocks.demo exports nothing extra.
    enum class DemoTmpl : u8
    {
      IntVal = 0,
      BoolVal,
      StrVal,
      ForLoop,
      Cast,
      IfElse,
      ConcatStr,
      Count,
    };

    struct TileNodeSpec
    {
      DemoTmpl tmpl;
      f32 offset_x;
      f32 offset_y;
      const char *value;
    };

    struct TileEdgeSpec
    {
      u32 src_node;
      u32 out_row;
      u32 dst_node;
      u32 in_row;
    };

    constexpr u32 DEMO_TMPL_COUNT = static_cast<u32>(DemoTmpl::Count);

    constexpr const char *TMPL_NAMES[DEMO_TMPL_COUNT] = {
        "Integer Value",
        "Boolean Value",
        "String Value",
        "For Loop",
        "Cast",
        "If-Else",
        "Concat Strings",
    };

    constexpr TileNodeSpec TILE_NODES[DEMO_TILE_NODES] = {
        {DemoTmpl::IntVal,    0.0f,   0.0f,   "0"},
        {DemoTmpl::IntVal,    0.0f,   110.0f, "9"},
        {DemoTmpl::IntVal,    0.0f,   220.0f, "1"},
        {DemoTmpl::BoolVal,   0.0f,   330.0f, "true"},
        {DemoTmpl::StrVal,    0.0f,   440.0f, "item "},
        {DemoTmpl::ForLoop,   260.0f, 0.0f,   nullptr},
        {DemoTmpl::Cast,      520.0f, 0.0f,   nullptr},
        {DemoTmpl::IfElse,    520.0f, 200.0f, nullptr},
        {DemoTmpl::ConcatStr, 780.0f, 0.0f,   nullptr},
    };

    constexpr TileEdgeSpec TILE_EDGES[DEMO_TILE_EDGES] = {
        {0u, 0u, 5u, 1u},
        {1u, 0u, 5u, 2u},
        {2u, 0u, 5u, 3u},
        {5u, 1u, 6u, 0u},
        {6u, 3u, 8u, 0u},
        {4u, 0u, 8u, 1u},
        {5u, 0u, 7u, 0u},
        {3u, 0u, 7u, 1u},
    };

    [[nodiscard]] auto next_xorshift32(u32 &state) noexcept -> u32
    {
      state ^= state << 13u;
      state ^= state >> 17u;
      state ^= state << 5u;
      return state;
    }

    [[nodiscard]] auto build_demo_tile(Graph &graph, const NodeLibrary &library,
                                       const TemplateId templates[DEMO_TMPL_COUNT], f32 origin_x, f32 origin_y,
                                       bool error_tile) -> bool
    {
      NodeId nodes[DEMO_TILE_NODES]{};
      for (u32 k = 0u; k < DEMO_TILE_NODES; ++k)
      {
        const TileNodeSpec &spec = TILE_NODES[k];
        const TemplateId tid = templates[static_cast<u32>(spec.tmpl)];
        auto r_node = graph.instantiate(library, tid, origin_x + spec.offset_x, origin_y + spec.offset_y);
        if (r_node.is_err())
          return false;
        nodes[k] = r_node.unwrap();

        if (spec.value != nullptr)
        {
          const char *val = (error_tile && k == 2u) ? "1.5" : spec.value;
          (void)graph.set_value(nodes[k], val);
        }
      }

      for (u32 e = 0u; e < DEMO_TILE_EDGES; ++e)
      {
        const TileEdgeSpec &edge = TILE_EDGES[e];
        const PinId src = graph.node_output(nodes[edge.src_node], edge.out_row);
        const PinId dst = graph.node_input(nodes[edge.dst_node], edge.in_row);
        if (graph.connect(src, dst).is_err())
          return false;
      }

      return true;
    }
  } // namespace

  auto build_stress_project(Project &project, const StressOptions &options) -> au::ResultT<StressReport, StressError>
  {
    const Graph *main_graph = project.graph(MAIN_GRAPH);
    if (!main_graph || main_graph->node_count() != 0u || project.graph_count() != 1u || project.function_count() != 0u)
      return au::fail(StressError::GraphNotEmpty);

    if (options.graphs == 0u || options.functions >= options.graphs ||
        (options.calls_per_graph > 0u && options.functions == 0u))
      return au::fail(StressError::InvalidOptions);

    const NodeLibrary &library = project.library();
    TemplateId templates[DEMO_TMPL_COUNT]{};
    for (u32 t = 0u; t < DEMO_TMPL_COUNT; ++t)
    {
      templates[t] = library.find(TMPL_NAMES[t]);
      if (templates[t] == INVALID_TEMPLATE)
        return au::fail(StressError::BuildFailed);
    }

    const PinTypeId t_int = project.types().find("integer");
    const PinTypeId t_str = project.types().find("string");
    if (t_int == INVALID_PIN_TYPE || t_str == INVALID_PIN_TYPE)
      return au::fail(StressError::BuildFailed);

    Signature fn_sig;
    fn_sig.inputs.push_back(Param{String("index"), t_int});
    fn_sig.outputs.push_back(Param{String("text"), t_str});

    char name_buf[32];
    for (u32 f = 0u; f < options.functions; ++f)
    {
      const int n = std::snprintf(name_buf, sizeof(name_buf), "fn_%u", static_cast<unsigned>(f));
      if (n <= 0)
        return au::fail(StressError::BuildFailed);
      const StringView fn_name(name_buf, static_cast<usize>(n));
      if (project.add_function(fn_name, fn_sig).is_err())
        return au::fail(StressError::BuildFailed);
    }

    for (u32 k = options.functions + 1u; k < options.graphs; ++k)
    {
      const int n = std::snprintf(name_buf, sizeof(name_buf), "graph_%u", static_cast<unsigned>(k));
      if (n <= 0)
        return au::fail(StressError::BuildFailed);
      const StringView g_name(name_buf, static_cast<usize>(n));
      if (project.add_graph(g_name).is_err())
        return au::fail(StressError::BuildFailed);
    }

    const u32 grid_w =
        (options.tiles_per_graph > 0u) ? static_cast<u32>(std::ceil(std::sqrt(static_cast<f64>(options.tiles_per_graph))))
                                       : 1u;
    u32 rng = (options.seed == 0u) ? 1u : options.seed;

    for (GraphId gid = 0u; gid < options.graphs; ++gid)
    {
      Graph *g = project.graph(gid);
      if (!g)
        return au::fail(StressError::BuildFailed);

      for (u32 i = 0u; i < options.tiles_per_graph; ++i)
      {
        const f32 origin_x = static_cast<f32>(i % grid_w) * DEMO_TILE_WIDTH;
        const f32 origin_y = STRESS_TILES_TOP + static_cast<f32>(i / grid_w) * DEMO_TILE_HEIGHT;
        const bool is_error_tile = (i % DEMO_ERROR_STRIDE) == DEMO_ERROR_OFFSET;
        if (!build_demo_tile(*g, library, templates, origin_x, origin_y, is_error_tile))
          return au::fail(StressError::BuildFailed);
      }

      for (u32 c = 0u; c < options.calls_per_graph; ++c)
      {
        const SymbolId target_fn = next_xorshift32(rng) % options.functions;
        const f32 cy = STRESS_TILES_TOP + static_cast<f32>(c) * STRESS_CALL_SPACING;
        if (project.add_call(gid, target_fn, STRESS_CALLS_LEFT, cy).is_err())
          return au::fail(StressError::BuildFailed);
      }
    }

    StressReport report{};
    report.graphs = options.graphs;
    report.functions = options.functions;
    report.calls = options.graphs * options.calls_per_graph;
    report.nodes = options.functions * 2u + options.graphs * options.tiles_per_graph * DEMO_TILE_NODES + report.calls;
    report.edges = options.functions + options.graphs * options.tiles_per_graph * DEMO_TILE_EDGES;
    return report;
  }
} // namespace lb
