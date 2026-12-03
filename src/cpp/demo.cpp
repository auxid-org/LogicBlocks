// LogicBlocks: The Visual Logic Engine
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
// Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
//
// This source code is licensed under the Apache License, Version 2.0.
// A copy of this license is included in the LICENSE file at the root of this project,
// and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.

module logicblocks.demo;

namespace lb
{
  namespace
  {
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

    constexpr const char *TMPL_NAMES[static_cast<u32>(DemoTmpl::Count)] = {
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
  } // namespace

  auto build_demo_graph(Graph &graph, const NodeLibrary &library, const DemoLayout &layout)
      -> au::ResultT<u32, DemoError>
  {
    if (graph.node_count() != 0u)
      return au::fail(DemoError::GraphNotEmpty);

    constexpr u32 tmpl_count = static_cast<u32>(DemoTmpl::Count);
    TemplateId templates[tmpl_count]{};
    for (u32 t = 0u; t < tmpl_count; ++t)
    {
      templates[t] = library.find(TMPL_NAMES[t]);
      if (templates[t] == INVALID_TEMPLATE)
        return au::fail(DemoError::MissingTemplate);
    }

    if (layout.tiles_x == 0u || layout.tiles_y == 0u)
      return 0u;

    for (u32 ty = 0u; ty < layout.tiles_y; ++ty)
    {
      const f32 origin_y = static_cast<f32>(ty) * DEMO_TILE_HEIGHT;
      for (u32 tx = 0u; tx < layout.tiles_x; ++tx)
      {
        const f32 origin_x = static_cast<f32>(tx) * DEMO_TILE_WIDTH;
        const u32 tile_idx = ty * layout.tiles_x + tx;
        const bool is_error_tile = (tile_idx % DEMO_ERROR_STRIDE) == DEMO_ERROR_OFFSET;

        NodeId nodes[DEMO_TILE_NODES]{};
        for (u32 k = 0u; k < DEMO_TILE_NODES; ++k)
        {
          const TileNodeSpec &spec = TILE_NODES[k];
          const TemplateId tid = templates[static_cast<u32>(spec.tmpl)];
          auto r_node = graph.instantiate(library, tid, origin_x + spec.offset_x, origin_y + spec.offset_y);
          if (r_node.is_err())
            return au::fail(DemoError::BuildFailed);
          nodes[k] = r_node.unwrap();

          if (spec.value != nullptr)
          {
            const char *val = (is_error_tile && k == 2u) ? "1.5" : spec.value;
            // "1.5" fails integer validation on purpose so the error tile's step node is flagged.
            (void)graph.set_value(nodes[k], val);
          }
        }

        for (u32 e = 0u; e < DEMO_TILE_EDGES; ++e)
        {
          const TileEdgeSpec &edge = TILE_EDGES[e];
          const PinId src = graph.node_output(nodes[edge.src_node], edge.out_row);
          const PinId dst = graph.node_input(nodes[edge.dst_node], edge.in_row);
          auto r_edge = graph.connect(src, dst);
          if (r_edge.is_err())
            return au::fail(DemoError::BuildFailed);
        }
      }
    }

    return layout.tiles_x * layout.tiles_y * DEMO_TILE_NODES;
  }

  auto build_demo_project(Project &project, const DemoLayout &layout) -> au::ResultT<u32, DemoError>
  {
    Graph *main_graph = project.graph(MAIN_GRAPH);
    if (!main_graph || main_graph->node_count() != 0u || project.function_count() != 0u)
      return au::fail(DemoError::GraphNotEmpty);

    const NodeLibrary &library = project.library();
    auto r_main = build_demo_graph(*main_graph, library, layout);
    if (r_main.is_err())
      return r_main;
    u32 total_nodes = r_main.unwrap();

    const PinTypeId t_int = project.types().find("integer");
    const PinTypeId t_str = project.types().find("string");
    const TemplateId tmpl_int = library.find("Integer Value");
    const TemplateId tmpl_str = library.find("String Value");
    const TemplateId tmpl_cast = library.find("Cast");
    const TemplateId tmpl_concat = library.find("Concat Strings");
    const TemplateId tmpl_for = library.find("For Loop");
    if (t_int == INVALID_PIN_TYPE || t_str == INVALID_PIN_TYPE || tmpl_int == INVALID_TEMPLATE ||
        tmpl_str == INVALID_TEMPLATE || tmpl_cast == INVALID_TEMPLATE || tmpl_concat == INVALID_TEMPLATE ||
        tmpl_for == INVALID_TEMPLATE)
      return au::fail(DemoError::BuildFailed);

    const auto spawn = [&](Graph &g, TemplateId tmpl, f32 x, f32 y, NodeId &out) -> bool {
      auto res = g.instantiate(library, tmpl, x, y);
      if (res.is_err())
        return false;
      out = res.unwrap();
      return true;
    };
    const auto link = [](Graph &g, PinId src, PinId dst) -> bool {
      return g.connect(src, dst).is_ok();
    };

    // "Describe" (index: integer) -> (text: string)
    Signature sig_desc;
    sig_desc.inputs.push_back(Param{String("index"), t_int});
    sig_desc.outputs.push_back(Param{String("text"), t_str});
    auto r_desc = project.add_function("Describe", sig_desc);
    if (r_desc.is_err())
      return au::fail(DemoError::BuildFailed);
    const SymbolId fn_desc = r_desc.unwrap();
    Graph *g_desc = project.graph(project.function_graph(fn_desc));
    if (!g_desc)
      return au::fail(DemoError::BuildFailed);

    NodeId n_cast = INVALID_INDEX;
    NodeId n_str = INVALID_INDEX;
    NodeId n_concat = INVALID_INDEX;
    if (!spawn(*g_desc, tmpl_cast, 240.0f, 100.0f, n_cast) ||
        !spawn(*g_desc, tmpl_str, 240.0f, 300.0f, n_str) ||
        !spawn(*g_desc, tmpl_concat, 480.0f, 160.0f, n_concat))
      return au::fail(DemoError::BuildFailed);
    (void)g_desc->set_value(n_str, "item ");

    const NodeId desc_entry = project.function_entry(fn_desc);
    const NodeId desc_ret = project.function_return(fn_desc);
    if (!link(*g_desc, g_desc->node_output(desc_entry, 1u), g_desc->node_input(n_cast, 0u)) ||
        !link(*g_desc, g_desc->node_output(n_str, 0u), g_desc->node_input(n_concat, 0u)) ||
        !link(*g_desc, g_desc->node_output(n_cast, 3u), g_desc->node_input(n_concat, 1u)) ||
        !link(*g_desc, g_desc->node_output(n_concat, 0u), g_desc->node_input(desc_ret, 1u)))
      return au::fail(DemoError::BuildFailed);
    total_nodes += 5u;

    // "Count Up" (first: integer, last: integer) -> ()
    Signature sig_cu;
    sig_cu.inputs.push_back(Param{String("first"), t_int});
    sig_cu.inputs.push_back(Param{String("last"), t_int});
    auto r_cu = project.add_function("Count Up", sig_cu);
    if (r_cu.is_err())
      return au::fail(DemoError::BuildFailed);
    const SymbolId fn_cu = r_cu.unwrap();
    const GraphId gid_cu = project.function_graph(fn_cu);
    Graph *g_cu = project.graph(gid_cu);
    if (!g_cu)
      return au::fail(DemoError::BuildFailed);

    NodeId n_loop = INVALID_INDEX;
    NodeId n_step = INVALID_INDEX;
    if (!spawn(*g_cu, tmpl_for, 260.0f, 0.0f, n_loop) || !spawn(*g_cu, tmpl_int, 0.0f, 200.0f, n_step))
      return au::fail(DemoError::BuildFailed);
    (void)g_cu->set_value(n_step, "1");

    auto r_call_desc = project.add_call(gid_cu, fn_desc, 520.0f, 120.0f);
    if (r_call_desc.is_err())
      return au::fail(DemoError::BuildFailed);
    const NodeId n_call_desc = r_call_desc.unwrap();

    const NodeId cu_entry = project.function_entry(fn_cu);
    const NodeId cu_ret = project.function_return(fn_cu);
    Vec<EdgeId> entry_edges;
    g_cu->pin_edges(g_cu->node_output(cu_entry, 0u), entry_edges);
    for (EdgeId e : entry_edges)
      (void)g_cu->remove_edge(e);

    if (!link(*g_cu, g_cu->node_output(cu_entry, 0u), g_cu->node_input(n_loop, 0u)) ||
        !link(*g_cu, g_cu->node_output(cu_entry, 1u), g_cu->node_input(n_loop, 1u)) ||
        !link(*g_cu, g_cu->node_output(cu_entry, 2u), g_cu->node_input(n_loop, 2u)) ||
        !link(*g_cu, g_cu->node_output(n_step, 0u), g_cu->node_input(n_loop, 3u)) ||
        !link(*g_cu, g_cu->node_output(n_loop, 0u), g_cu->node_input(n_call_desc, 0u)) ||
        !link(*g_cu, g_cu->node_output(n_loop, 1u), g_cu->node_input(n_call_desc, 1u)) ||
        !link(*g_cu, g_cu->node_output(n_loop, 2u), g_cu->node_input(cu_ret, 0u)))
      return au::fail(DemoError::BuildFailed);
    total_nodes += 5u;

    // Main: call Count Up left of the tiles.
    NodeId n_first = INVALID_INDEX;
    NodeId n_last = INVALID_INDEX;
    if (!spawn(*main_graph, tmpl_int, -700.0f, 0.0f, n_first) ||
        !spawn(*main_graph, tmpl_int, -700.0f, 110.0f, n_last))
      return au::fail(DemoError::BuildFailed);
    (void)main_graph->set_value(n_first, "0");
    (void)main_graph->set_value(n_last, "9");

    auto r_call_cu = project.add_call(MAIN_GRAPH, fn_cu, -440.0f, 0.0f);
    if (r_call_cu.is_err())
      return au::fail(DemoError::BuildFailed);
    const NodeId n_call_cu = r_call_cu.unwrap();

    if (!link(*main_graph, main_graph->node_output(n_first, 0u), main_graph->node_input(n_call_cu, 1u)) ||
        !link(*main_graph, main_graph->node_output(n_last, 0u), main_graph->node_input(n_call_cu, 2u)))
      return au::fail(DemoError::BuildFailed);
    total_nodes += 3u;

    return total_nodes;
  }
} // namespace lb
