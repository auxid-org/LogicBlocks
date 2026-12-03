// LogicBlocks: The Visual Logic Engine
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
// Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
//
// This source code is licensed under the Apache License, Version 2.0.
// A copy of this license is included in the LICENSE file at the root of this project,
// and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.

module logicblocks.project;

import logicblocks.lbp_format;

namespace lb
{
  auto Project::save(Vec<u8> &out) -> void
  {
    out.clear();
  }

  auto Project::load(Span<const u8>, bool) -> au::ResultT<au::memory::Box<Project>, LoadError>
  {
    return au::fail(LoadError::TooSmall);
  }

  auto Project::is_graph_loaded(GraphId id) const noexcept -> bool
  {
    return id < m_graphs.size();
  }

  auto Project::to_text() -> String
  {
    return String();
  }

  auto Project::ensure_loaded(GraphId) -> void
  {
  }
} // namespace lb
