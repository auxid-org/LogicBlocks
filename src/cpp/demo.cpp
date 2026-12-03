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
  auto build_demo_graph(Graph &graph, const NodeLibrary &library, const DemoLayout &layout)
      -> au::ResultT<u32, DemoError>
  {
    (void)graph;
    (void)library;
    (void)layout;
    return au::fail(DemoError::BuildFailed); // not implemented yet
  }
} // namespace lb
