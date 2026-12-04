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

module logicblocks.node_library;

namespace lb
{
  namespace
  {
    auto add_if_missing(NodeLibrary &library, const TypeRegistry &types, NodeTemplate tmpl) -> void
    {
      if (library.find(tmpl.name) == INVALID_TEMPLATE)
        (void)library.add(std::move(tmpl), types);
    }
  } // namespace

  auto NodeLibrary::add(NodeTemplate tmpl, const TypeRegistry &types) -> au::ResultT<TemplateId, LibraryError>
  {
    if (tmpl.name.empty())
      return au::fail(LibraryError::EmptyName);

    // Copy-initialised: MSVC rejects the functional cast StringView(tmpl.name).
    const StringView name = tmpl.name;
    if (m_by_name.contains(name))
      return au::fail(LibraryError::DuplicateName);

    u32 input_count = 0u;
    u32 output_count = 0u;
    for (const PinSpec &pin : tmpl.pins)
    {
      if (!types.is_valid(pin.type))
        return au::fail(LibraryError::InvalidPinType);
      if (pin.direction == PinDirection::Input)
        ++input_count;
      else
        ++output_count;
    }

    if (input_count > MAX_PINS_PER_SIDE || output_count > MAX_PINS_PER_SIDE)
      return au::fail(LibraryError::TooManyPins);

    if (!validate_value_text(tmpl.value_type, tmpl.default_value))
      return au::fail(LibraryError::InvalidDefaultValue);

    const TemplateId id = static_cast<TemplateId>(m_templates.size());
    m_by_name.insert(tmpl.name, id);
    m_templates.push_back(std::move(tmpl));
    return id;
  }

  auto NodeLibrary::find(StringView name) const -> TemplateId
  {
    if (const TemplateId *id = m_by_name.find(name))
      return *id;
    return INVALID_TEMPLATE;
  }

  auto NodeLibrary::get(TemplateId id) const noexcept -> const NodeTemplate *
  {
    if (id >= m_templates.size())
      return nullptr;
    return &m_templates[id];
  }

  auto NodeLibrary::count() const noexcept -> u32
  {
    return static_cast<u32>(m_templates.size());
  }

  auto add_builtin_templates(NodeLibrary &library, TypeRegistry &types) -> void
  {
    // Category colours: pure operations sky blue, control flow orchid.
    const u32 PURE_RGBA = pack_rgba8(0x5A, 0xA9, 0xE6, 0xFFu);
    const u32 CONTROL_RGBA = pack_rgba8(0xC7, 0x7D, 0xDB, 0xFFu);
    const PinTypeId t_bool = types.add("boolean");
    const PinTypeId t_int = types.add("integer");
    const PinTypeId t_flt = types.add("float");
    const PinTypeId t_str = types.add("string");

    {
      NodeTemplate t;
      t.name = "Boolean Value";
      t.header_rgba = types.color(t_bool);
      t.value_type = ValueType::Boolean;
      t.default_value = "false";
      t.pins.push_back({"", t_bool, PinDirection::Output});
      add_if_missing(library, types, std::move(t));
    }
    {
      NodeTemplate t;
      t.name = "Integer Value";
      t.header_rgba = types.color(t_int);
      t.value_type = ValueType::Integer;
      t.default_value = "0";
      t.pins.push_back({"", t_int, PinDirection::Output});
      add_if_missing(library, types, std::move(t));
    }
    {
      NodeTemplate t;
      t.name = "Float Value";
      t.header_rgba = types.color(t_flt);
      t.value_type = ValueType::Float;
      t.default_value = "0.0";
      t.pins.push_back({"", t_flt, PinDirection::Output});
      add_if_missing(library, types, std::move(t));
    }
    {
      NodeTemplate t;
      t.name = "String Value";
      t.header_rgba = types.color(t_str);
      t.value_type = ValueType::String;
      t.default_value = "";
      t.pins.push_back({"", t_str, PinDirection::Output});
      add_if_missing(library, types, std::move(t));
    }
    {
      NodeTemplate t;
      t.name = "Cast";
      t.header_rgba = PURE_RGBA;
      t.pins.push_back({"In", ANY_TYPE, PinDirection::Input});
      t.pins.push_back({"Boolean", t_bool, PinDirection::Output});
      t.pins.push_back({"Integer", t_int, PinDirection::Output});
      t.pins.push_back({"Float", t_flt, PinDirection::Output});
      t.pins.push_back({"String", t_str, PinDirection::Output});
      add_if_missing(library, types, std::move(t));
    }
    {
      NodeTemplate t;
      t.name = "Concat Strings";
      t.header_rgba = PURE_RGBA;
      t.pins.push_back({"A", t_str, PinDirection::Input});
      t.pins.push_back({"B", t_str, PinDirection::Input});
      t.pins.push_back({"Result", t_str, PinDirection::Output});
      add_if_missing(library, types, std::move(t));
    }
    {
      NodeTemplate t;
      t.name = "If-Else";
      t.header_rgba = CONTROL_RGBA;
      t.style = NodeStyle::Control;
      t.pins.push_back({"", EXEC_TYPE, PinDirection::Input});
      t.pins.push_back({"Condition", t_bool, PinDirection::Input});
      t.pins.push_back({"True", EXEC_TYPE, PinDirection::Output});
      t.pins.push_back({"False", EXEC_TYPE, PinDirection::Output});
      add_if_missing(library, types, std::move(t));
    }
    {
      NodeTemplate t;
      t.name = "For Loop";
      t.header_rgba = CONTROL_RGBA;
      t.style = NodeStyle::Control;
      t.pins.push_back({"", EXEC_TYPE, PinDirection::Input});
      t.pins.push_back({"First Index", t_int, PinDirection::Input});
      t.pins.push_back({"Last Index", t_int, PinDirection::Input});
      t.pins.push_back({"Step", t_int, PinDirection::Input});
      t.pins.push_back({"Loop Body", EXEC_TYPE, PinDirection::Output});
      t.pins.push_back({"Index", t_int, PinDirection::Output});
      t.pins.push_back({"Completed", EXEC_TYPE, PinDirection::Output});
      add_if_missing(library, types, std::move(t));
    }
    {
      NodeTemplate t;
      t.name = "While Loop";
      t.header_rgba = CONTROL_RGBA;
      t.style = NodeStyle::Control;
      t.pins.push_back({"", EXEC_TYPE, PinDirection::Input});
      t.pins.push_back({"Condition", t_bool, PinDirection::Input});
      t.pins.push_back({"Loop Body", EXEC_TYPE, PinDirection::Output});
      t.pins.push_back({"Completed", EXEC_TYPE, PinDirection::Output});
      add_if_missing(library, types, std::move(t));
    }
  }
} // namespace lb
