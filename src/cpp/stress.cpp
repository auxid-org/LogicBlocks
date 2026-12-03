// LogicBlocks: The Visual Logic Engine
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
// Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
//
// This source code is licensed under the Apache License, Version 2.0.
// A copy of this license is included in the LICENSE file at the root of this project,
// and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.

module logicblocks.stress;

namespace lb
{
  auto build_stress_project(Project &project, const StressOptions &options) -> au::ResultT<StressReport, StressError>
  {
    (void)project;
    (void)options;
    return au::fail(StressError::BuildFailed);
  }
} // namespace lb
