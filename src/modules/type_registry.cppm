// LogicBlocks: The Visual Logic Engine
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
// Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
//
// This source code is licensed under the Apache License, Version 2.0.
// A copy of this license is included in the LICENSE file at the root of this project,
// and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.

export module logicblocks.type_registry;

import logicblocks.types;

export namespace lb
{
  // Two types every registry has, at fixed ids.
  inline constexpr PinTypeId EXEC_TYPE = 0u; // name "exec": control flow
  inline constexpr PinTypeId ANY_TYPE = 1u;  // name "any": data wildcard

  // A deterministic colour for a type name: the same name always gives the same colour. Never
  // white or grey (EXEC_TYPE's white and the unknown-type grey stay distinct). Alpha is 255.
  [[nodiscard]] auto default_type_color(StringView name) noexcept -> u32;

  // Interns pin type names into compact PinTypeIds and holds each type's colour. A project has one
  // registry shared by all its graphs, so the same name has the same id everywhere.
  // Names are case-sensitive and never removed.
  class TypeRegistry
  {
public:
    // Registers "exec" (EXEC_TYPE, white 0xFFFFFFFF) and "any" (ANY_TYPE, amber) first.
    TypeRegistry();

    // Returns the id for `name`, registering it if new. A new type gets `rgba`, or
    // default_type_color(name) when `rgba` is 0. For an existing type a non-zero `rgba` replaces
    // its colour, except that exec and any keep theirs. Returns INVALID_PIN_TYPE for an empty name or when the registry is full
    // (INVALID_PIN_TYPE ids).
    auto add(StringView name, u32 rgba = 0u) -> PinTypeId;

    // INVALID_PIN_TYPE if `name` is not registered.
    [[nodiscard]] auto find(StringView name) const -> PinTypeId;

    [[nodiscard]] auto count() const noexcept -> u32;
    [[nodiscard]] auto is_valid(PinTypeId id) const noexcept -> bool;

    // Empty view for an invalid id.
    [[nodiscard]] auto name(PinTypeId id) const noexcept -> StringView;
    // UNKNOWN_TYPE_COLOR for an invalid id.
    [[nodiscard]] auto color(PinTypeId id) const noexcept -> u32;

    [[nodiscard]] auto is_exec(PinTypeId id) const noexcept -> bool
    {
      return id == EXEC_TYPE;
    }
    [[nodiscard]] auto is_any(PinTypeId id) const noexcept -> bool
    {
      return id == ANY_TYPE;
    }

    // Whether pins of these types may be wired together (the order does not matter):
    //   - both ids valid;
    //   - exec only with exec;
    //   - otherwise equal ids, or either side is ANY_TYPE.
    [[nodiscard]] auto compatible(PinTypeId a, PinTypeId b) const noexcept -> bool;

    static constexpr u32 UNKNOWN_TYPE_COLOR = 0xFFAAAAAAu; // rgba(0xAA, 0xAA, 0xAA, 0xFF)

private:
    Vec<String> m_names;
    Vec<u32> m_colors;
    au::HashMap<String, PinTypeId> m_by_name;
  };
} // namespace lb
