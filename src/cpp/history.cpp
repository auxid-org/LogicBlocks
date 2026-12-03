// LogicBlocks: The Visual Logic Engine
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
// Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
//
// This source code is licensed under the Apache License, Version 2.0.
// A copy of this license is included in the LICENSE file at the root of this project,
// and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.

module logicblocks.history;

namespace lb
{
  History::History(u32 limit) : m_limit(limit)
  {
  }

  auto History::push(Edit edit) -> void
  {
    (void)edit;
  }

  auto History::undo(Graph &graph) -> bool
  {
    (void)graph;
    return false;
  }

  auto History::redo(Graph &graph) -> bool
  {
    (void)graph;
    return false;
  }

  auto History::clear() -> void
  {
  }

  auto History::can_undo() const noexcept -> bool
  {
    return false;
  }

  auto History::can_redo() const noexcept -> bool
  {
    return false;
  }

  auto History::undo_count() const noexcept -> u32
  {
    return 0u;
  }

  auto History::redo_count() const noexcept -> u32
  {
    return 0u;
  }

  auto History::limit() const noexcept -> u32
  {
    return 0u;
  }

  auto History::peek_undo() const noexcept -> const Edit *
  {
    return nullptr;
  }

  auto History::peek_redo() const noexcept -> const Edit *
  {
    return nullptr;
  }
} // namespace lb
