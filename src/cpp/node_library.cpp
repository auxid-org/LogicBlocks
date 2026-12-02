// LogicBlocks: The Visual Logic Engine
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
// Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
//
// This source code is licensed under the Apache License, Version 2.0.
// A copy of this license is included in the LICENSE file at the root of this project,
// and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.

module logicblocks.node_library;

namespace lb
{
  auto NodeLibrary::add(NodeTemplate, const TypeRegistry &) -> au::ResultT<TemplateId, LibraryError>
  {
    return au::fail(LibraryError::EmptyName);
  }

  auto NodeLibrary::find(StringView) const -> TemplateId
  {
    return INVALID_TEMPLATE;
  }

  auto NodeLibrary::get(TemplateId) const noexcept -> const NodeTemplate *
  {
    return nullptr;
  }

  auto NodeLibrary::count() const noexcept -> u32
  {
    return 0u;
  }

  auto add_builtin_templates(NodeLibrary &, TypeRegistry &) -> void
  {
  }
} // namespace lb
