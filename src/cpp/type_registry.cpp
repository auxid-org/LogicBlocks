// LogicBlocks: The Visual Logic Engine
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
// Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
//
// This source code is licensed under the Apache License, Version 2.0.
// A copy of this license is included in the LICENSE file at the root of this project,
// and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.

module logicblocks.type_registry;

namespace lb
{
  auto default_type_color(StringView) noexcept -> u32
  {
    return 0u;
  }

  TypeRegistry::TypeRegistry() = default;

  auto TypeRegistry::add(StringView, u32) -> PinTypeId
  {
    return INVALID_PIN_TYPE;
  }

  auto TypeRegistry::find(StringView) const -> PinTypeId
  {
    return INVALID_PIN_TYPE;
  }

  auto TypeRegistry::count() const noexcept -> u32
  {
    return 0u;
  }

  auto TypeRegistry::is_valid(PinTypeId) const noexcept -> bool
  {
    return false;
  }

  auto TypeRegistry::name(PinTypeId) const noexcept -> StringView
  {
    return {};
  }

  auto TypeRegistry::color(PinTypeId) const noexcept -> u32
  {
    return 0u;
  }

  auto TypeRegistry::compatible(PinTypeId, PinTypeId) const noexcept -> bool
  {
    return false;
  }
} // namespace lb
