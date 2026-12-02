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
  struct ExpectedPin
  {
    StringView name;
    PinTypeId type;
    PinDirection direction;
  };

  struct NodeLibraryBlock final : test::Block
  {
    [[nodiscard]] auto get_name() const -> const char * override
    {
      return "lb::node_library";
    }

    auto declare_tests() -> void override
    {
      add_test("add_find_get_count", [this] { return add_find_get_count(); });
      add_test("error_empty_name", [this] { return error_empty_name(); });
      add_test("error_duplicate_name", [this] { return error_duplicate_name(); });
      add_test("error_invalid_pin_type", [this] { return error_invalid_pin_type(); });
      add_test("max_pins_boundary", [this] { return max_pins_boundary(); });
      add_test("error_too_many_pins", [this] { return error_too_many_pins(); });
      add_test("error_invalid_default", [this] { return error_invalid_default(); });
      add_test("get_invalid_returns_null", [this] { return get_invalid_returns_null(); });
      add_test("builtins_registered", [this] { return builtins_registered(); });
      add_test("builtins_idempotent", [this] { return builtins_idempotent(); });
      add_test("builtins_preserve_existing", [this] { return builtins_preserve_existing(); });
    }

    auto verify_template(const NodeLibrary &lib, TemplateId expected_id, StringView expected_name, ValueType vt,
                         StringView default_val, Span<const ExpectedPin> expected_pins) -> bool
    {
      const TemplateId found = lib.find(expected_name);
      if (!check_eq(found, expected_id, "template id matches expected order"))
        return false;
      const NodeTemplate *t = lib.get(found);
      if (!check(t != nullptr, "get returns non-null"))
        return false;
      if (!check_eq(t->name, expected_name, "template name matches") ||
          !check(t->value_type == vt, "template value_type matches") ||
          !check_eq(t->default_value, default_val, "template default_value matches") ||
          !check(validate_value_text(t->value_type, t->default_value), "template default is valid") ||
          !check_eq(static_cast<u32>(t->pins.size()), static_cast<u32>(expected_pins.size()), "pin count matches"))
        return false;

      for (usize i = 0; i < expected_pins.size(); ++i)
      {
        if (!check_eq(t->pins[i].name, expected_pins[i].name, "pin name matches") ||
            !check_eq(t->pins[i].type, expected_pins[i].type, "pin type matches") ||
            !check(t->pins[i].direction == expected_pins[i].direction, "pin direction matches"))
          return false;
      }
      return true;
    }

    auto add_find_get_count() -> bool
    {
      TypeRegistry types;
      const PinTypeId int_id = types.add("integer");
      NodeLibrary lib;
      if (!check_eq(lib.count(), 0u, "initial count is 0"))
        return false;

      NodeTemplate tmpl;
      tmpl.name = "Add";
      tmpl.header_rgba = 0xFF224466u;
      tmpl.pins.push_back({"A", int_id, PinDirection::Input});
      tmpl.pins.push_back({"B", int_id, PinDirection::Input});
      tmpl.pins.push_back({"Sum", int_id, PinDirection::Output});

      auto res = lib.add(tmpl, types);
      if (!check(res.is_ok(), "add valid template succeeds"))
        return false;

      const TemplateId id = res.unwrap();
      const NodeTemplate *got = lib.get(id);
      return check_eq(lib.count(), 1u, "count is 1") &&
             check_eq(lib.find("Add"), id, "find returns id") &&
             check(got != nullptr, "get returns non-null") &&
             check_eq(got->name, "Add", "stored name matches") &&
             check_eq(got->header_rgba, 0xFF224466u, "stored header_rgba matches") &&
             check_eq(static_cast<u32>(got->pins.size()), 3u, "stored pin count matches") &&
             check_eq(got->pins[2].name, "Sum", "stored pin name matches");
    }

    auto error_empty_name() -> bool
    {
      TypeRegistry types;
      NodeLibrary lib;

      // Empty name AND invalid pin type AND invalid default -> EmptyName checked first.
      NodeTemplate tmpl;
      tmpl.name = "";
      tmpl.pins.push_back({"Bad", INVALID_PIN_TYPE, PinDirection::Input});
      tmpl.value_type = ValueType::Integer;
      tmpl.default_value = "not_int";

      auto res = lib.add(tmpl, types);
      return check(res.is_err(), "empty name fails") &&
             check(res.unwrap_err() == LibraryError::EmptyName, "reports EmptyName first") &&
             check_eq(lib.count(), 0u, "count unchanged");
    }

    auto error_duplicate_name() -> bool
    {
      TypeRegistry types;
      NodeLibrary lib;

      NodeTemplate first;
      first.name = "Node";
      if (!check(lib.add(first, types).is_ok(), "first add succeeds"))
        return false;

      // Duplicate name AND invalid pin type -> DuplicateName checked before InvalidPinType.
      NodeTemplate dup;
      dup.name = "Node";
      dup.pins.push_back({"Bad", INVALID_PIN_TYPE, PinDirection::Input});
      auto dup_res = lib.add(dup, types);
      if (!check(dup_res.is_err(), "duplicate name fails") ||
          !check(dup_res.unwrap_err() == LibraryError::DuplicateName, "reports DuplicateName before InvalidPinType"))
        return false;

      // Case-sensitive: "node" is distinct from "Node".
      NodeTemplate lower;
      lower.name = "node";
      return check(lib.add(lower, types).is_ok(), "case-sensitive distinct name succeeds") &&
             check_eq(lib.count(), 2u, "count is 2");
    }

    auto error_invalid_pin_type() -> bool
    {
      TypeRegistry types;
      NodeLibrary lib;

      // Too many pins AND invalid pin type AND invalid default -> InvalidPinType checked before TooManyPins.
      NodeTemplate tmpl;
      tmpl.name = "BadPin";
      for (u32 i = 0; i < MAX_PINS_PER_SIDE + 1u; ++i)
        tmpl.pins.push_back({"In", EXEC_TYPE, PinDirection::Input});
      tmpl.pins[0].type = 999u;
      tmpl.value_type = ValueType::Boolean;
      tmpl.default_value = "TRUE";

      auto res = lib.add(tmpl, types);
      if (!check(res.is_err(), "unregistered pin type fails") ||
          !check(res.unwrap_err() == LibraryError::InvalidPinType, "reports InvalidPinType before TooManyPins"))
        return false;

      tmpl.pins[0].type = INVALID_PIN_TYPE;
      auto res2 = lib.add(tmpl, types);
      return check(res2.is_err(), "INVALID_PIN_TYPE fails") &&
             check(res2.unwrap_err() == LibraryError::InvalidPinType, "reports InvalidPinType") &&
             check_eq(lib.count(), 0u, "count unchanged");
    }

    auto max_pins_boundary() -> bool
    {
      TypeRegistry types;
      NodeLibrary lib;

      NodeTemplate tmpl;
      tmpl.name = "MaxPins";
      for (u32 i = 0; i < MAX_PINS_PER_SIDE; ++i)
      {
        tmpl.pins.push_back({"In", ANY_TYPE, PinDirection::Input});
        tmpl.pins.push_back({"Out", ANY_TYPE, PinDirection::Output});
      }

      auto res = lib.add(tmpl, types);
      return check(res.is_ok(), "MAX_PINS_PER_SIDE on both sides succeeds") &&
             check_eq(lib.count(), 1u, "count is 1");
    }

    auto error_too_many_pins() -> bool
    {
      TypeRegistry types;
      NodeLibrary lib;

      // MAX_PINS_PER_SIDE + 1 inputs AND invalid default -> TooManyPins checked before InvalidDefaultValue.
      NodeTemplate too_many_in;
      too_many_in.name = "TooManyIn";
      for (u32 i = 0; i < MAX_PINS_PER_SIDE + 1u; ++i)
        too_many_in.pins.push_back({"In", ANY_TYPE, PinDirection::Input});
      too_many_in.value_type = ValueType::Integer;
      too_many_in.default_value = "bad";

      auto res_in = lib.add(too_many_in, types);
      if (!check(res_in.is_err(), "too many inputs fails") ||
          !check(res_in.unwrap_err() == LibraryError::TooManyPins, "reports TooManyPins for inputs"))
        return false;

      NodeTemplate too_many_out;
      too_many_out.name = "TooManyOut";
      for (u32 i = 0; i < MAX_PINS_PER_SIDE + 1u; ++i)
        too_many_out.pins.push_back({"Out", ANY_TYPE, PinDirection::Output});

      auto res_out = lib.add(too_many_out, types);
      return check(res_out.is_err(), "too many outputs fails") &&
             check(res_out.unwrap_err() == LibraryError::TooManyPins, "reports TooManyPins for outputs") &&
             check_eq(lib.count(), 0u, "count unchanged");
    }

    auto error_invalid_default() -> bool
    {
      TypeRegistry types;
      NodeLibrary lib;

      NodeTemplate t_int;
      t_int.name = "BadInt";
      t_int.value_type = ValueType::Integer;
      t_int.default_value = "3.14";
      auto r1 = lib.add(t_int, types);
      if (!check(r1.is_err() && r1.unwrap_err() == LibraryError::InvalidDefaultValue, "invalid integer default"))
        return false;

      NodeTemplate t_bool;
      t_bool.name = "BadBool";
      t_bool.value_type = ValueType::Boolean;
      t_bool.default_value = "TRUE";
      auto r2 = lib.add(t_bool, types);
      if (!check(r2.is_err() && r2.unwrap_err() == LibraryError::InvalidDefaultValue, "invalid boolean default"))
        return false;

      NodeTemplate t_flt;
      t_flt.name = "BadFloat";
      t_flt.value_type = ValueType::Float;
      t_flt.default_value = "1.";
      auto r3 = lib.add(t_flt, types);
      return check(r3.is_err() && r3.unwrap_err() == LibraryError::InvalidDefaultValue, "invalid float default") &&
             check_eq(lib.count(), 0u, "count unchanged");
    }

    auto get_invalid_returns_null() -> bool
    {
      NodeLibrary lib;
      return check(lib.get(INVALID_TEMPLATE) == nullptr, "get(INVALID_TEMPLATE) == nullptr") &&
             check(lib.get(0u) == nullptr, "get(0) on empty == nullptr") &&
             check(lib.get(999u) == nullptr, "get(999) == nullptr") &&
             check_eq(lib.find("Missing"), INVALID_TEMPLATE, "find missing == INVALID_TEMPLATE");
    }

    auto builtins_registered() -> bool
    {
      TypeRegistry types;
      NodeLibrary lib;
      add_builtin_templates(lib, types);

      const PinTypeId t_bool = types.find("boolean");
      const PinTypeId t_int = types.find("integer");
      const PinTypeId t_flt = types.find("float");
      const PinTypeId t_str = types.find("string");

      if (!check(types.is_valid(t_bool) && types.is_valid(t_int) && types.is_valid(t_flt) && types.is_valid(t_str),
                 "4 builtin data types registered"))
        return false;

      if (!check_eq(lib.count(), BUILTIN_TEMPLATE_COUNT, "BUILTIN_TEMPLATE_COUNT templates registered"))
        return false;

      const ExpectedPin p_bool[] = {{"", t_bool, PinDirection::Output}};
      const ExpectedPin p_int[] = {{"", t_int, PinDirection::Output}};
      const ExpectedPin p_flt[] = {{"", t_flt, PinDirection::Output}};
      const ExpectedPin p_str[] = {{"", t_str, PinDirection::Output}};
      const ExpectedPin p_cast[] = {
          {"In", ANY_TYPE, PinDirection::Input},      {"Boolean", t_bool, PinDirection::Output},
          {"Integer", t_int, PinDirection::Output}, {"Float", t_flt, PinDirection::Output},
          {"String", t_str, PinDirection::Output},
      };
      const ExpectedPin p_concat[] = {
          {"A", t_str, PinDirection::Input},
          {"B", t_str, PinDirection::Input},
          {"Result", t_str, PinDirection::Output},
      };
      const ExpectedPin p_ifelse[] = {
          {"", EXEC_TYPE, PinDirection::Input},
          {"Condition", t_bool, PinDirection::Input},
          {"True", EXEC_TYPE, PinDirection::Output},
          {"False", EXEC_TYPE, PinDirection::Output},
      };
      const ExpectedPin p_for[] = {
          {"", EXEC_TYPE, PinDirection::Input},
          {"First Index", t_int, PinDirection::Input},
          {"Last Index", t_int, PinDirection::Input},
          {"Step", t_int, PinDirection::Input},
          {"Loop Body", EXEC_TYPE, PinDirection::Output},
          {"Index", t_int, PinDirection::Output},
          {"Completed", EXEC_TYPE, PinDirection::Output},
      };
      const ExpectedPin p_while[] = {
          {"", EXEC_TYPE, PinDirection::Input},
          {"Condition", t_bool, PinDirection::Input},
          {"Loop Body", EXEC_TYPE, PinDirection::Output},
          {"Completed", EXEC_TYPE, PinDirection::Output},
      };

      return verify_template(lib, 0u, "Boolean Value", ValueType::Boolean, "false", p_bool) &&
             verify_template(lib, 1u, "Integer Value", ValueType::Integer, "0", p_int) &&
             verify_template(lib, 2u, "Float Value", ValueType::Float, "0.0", p_flt) &&
             verify_template(lib, 3u, "String Value", ValueType::String, "", p_str) &&
             verify_template(lib, 4u, "Cast", ValueType::None, "", p_cast) &&
             verify_template(lib, 5u, "Concat Strings", ValueType::None, "", p_concat) &&
             verify_template(lib, 6u, "If-Else", ValueType::None, "", p_ifelse) &&
             verify_template(lib, 7u, "For Loop", ValueType::None, "", p_for) &&
             verify_template(lib, 8u, "While Loop", ValueType::None, "", p_while);
    }

    auto builtins_idempotent() -> bool
    {
      TypeRegistry types;
      NodeLibrary lib;
      add_builtin_templates(lib, types);
      const u32 type_count_before = types.count();
      const TemplateId for_id_before = lib.find("For Loop");

      add_builtin_templates(lib, types);
      return check_eq(lib.count(), BUILTIN_TEMPLATE_COUNT, "count unchanged on second call") &&
             check_eq(types.count(), type_count_before, "type count unchanged on second call") &&
             check_eq(lib.find("For Loop"), for_id_before, "template ids unchanged");
    }

    auto builtins_preserve_existing() -> bool
    {
      TypeRegistry types;
      NodeLibrary lib;

      NodeTemplate custom;
      custom.name = "If-Else";
      custom.header_rgba = 0xFF123456u;
      auto res = lib.add(custom, types);
      if (!check(res.is_ok(), "custom If-Else added"))
        return false;
      const TemplateId custom_id = res.unwrap();

      add_builtin_templates(lib, types);
      const NodeTemplate *kept = lib.get(custom_id);
      return check_eq(lib.count(), BUILTIN_TEMPLATE_COUNT, "total count is BUILTIN_TEMPLATE_COUNT") &&
             check_eq(lib.find("If-Else"), custom_id, "existing If-Else keeps its id") &&
             check(kept != nullptr, "existing If-Else retrievable") &&
             check_eq(kept->header_rgba, 0xFF123456u, "existing If-Else header_rgba untouched") &&
             check_eq(static_cast<u32>(kept->pins.size()), 0u, "existing If-Else pins untouched");
    }
  };

  const test::AutoRegister<NodeLibraryBlock> _registered;
} // namespace
