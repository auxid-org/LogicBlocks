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
    (void)project;
    (void)layout;
    return au::fail(DemoError::BuildFailed);
  }
} // namespace lb
