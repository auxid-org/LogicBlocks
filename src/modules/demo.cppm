// LogicBlocks: The Visual Logic Engine
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
// Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
//
// This source code is licensed under the Apache License, Version 2.0.
// A copy of this license is included in the LICENSE file at the root of this project,
// and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.

export module logicblocks.demo;

import logicblocks.types;
import logicblocks.node_library;
import logicblocks.graph;
import logicblocks.project;

export namespace lb
{
  enum class DemoError : u8
  {
    GraphNotEmpty,   // the graph already has nodes (removed ones count)
    MissingTemplate, // a built-in template the tile uses is not in the library
    BuildFailed,     // instantiate() or connect() failed (a bug, or a library that changed the built-ins)
  };

  struct DemoLayout
  {
    u32 tiles_x = 20;
    u32 tiles_y = 15;
  };

  inline constexpr u32 DEMO_TILE_NODES = 9;
  inline constexpr u32 DEMO_TILE_EDGES = 8;
  inline constexpr f32 DEMO_TILE_WIDTH = 1100.0f;
  inline constexpr f32 DEMO_TILE_HEIGHT = 640.0f;
  // Tiles whose row-major index i has i % DEMO_ERROR_STRIDE == DEMO_ERROR_OFFSET get an invalid Step.
  inline constexpr u32 DEMO_ERROR_STRIDE = 7;
  inline constexpr u32 DEMO_ERROR_OFFSET = 3;

  // Fills an empty graph with tiles_x * tiles_y copies of one small program built from the
  // built-in templates (add_builtin_templates). Tile i (row-major, i = ty * tiles_x + tx) has its
  // origin at (tx * DEMO_TILE_WIDTH, ty * DEMO_TILE_HEIGHT), owns the node ids
  // [i * DEMO_TILE_NODES, (i + 1) * DEMO_TILE_NODES) and the edge ids
  // [i * DEMO_TILE_EDGES, (i + 1) * DEMO_TILE_EDGES).
  //
  // Nodes of a tile, by local index k (template, value, top-left offset from the tile origin):
  //   0 Integer Value  "0"      (0,   0)    first index
  //   1 Integer Value  "9"      (0,   110)  last index
  //   2 Integer Value  "1"      (0,   220)  step; "1.5" (invalid, so flagged) in error tiles
  //   3 Boolean Value  "true"   (0,   330)
  //   4 String Value   "item "  (0,   440)
  //   5 For Loop                (260, 0)
  //   6 Cast                    (520, 0)
  //   7 If-Else                 (520, 200)
  //   8 Concat Strings          (780, 0)
  // Edges of a tile, by local index (output pin -> input pin):
  //   0 node0 out 0 -> For Loop in 1 (First Index)
  //   1 node1 out 0 -> For Loop in 2 (Last Index)
  //   2 node2 out 0 -> For Loop in 3 (Step)
  //   3 For Loop out 1 (Index) -> Cast in 0
  //   4 Cast out 3 (String) -> Concat Strings in 0 (A)
  //   5 node4 out 0 -> Concat Strings in 1 (B)
  //   6 For Loop out 0 (Loop Body) -> If-Else in 0
  //   7 node3 out 0 -> If-Else in 1 (Condition)
  //
  // Checks GraphNotEmpty, then MissingTemplate (only the seven templates named above), before
  // adding anything, even for a layout with no tiles; such a layout then succeeds and adds
  // nothing. Returns the number of nodes added.
  auto build_demo_graph(Graph &graph, const NodeLibrary &library, const DemoLayout &layout)
      -> au::ResultT<u32, DemoError>;

  // Fills a fresh project: first build_demo_graph() on the main graph (so the tiles keep node ids
  // from 0), then two functions that show navigation between graphs, then the Main nodes below. GraphNotEmpty if the main graph has nodes or the project already
  // has functions (checked first); otherwise the errors of build_demo_graph. Returns the number of
  // nodes added to all graphs, Entry and Return nodes included.
  //
  // "Describe" (index: integer) -> (text: string). Its graph, besides Entry (0, 0) and Return:
  //   Cast (240, 100), String Value "item " (240, 300), Concat Strings (480, 160).
  //   Edges: Entry "index" -> Cast in 0; String Value out 0 -> Concat in 0 (A);
  //   Cast out 3 (String) -> Concat in 1 (B); Concat out 0 -> Return "text". Entry exec -> Return
  //   exec stays.
  // "Count Up" (first: integer, last: integer) -> (). Its graph, besides Entry and Return:
  //   For Loop (260, 0), Integer Value "1" (0, 200), a call to Describe (520, 120).
  //   The Entry exec -> Return exec edge is removed; then Entry exec -> For Loop in 0,
  //   Entry "first" -> For Loop in 1, Entry "last" -> For Loop in 2, Integer Value -> For Loop in 3,
  //   For Loop out 0 (Loop Body) -> Describe call exec in, For Loop out 1 (Index) -> Describe
  //   "index", For Loop out 2 (Completed) -> Return exec.
  // Main, left of the tiles: Integer Value "0" (-700, 0), Integer Value "9" (-700, 110) and a call to
  //   Count Up (-440, 0), with the values wired to "first" and "last".
  // Describe is added first, then Count Up, so on a project with no extra graphs they get
  // SymbolId 0 / GraphId 1 and SymbolId 1 / GraphId 2.
  auto build_demo_project(Project &project, const DemoLayout &layout) -> au::ResultT<u32, DemoError>;
} // namespace lb
