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
  struct TypeRegistryBlock final : test::Block
  {
    [[nodiscard]] auto get_name() const -> const char * override
    {
      return "lb::type_registry";
    }

    auto declare_tests() -> void override
    {
      add_test("builtins_on_construct", [this] { return builtins_on_construct(); });
      add_test("add_same_name", [this] { return add_same_name(); });
      add_test("case_sensitive", [this] { return case_sensitive(); });
      add_test("color_override", [this] { return color_override(); });
      add_test("default_color_when_zero", [this] { return default_color_when_zero(); });
      add_test("default_type_color_props", [this] { return default_type_color_props(); });
      add_test("empty_name_rejected", [this] { return empty_name_rejected(); });
      add_test("find_missing", [this] { return find_missing(); });
      add_test("invalid_id_queries", [this] { return invalid_id_queries(); });
      add_test("compatible_rules", [this] { return compatible_rules(); });
      add_test("builtin_colors_fixed", [this] { return builtin_colors_fixed(); });
    }

    auto builtins_on_construct() -> bool
    {
      TypeRegistry reg;
      return check_eq(reg.count(), 2u, "initial count is 2") &&
             check(reg.is_valid(EXEC_TYPE), "EXEC_TYPE is valid") &&
             check(reg.is_valid(ANY_TYPE), "ANY_TYPE is valid") &&
             check_eq(reg.find("exec"), EXEC_TYPE, "find exec") &&
             check_eq(reg.find("any"), ANY_TYPE, "find any") &&
             check_eq(reg.name(EXEC_TYPE), "exec", "name of EXEC_TYPE") &&
             check_eq(reg.name(ANY_TYPE), "any", "name of ANY_TYPE") &&
             check_eq(reg.color(EXEC_TYPE), 0xFFFFFFFFu, "exec color is white") &&
             check_neq(reg.color(ANY_TYPE), 0u, "any color is non-zero") &&
             check_neq(reg.color(ANY_TYPE), 0xFFFFFFFFu, "any color is not white") &&
             check_neq(reg.color(ANY_TYPE), TypeRegistry::UNKNOWN_TYPE_COLOR, "any color is not unknown grey") &&
             check_eq(reg.color(ANY_TYPE) >> 24u, 0xFFu, "any alpha is 255");
    }

    auto add_same_name() -> bool
    {
      TypeRegistry reg;
      const PinTypeId id1 = reg.add("integer", 0xFF336699u);
      if (!check_neq(id1, INVALID_PIN_TYPE, "first add succeeds"))
        return false;
      const PinTypeId id2 = reg.add("integer");
      return check_eq(id2, id1, "re-add returns same id") &&
             check_eq(reg.count(), 3u, "count stays 3") &&
             check_eq(reg.find("integer"), id1, "find returns id") &&
             check_eq(reg.name(id1), "integer", "name matches");
    }

    auto case_sensitive() -> bool
    {
      TypeRegistry reg;
      const PinTypeId upper = reg.add("Int", 0xFF112233u);
      const PinTypeId lower = reg.add("int", 0xFF445566u);
      return check_neq(upper, INVALID_PIN_TYPE, "Int added") &&
             check_neq(lower, INVALID_PIN_TYPE, "int added") &&
             check_neq(upper, lower, "Int != int") &&
             check_eq(reg.find("Int"), upper, "find Int") &&
             check_eq(reg.find("int"), lower, "find int") &&
             check_eq(reg.find("INT"), INVALID_PIN_TYPE, "INT not found") &&
             check_eq(reg.count(), 4u, "count is 4");
    }

    auto color_override() -> bool
    {
      TypeRegistry reg;
      const PinTypeId id = reg.add("vec3", 0xFF112233u);
      if (!check_eq(reg.color(id), 0xFF112233u, "initial color"))
        return false;

      const PinTypeId same = reg.add("vec3", 0u);
      if (!check_eq(same, id, "re-add with 0 returns same id") ||
          !check_eq(reg.color(id), 0xFF112233u, "0 does not override color"))
        return false;

      const PinTypeId updated = reg.add("vec3", 0xFFAABBCCu);
      return check_eq(updated, id, "re-add with non-zero returns same id") &&
             check_eq(reg.color(id), 0xFFAABBCCu, "non-zero overrides color");
    }

    auto default_color_when_zero() -> bool
    {
      TypeRegistry reg;
      const PinTypeId id = reg.add("boolean", 0u);
      return check_neq(id, INVALID_PIN_TYPE, "add with 0 succeeds") &&
             check_eq(reg.color(id), default_type_color("boolean"), "uses default_type_color");
    }

    auto default_type_color_props() -> bool
    {
      const StringView names[] = {
          "boolean",  "integer", "float",  "string", "vec2",         "vec3",
          "vec4",     "mat4",    "color",  "entity", "transform",    "texture",
          "audio",    "mesh",    "array",  "map",    "custom_a",     "custom_b",
          "Int",      "Float",   "x",      "y",      "very_long_type_name_here",
      };
      for (const StringView n : names)
      {
        const u32 c1 = default_type_color(n);
        const u32 c2 = default_type_color(n);
        if (!check_eq(c1, c2, "default_type_color is deterministic"))
          return false;
        if (!check_eq(c1 >> 24u, 0xFFu, "alpha is 255"))
          return false;
        if (!check_neq(c1, 0xFFFFFFFFu, "never white"))
          return false;
        if (!check_neq(c1, TypeRegistry::UNKNOWN_TYPE_COLOR, "never UNKNOWN_TYPE_COLOR"))
          return false;
      }
      return true;
    }

    auto empty_name_rejected() -> bool
    {
      TypeRegistry reg;
      return check_eq(reg.add(""), INVALID_PIN_TYPE, "empty name with default color rejected") &&
             check_eq(reg.add("", 0xFF112233u), INVALID_PIN_TYPE, "empty name with explicit color rejected") &&
             check_eq(reg.count(), 2u, "count unchanged");
    }

    auto find_missing() -> bool
    {
      TypeRegistry reg;
      return check_eq(reg.find("missing"), INVALID_PIN_TYPE, "missing returns INVALID_PIN_TYPE") &&
             check_eq(reg.find(""), INVALID_PIN_TYPE, "empty returns INVALID_PIN_TYPE");
    }

    auto invalid_id_queries() -> bool
    {
      TypeRegistry reg;
      return check_not(reg.is_valid(INVALID_PIN_TYPE), "INVALID_PIN_TYPE is not valid") &&
             check_not(reg.is_valid(999u), "out-of-range id is not valid") &&
             check_eq(reg.name(INVALID_PIN_TYPE), "", "name of INVALID_PIN_TYPE is empty") &&
             check_eq(reg.name(999u), "", "name of out-of-range id is empty") &&
             check_eq(reg.color(INVALID_PIN_TYPE), TypeRegistry::UNKNOWN_TYPE_COLOR,
                      "color of INVALID_PIN_TYPE is UNKNOWN_TYPE_COLOR") &&
             check_eq(reg.color(999u), TypeRegistry::UNKNOWN_TYPE_COLOR,
                      "color of out-of-range id is UNKNOWN_TYPE_COLOR");
    }

    auto builtin_colors_fixed() -> bool
    {
      TypeRegistry reg;
      const u32 any_color = reg.color(ANY_TYPE);
      return check_eq(reg.add("exec", 0xFF112233u), EXEC_TYPE, "re-add exec returns EXEC_TYPE") &&
             check_eq(reg.add("any", 0xFF112233u), ANY_TYPE, "re-add any returns ANY_TYPE") &&
             check_eq(reg.color(EXEC_TYPE), 0xFFFFFFFFu, "exec stays white") &&
             check_eq(reg.color(ANY_TYPE), any_color, "any keeps its colour") && check_eq(reg.count(), 2u, "count stays 2");
    }

    auto compatible_rules() -> bool
    {
      TypeRegistry reg;
      const PinTypeId int_id = reg.add("integer");
      const PinTypeId flt_id = reg.add("float");
      if (!check(reg.is_valid(int_id) && reg.is_valid(flt_id), "data types registered"))
        return false;

      return check(reg.compatible(EXEC_TYPE, EXEC_TYPE), "exec-exec compatible") &&
             check_not(reg.compatible(EXEC_TYPE, int_id), "exec-data incompatible") &&
             check_not(reg.compatible(int_id, EXEC_TYPE), "data-exec incompatible") &&
             check_not(reg.compatible(EXEC_TYPE, ANY_TYPE), "exec-any incompatible") &&
             check_not(reg.compatible(ANY_TYPE, EXEC_TYPE), "any-exec incompatible") &&
             check(reg.compatible(int_id, int_id), "same data compatible") &&
             check_not(reg.compatible(int_id, flt_id), "different data incompatible") &&
             check_not(reg.compatible(flt_id, int_id), "different data incompatible reversed") &&
             check(reg.compatible(int_id, ANY_TYPE), "data-any compatible") &&
             check(reg.compatible(ANY_TYPE, int_id), "any-data compatible") &&
             check(reg.compatible(ANY_TYPE, ANY_TYPE), "any-any compatible") &&
             check_not(reg.compatible(INVALID_PIN_TYPE, INVALID_PIN_TYPE), "invalid-invalid incompatible") &&
             check_not(reg.compatible(INVALID_PIN_TYPE, ANY_TYPE), "invalid-any incompatible") &&
             check_not(reg.compatible(ANY_TYPE, INVALID_PIN_TYPE), "any-invalid incompatible") &&
             check_not(reg.compatible(999u, int_id), "oob-data incompatible") &&
             check_not(reg.compatible(int_id, 999u), "data-oob incompatible");
    }
  };

  const test::AutoRegister<TypeRegistryBlock> _registered;
} // namespace
