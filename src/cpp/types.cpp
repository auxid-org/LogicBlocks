// LogicBlocks: The Visual Logic Engine
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
// Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
//
// This source code is licensed under the Apache License, Version 2.0.
// A copy of this license is included in the LICENSE file at the root of this project,
// and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.

module logicblocks.types;

namespace lb
{
  namespace
  {
    [[nodiscard]] auto is_ascii_digit(char c) noexcept -> bool
    {
      return c >= '0' && c <= '9';
    }

    [[nodiscard]] auto validate_integer(StringView text) noexcept -> bool
    {
      if (text.empty())
        return false;

      usize i = (text[0] == '-') ? 1u : 0u;
      if (i == text.size())
        return false;

      for (; i < text.size(); ++i)
      {
        if (!is_ascii_digit(text[i]))
          return false;
      }
      return true;
    }

    [[nodiscard]] auto validate_float(StringView text) noexcept -> bool
    {
      if (text.empty())
        return false;

      usize i = (text[0] == '-') ? 1u : 0u;
      if (i == text.size())
        return false;

      bool seen_dot = false;
      bool seen_digit = false;
      bool seen_digit_after_dot = false;

      for (; i < text.size(); ++i)
      {
        const char c = text[i];
        if (is_ascii_digit(c))
        {
          seen_digit = true;
          if (seen_dot)
            seen_digit_after_dot = true;
        }
        else if (c == '.')
        {
          if (seen_dot)
            return false;
          seen_dot = true;
        }
        else
        {
          return false;
        }
      }

      return seen_digit && (!seen_dot || seen_digit_after_dot);
    }
  } // namespace

  auto validate_value_text(ValueType type, StringView text) noexcept -> bool
  {
    switch (type)
    {
    case ValueType::None:
    case ValueType::String:
      return true;
    case ValueType::Boolean:
      return text == "true" || text == "false";
    case ValueType::Integer:
      return validate_integer(text);
    case ValueType::Float:
      return validate_float(text);
    }
    return false;
  }
} // namespace lb
