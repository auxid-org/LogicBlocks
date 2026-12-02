// LogicBlocks: The Visual Logic Engine
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
// Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
//
// This source code is licensed under the Apache License, Version 2.0.
// A copy of this license is included in the LICENSE file at the root of this project,
// and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.

#include <auxid/macros.hpp>

import auxid;
import auxid.test;
import logicblocks;

using namespace au;
using namespace lb;

namespace
{
  struct TypesBlock final : test::Block
  {
    [[nodiscard]] auto get_name() const -> const char * override
    {
      return "lb::types";
    }

    auto declare_tests() -> void override
    {
      add_test("validate_none", [this] { return validate_none(); });
      add_test("validate_string", [this] { return validate_string(); });
      add_test("validate_boolean", [this] { return validate_boolean(); });
      add_test("validate_integer", [this] { return validate_integer(); });
      add_test("validate_float", [this] { return validate_float(); });
      add_test("node_height_zero", [this] { return node_height_zero(); });
      add_test("node_height_rows", [this] { return node_height_rows(); });
    }

    auto validate_none() -> bool
    {
      return check(validate_value_text(ValueType::None, ""), "none accepts empty") &&
             check(validate_value_text(ValueType::None, "anything"), "none accepts text") &&
             check(validate_value_text(ValueType::None, "-0.5"), "none accepts numeric text");
    }

    auto validate_string() -> bool
    {
      return check(validate_value_text(ValueType::String, ""), "string accepts empty") &&
             check(validate_value_text(ValueType::String, "hello world"), "string accepts spaces") &&
             check(validate_value_text(ValueType::String, "123!@#"), "string accepts symbols");
    }

    auto validate_boolean() -> bool
    {
      return check(validate_value_text(ValueType::Boolean, "true"), "boolean accepts true") &&
             check(validate_value_text(ValueType::Boolean, "false"), "boolean accepts false") &&
             check_not(validate_value_text(ValueType::Boolean, ""), "boolean rejects empty") &&
             check_not(validate_value_text(ValueType::Boolean, "TRUE"), "boolean rejects TRUE") &&
             check_not(validate_value_text(ValueType::Boolean, "False"), "boolean rejects False") &&
             check_not(validate_value_text(ValueType::Boolean, "1"), "boolean rejects 1") &&
             check_not(validate_value_text(ValueType::Boolean, "0"), "boolean rejects 0") &&
             check_not(validate_value_text(ValueType::Boolean, "true "), "boolean rejects trailing space");
    }

    auto validate_integer() -> bool
    {
      return check(validate_value_text(ValueType::Integer, "0"), "integer accepts 0") &&
             check(validate_value_text(ValueType::Integer, "42"), "integer accepts 42") &&
             check(validate_value_text(ValueType::Integer, "-1"), "integer accepts -1") &&
             check(validate_value_text(ValueType::Integer, "-0"), "integer accepts -0") &&
             check(validate_value_text(ValueType::Integer, "9876543210"), "integer accepts multi-digit") &&
             check_not(validate_value_text(ValueType::Integer, ""), "integer rejects empty") &&
             check_not(validate_value_text(ValueType::Integer, "-"), "integer rejects lone -") &&
             check_not(validate_value_text(ValueType::Integer, "+1"), "integer rejects +1") &&
             check_not(validate_value_text(ValueType::Integer, "1.0"), "integer rejects 1.0") &&
             check_not(validate_value_text(ValueType::Integer, "1a"), "integer rejects 1a") &&
             check_not(validate_value_text(ValueType::Integer, " 1"), "integer rejects leading space");
    }

    auto validate_float() -> bool
    {
      return check(validate_value_text(ValueType::Float, "1"), "float accepts 1") &&
             check(validate_value_text(ValueType::Float, "0"), "float accepts 0") &&
             check(validate_value_text(ValueType::Float, "-42"), "float accepts -42") &&
             check(validate_value_text(ValueType::Float, "-0.5"), "float accepts -0.5") &&
             check(validate_value_text(ValueType::Float, ".5"), "float accepts .5") &&
             check(validate_value_text(ValueType::Float, "-.5"), "float accepts -.5") &&
             check(validate_value_text(ValueType::Float, "0.0"), "float accepts 0.0") &&
             check(validate_value_text(ValueType::Float, "123.456"), "float accepts 123.456") &&
             check_not(validate_value_text(ValueType::Float, ""), "float rejects empty") &&
             check_not(validate_value_text(ValueType::Float, "-"), "float rejects -") &&
             check_not(validate_value_text(ValueType::Float, "."), "float rejects .") &&
             check_not(validate_value_text(ValueType::Float, "-."), "float rejects -.") &&
             check_not(validate_value_text(ValueType::Float, "1."), "float rejects 1.") &&
             check_not(validate_value_text(ValueType::Float, "-1."), "float rejects -1.") &&
             check_not(validate_value_text(ValueType::Float, "1.2.3"), "float rejects two dots") &&
             check_not(validate_value_text(ValueType::Float, "1e5"), "float rejects exponent") &&
             check_not(validate_value_text(ValueType::Float, "+1.0"), "float rejects +");
    }

    auto node_height_zero() -> bool
    {
      const f32 base = NODE_HEADER_HEIGHT + PIN_ROW_HEIGHT + NODE_BOTTOM_PAD;
      return check_eq(compute_node_height(0u, 0u, false), base, "0/0 without value") &&
             check_eq(compute_node_height(0u, 0u, true), base + VALUE_ROW_HEIGHT, "0/0 with value") &&
             check_eq(compute_node_height(1u, 0u, false), base, "1/0 equals 0/0") &&
             check_eq(compute_node_height(0u, 1u, false), base, "0/1 equals 0/0");
    }

    auto node_height_rows() -> bool
    {
      const f32 h31 = NODE_HEADER_HEIGHT + 3.0f * PIN_ROW_HEIGHT + NODE_BOTTOM_PAD;
      const f32 h14 = NODE_HEADER_HEIGHT + 4.0f * PIN_ROW_HEIGHT + NODE_BOTTOM_PAD;
      return check_eq(compute_node_height(3u, 1u, false), h31, "3/1 without value") &&
             check_eq(compute_node_height(3u, 1u, true), h31 + VALUE_ROW_HEIGHT, "3/1 with value") &&
             check_eq(compute_node_height(1u, 4u, false), h14, "1/4 without value") &&
             check_eq(compute_node_height(1u, 4u, true), h14 + VALUE_ROW_HEIGHT, "1/4 with value");
    }
  };

  const test::AutoRegister<TypesBlock> _registered;
} // namespace
