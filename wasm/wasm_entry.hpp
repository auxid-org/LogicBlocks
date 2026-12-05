// LogicBlocks: The Visual Logic Engine
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
// Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
//
// This source code is licensed under the Apache License, Version 2.0.
// A copy of this license is included in the LICENSE file at the root of this project,
// and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.

#pragma once

// Include after `import logicblocks;` (which also exports `auxid`).
namespace lb::wasm
{
  // Registers host node templates passed to Engine::load_project() by lb_load_project().
  // Call before the page invokes lb_load_project(); defaults to none.
  auto set_host_templates(au::Vec<NodeTemplate> templates) -> void;
} // namespace lb::wasm
