// LogicBlocks: The Visual Logic Engine
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
// Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
//
// This source code is licensed under the Apache License, Version 2.0.
// A copy of this license is included in the LICENSE file at the root of this project,
// and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.

export module logicblocks.node_library;

import logicblocks.types;
import logicblocks.type_registry;

export namespace lb
{
  struct PinSpec
  {
    String name; // may be empty (e.g. the lone exec input of an If-Else)
    PinTypeId type = INVALID_PIN_TYPE;
    PinDirection direction = PinDirection::Input;
  };

  // The definition a node is created from: its title, header colour, pins in display order, and an
  // optional editable value.
  struct NodeTemplate
  {
    String name;
    u32 header_rgba = 0xFF555555u;
    Vec<PinSpec> pins;
    ValueType value_type = ValueType::None;
    String default_value; // must pass validate_value_text(value_type, ...)
    NodeStyle style = NodeStyle::Auto;
  };

  enum class LibraryError : u8
  {
    EmptyName,
    DuplicateName,
    InvalidPinType,      // a pin's type is not valid in the TypeRegistry given to add()
    TooManyPins,         // more than MAX_PINS_PER_SIDE inputs or outputs
    InvalidDefaultValue, // default_value fails validate_value_text
    ReadOnly,            // Project::add_template() while the project is read-only
  };

  // The node definitions available to a project, looked up by id or by (case-sensitive) name.
  // Templates are never removed, so a TemplateId stays valid for the library's lifetime.
  class NodeLibrary
  {
public:
    // Checks the template in this order: name, duplicate, pin types, pin counts, default value.
    auto add(NodeTemplate tmpl, const TypeRegistry &types) -> au::ResultT<TemplateId, LibraryError>;

    // INVALID_TEMPLATE if no template has this name.
    [[nodiscard]] auto find(StringView name) const -> TemplateId;
    // nullptr for an invalid id.
    [[nodiscard]] auto get(TemplateId id) const noexcept -> const NodeTemplate *;
    [[nodiscard]] auto count() const noexcept -> u32;

private:
    Vec<NodeTemplate> m_templates;
    au::HashMap<String, TemplateId> m_by_name;
  };

  // Registers the data types "boolean", "integer", "float" and "string" in `types` and adds the
  // built-in templates to `library`, in this order (pins listed as name:type, inputs then outputs):
  //   "Boolean Value"  value Boolean, default "false";  out ":boolean"
  //   "Integer Value"  value Integer, default "0";      out ":integer"
  //   "Float Value"    value Float,   default "0.0";    out ":float"
  //   "String Value"   value String,  default "";       out ":string"
  //   "Cast"           in "In:any";  out "Boolean:boolean", "Integer:integer", "Float:float", "String:string"
  //   "Concat Strings" in "A:string", "B:string";  out "Result:string"
  //   "If-Else"        in ":exec", "Condition:boolean";  out "True:exec", "False:exec"
  //   (If-Else and the two loops have style Control; the rest are Auto)
  //   "For Loop"       in ":exec", "First Index:integer", "Last Index:integer", "Step:integer";
  //                    out "Loop Body:exec", "Index:integer", "Completed:exec"
  //   "While Loop"     in ":exec", "Condition:boolean";  out "Loop Body:exec", "Completed:exec"
  // Templates that already exist (by name) are left as they are.
  auto add_builtin_templates(NodeLibrary &library, TypeRegistry &types) -> void;

  inline constexpr u32 BUILTIN_TEMPLATE_COUNT = 9u;
} // namespace lb
