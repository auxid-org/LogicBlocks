// LogicBlocks: The Visual Logic Engine
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
// Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
//
// This source code is licensed under the Apache License, Version 2.0.
// A copy of this license is included in the LICENSE file at the root of this project,
// and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.

export module logicblocks.stress;

import logicblocks.types;
import logicblocks.graph;
import logicblocks.project;
import logicblocks.demo;

export namespace lb
{
  enum class StressError : u8
  {
    GraphNotEmpty,  // Main has nodes (removed ones count), or the project has other graphs or functions
    InvalidOptions, // graphs == 0, functions >= graphs, or calls_per_graph > 0 with functions == 0
    BuildFailed,    // a Project or Graph call failed (a bug)
  };

  // The defaults give 1,000 graphs of about 1,000 nodes each: about 1M nodes in total.
  struct StressOptions
  {
    u32 graphs = 1000;         // total graphs, Main included
    u32 functions = 100;       // how many of them are function graphs
    u32 tiles_per_graph = 111; // demo tiles (DEMO_TILE_NODES nodes, DEMO_TILE_EDGES edges each) per graph
    u32 calls_per_graph = 4;   // call nodes per graph
    u32 seed = 1;              // 0 is treated as 1
  };

  struct StressReport
  {
    u32 graphs = 0;
    u32 functions = 0;
    u32 nodes = 0; // live nodes in all graphs, Entry and Return included
    u32 edges = 0; // live edges in all graphs
    u32 calls = 0; // call nodes
  };

  // Where generated content starts in every graph, so it clears a function's Entry and Return.
  inline constexpr f32 STRESS_TILES_TOP = 400.0f;
  inline constexpr f32 STRESS_CALLS_LEFT = -700.0f;
  inline constexpr f32 STRESS_CALL_SPACING = 200.0f;

  // Fills a fresh project (only an empty Main) with a large, deterministic workload:
  //   1. functions "fn_0" .. "fn_<functions - 1>", each (index: integer) -> (text: string), so they
  //      are graphs 1 .. functions;
  //   2. Main-kind graphs "graph_<k>" for k = functions + 1 .. graphs - 1, so graph ids follow on;
  //   3. in every graph, ascending, first its tiles and then its calls (step 4): tiles_per_graph
  //      (0 is allowed) demo tiles laid out exactly like build_demo_graph
  //      tiles (same nodes, values, edges and offsets within a tile, error tiles included) in a grid
  //      ceil(sqrt(tiles_per_graph)) tiles wide, tile i at
  //      ((i % width) * DEMO_TILE_WIDTH, STRESS_TILES_TOP + (i / width) * DEMO_TILE_HEIGHT),
  //      with i counted per graph;
  //   4. then calls_per_graph unconnected call nodes, call c at
  //      (STRESS_CALLS_LEFT, STRESS_TILES_TOP + c * STRESS_CALL_SPACING), each to function
  //      next() % functions, where next() is xorshift32 (x ^= x << 13; x ^= x >> 17; x ^= x << 5;
  //      return x) over one state seeded with `seed` and advanced once per call node, in graph
  //      order then call order.
  // Checks GraphNotEmpty, then InvalidOptions, before adding anything.
  auto build_stress_project(Project &project, const StressOptions &options) -> au::ResultT<StressReport, StressError>;
} // namespace lb
