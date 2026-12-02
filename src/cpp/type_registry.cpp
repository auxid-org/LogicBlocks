// LogicBlocks: The Visual Logic Engine
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
// Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
//
// This source code is licensed under the Apache License, Version 2.0.
// A copy of this license is included in the LICENSE file at the root of this project,
// and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.

module;

#include <utility>

module logicblocks.type_registry;

namespace lb
{
  namespace
  {
    [[nodiscard]] auto fnv1a_32(StringView sv) noexcept -> u32
    {
      u32 hash = 2166136261u;
      for (char c : sv)
      {
        hash ^= static_cast<u8>(c);
        hash *= 16777619u;
      }
      return hash;
    }

    [[nodiscard]] auto to_u8_channel(f32 v) noexcept -> u8
    {
      const f32 scaled = v * 255.0f + 0.5f;
      if (scaled <= 0.0f)
        return 0u;
      if (scaled >= 255.0f)
        return 255u;
      return static_cast<u8>(scaled);
    }
  } // namespace

  auto default_type_color(StringView name) noexcept -> u32
  {
    const u32 hash = fnv1a_32(name);
    const f32 h6 = static_cast<f32>(hash % 360u) / 60.0f; // [0, 6)
    const u32 sector = static_cast<u32>(h6) % 6u;
    const f32 f = h6 - static_cast<f32>(sector);

    // Fixed saturation and lightness keep every generated colour chromatic (never white or grey).
    constexpr f32 s = 0.72f;
    constexpr f32 l = 0.56f;
    constexpr f32 abs_2l_m1 = (2.0f * l - 1.0f >= 0.0f) ? (2.0f * l - 1.0f) : (1.0f - 2.0f * l);
    constexpr f32 c = (1.0f - abs_2l_m1) * s;
    constexpr f32 m = l - 0.5f * c;
    const f32 x = c * ((sector & 1u) == 0u ? f : (1.0f - f));

    f32 r = 0.0f;
    f32 g = 0.0f;
    f32 b = 0.0f;
    switch (sector)
    {
    case 0u:
      r = c;
      g = x;
      break;
    case 1u:
      r = x;
      g = c;
      break;
    case 2u:
      g = c;
      b = x;
      break;
    case 3u:
      g = x;
      b = c;
      break;
    case 4u:
      r = x;
      b = c;
      break;
    default:
      r = c;
      b = x;
      break;
    }

    return pack_rgba8(to_u8_channel(r + m), to_u8_channel(g + m), to_u8_channel(b + m), 255u);
  }

  TypeRegistry::TypeRegistry()
  {
    add("exec", 0xFFFFFFFFu);
    add("any", pack_rgba8(0xF5, 0x9E, 0x0B, 0xFFu));
  }

  auto TypeRegistry::add(StringView name, u32 rgba) -> PinTypeId
  {
    if (name.empty())
      return INVALID_PIN_TYPE;

    if (const PinTypeId *existing = m_by_name.find(name))
    {
      const PinTypeId id = *existing;
      if (rgba != 0u && id != EXEC_TYPE && id != ANY_TYPE)
        m_colors[id] = rgba;
      return id;
    }

    if (m_names.size() >= static_cast<usize>(INVALID_PIN_TYPE))
      return INVALID_PIN_TYPE;

    const PinTypeId id = static_cast<PinTypeId>(m_names.size());
    const u32 color = (rgba != 0u) ? rgba : default_type_color(name);
    String owned(name);
    m_names.push_back(owned);
    m_colors.push_back(color);
    m_by_name.insert(std::move(owned), id);
    return id;
  }

  auto TypeRegistry::find(StringView name) const -> PinTypeId
  {
    if (const PinTypeId *id = m_by_name.find(name))
      return *id;
    return INVALID_PIN_TYPE;
  }

  auto TypeRegistry::count() const noexcept -> u32
  {
    return static_cast<u32>(m_names.size());
  }

  auto TypeRegistry::is_valid(PinTypeId id) const noexcept -> bool
  {
    return static_cast<usize>(id) < m_names.size();
  }

  auto TypeRegistry::name(PinTypeId id) const noexcept -> StringView
  {
    if (!is_valid(id))
      return {};
    return m_names[id];
  }

  auto TypeRegistry::color(PinTypeId id) const noexcept -> u32
  {
    if (!is_valid(id))
      return UNKNOWN_TYPE_COLOR;
    return m_colors[id];
  }

  auto TypeRegistry::compatible(PinTypeId a, PinTypeId b) const noexcept -> bool
  {
    if (!is_valid(a) || !is_valid(b))
      return false;
    if (is_exec(a) || is_exec(b))
      return is_exec(a) && is_exec(b);
    return a == b || is_any(a) || is_any(b);
  }
} // namespace lb
