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
  auto shape_of(const Graph &g, NodeId node) -> iavis::CardShape2D
  {
    return iavis::card_shape(g.scene().cards[node].flags);
  }

  auto instantiate(Graph &g, const NodeLibrary &lib, StringView name, f32 x = 0.0f) -> NodeId
  {
    return g.instantiate(lib, lib.find(name), x, 0.0f).unwrap();
  }

  struct StyleBlock final : test::Block
  {
    [[nodiscard]] auto get_name() const -> const char * override
    {
      return "lb::style";
    }

    auto declare_tests() -> void override
    {
      add_test("resolve_explicit_style_wins", [this] { return resolve_explicit_style_wins(); });
      add_test("resolve_auto_by_kind", [this] { return resolve_auto_by_kind(); });
      add_test("resolve_auto_builtin", [this] { return resolve_auto_builtin(); });
      add_test("styles_match_card_shapes", [this] { return styles_match_card_shapes(); });
      add_test("builtin_template_shapes", [this] { return builtin_template_shapes(); });
      add_test("plain_desc_style", [this] { return plain_desc_style(); });
      add_test("function_node_shapes", [this] { return function_node_shapes(); });
      add_test("group_proxy_is_folder", [this] { return group_proxy_is_folder(); });
      add_test("exec_edges_are_rails", [this] { return exec_edges_are_rails(); });
      add_test("shape_survives_error_and_hide", [this] { return shape_survives_error_and_hide(); });
      add_test("shapes_after_save_and_load", [this] { return shapes_after_save_and_load(); });
    }

    auto resolve_explicit_style_wins() -> bool
    {
      return check(resolve_node_style(NodeStyle::Note, NodeKind::Call, ValueType::None, true, true) ==
                       NodeStyle::Note,
                   "explicit Note on a call node") &&
             check(resolve_node_style(NodeStyle::Control, NodeKind::Builtin, ValueType::Integer, false, false) ==
                       NodeStyle::Control,
                   "explicit Control on a value node");
    }

    auto resolve_auto_by_kind() -> bool
    {
      return check(resolve_node_style(NodeStyle::Auto, NodeKind::Call, ValueType::None, true, true) ==
                       NodeStyle::Call,
                   "call") &&
             check(resolve_node_style(NodeStyle::Auto, NodeKind::Entry, ValueType::None, false, true) ==
                       NodeStyle::Entry,
                   "entry") &&
             check(resolve_node_style(NodeStyle::Auto, NodeKind::Return, ValueType::None, true, true) ==
                       NodeStyle::Return,
                   "return") &&
             check(resolve_node_style(NodeStyle::Auto, NodeKind::Group, ValueType::None, true, false) ==
                       NodeStyle::Group,
                   "group");
    }

    auto resolve_auto_builtin() -> bool
    {
      return check(resolve_node_style(NodeStyle::Auto, NodeKind::Builtin, ValueType::Integer, false, false) ==
                       NodeStyle::Value,
                   "value with no inputs") &&
             check(resolve_node_style(NodeStyle::Auto, NodeKind::Builtin, ValueType::Integer, true, false) ==
                       NodeStyle::Pure,
                   "value with an input is not a literal") &&
             check(resolve_node_style(NodeStyle::Auto, NodeKind::Builtin, ValueType::Integer, true, true) ==
                       NodeStyle::Action,
                   "value with an input and exec") &&
             check(resolve_node_style(NodeStyle::Auto, NodeKind::Builtin, ValueType::None, true, true) ==
                       NodeStyle::Action,
                   "exec makes an action") &&
             check(resolve_node_style(NodeStyle::Auto, NodeKind::Builtin, ValueType::None, true, false) ==
                       NodeStyle::Pure,
                   "no exec is pure") &&
             check(resolve_node_style(NodeStyle::Auto, NodeKind::Builtin, ValueType::None, false, false) ==
                       NodeStyle::Pure,
                   "no pins at all is pure");
    }

    auto styles_match_card_shapes() -> bool
    {
      return check_eq(static_cast<u32>(NodeStyle::Action), static_cast<u32>(iavis::CardShape2D::Panel), "Action") &&
             check_eq(static_cast<u32>(NodeStyle::Pure), static_cast<u32>(iavis::CardShape2D::Soft), "Pure") &&
             check_eq(static_cast<u32>(NodeStyle::Control), static_cast<u32>(iavis::CardShape2D::Chamfer), "Control") &&
             check_eq(static_cast<u32>(NodeStyle::Value), static_cast<u32>(iavis::CardShape2D::Tag), "Value") &&
             check_eq(static_cast<u32>(NodeStyle::Call), static_cast<u32>(iavis::CardShape2D::Subroutine), "Call") &&
             check_eq(static_cast<u32>(NodeStyle::Entry), static_cast<u32>(iavis::CardShape2D::RoundLeft), "Entry") &&
             check_eq(static_cast<u32>(NodeStyle::Return), static_cast<u32>(iavis::CardShape2D::RoundRight), "Return") &&
             check_eq(static_cast<u32>(NodeStyle::Group), static_cast<u32>(iavis::CardShape2D::Folder), "Group") &&
             check_eq(static_cast<u32>(NodeStyle::Note), static_cast<u32>(iavis::CardShape2D::Note), "Note");
    }

    auto builtin_template_shapes() -> bool
    {
      TypeRegistry types;
      NodeLibrary lib;
      add_builtin_templates(lib, types);
      Graph g(types);
      using S = iavis::CardShape2D;
      return check(shape_of(g, instantiate(g, lib, "Boolean Value")) == S::Tag, "Boolean Value") &&
             check(shape_of(g, instantiate(g, lib, "Integer Value")) == S::Tag, "Integer Value") &&
             check(shape_of(g, instantiate(g, lib, "Float Value")) == S::Tag, "Float Value") &&
             check(shape_of(g, instantiate(g, lib, "String Value")) == S::Tag, "String Value") &&
             check(shape_of(g, instantiate(g, lib, "Cast")) == S::Soft, "Cast") &&
             check(shape_of(g, instantiate(g, lib, "Concat Strings")) == S::Soft, "Concat Strings") &&
             check(shape_of(g, instantiate(g, lib, "If-Else")) == S::Chamfer, "If-Else") &&
             check(shape_of(g, instantiate(g, lib, "For Loop")) == S::Chamfer, "For Loop") &&
             check(shape_of(g, instantiate(g, lib, "While Loop")) == S::Chamfer, "While Loop");
    }

    auto plain_desc_style() -> bool
    {
      TypeRegistry types;
      Graph g(types);
      const PinSpec exec_pins[] = {{"", EXEC_TYPE, PinDirection::Input}, {"", EXEC_TYPE, PinDirection::Output}};
      NodeDesc action;
      action.title = "Do";
      action.pins = Span<const PinSpec>(exec_pins, 2u);
      NodeDesc note = action;
      note.title = "Comment";
      note.style = NodeStyle::Note;
      const NodeId a = g.add_node(action).unwrap();
      const NodeId n = g.add_node(note).unwrap();
      return check(shape_of(g, a) == iavis::CardShape2D::Panel, "exec node with Auto is a Panel") &&
             check(shape_of(g, n) == iavis::CardShape2D::Note, "explicit Note");
    }

    auto function_node_shapes() -> bool
    {
      Project p;
      Signature sig;
      sig.inputs.push_back({"x", p.types().find("integer")});
      const SymbolId fn = p.add_function("F", sig).unwrap();
      const NodeId call = p.add_call(MAIN_GRAPH, fn, 0.0f, 0.0f).unwrap();
      const Graph *fg = p.graph(p.function_graph(fn));
      const Graph *mg = p.graph(MAIN_GRAPH);
      return check(shape_of(*fg, p.function_entry(fn)) == iavis::CardShape2D::RoundLeft, "entry") &&
             check(shape_of(*fg, p.function_return(fn)) == iavis::CardShape2D::RoundRight, "return") &&
             check(shape_of(*mg, call) == iavis::CardShape2D::Subroutine, "call");
    }

    auto group_proxy_is_folder() -> bool
    {
      TypeRegistry types;
      NodeLibrary lib;
      add_builtin_templates(lib, types);
      Graph g(types);
      const NodeId a = instantiate(g, lib, "If-Else", 0.0f);
      const NodeId b = instantiate(g, lib, "While Loop", 300.0f);
      const NodeId members[] = {a, b};
      const GroupId grp = g.add_group(Span<const NodeId>(members, 2u), "G").unwrap();
      if (!check(g.collapse(grp), "collapse"))
        return false;
      const NodeId proxy = g.node_count() - 1u;
      return check(g.node_kind(proxy) == NodeKind::Group, "last node is the proxy") &&
             check(shape_of(g, proxy) == iavis::CardShape2D::Folder, "proxy is a folder");
    }

    auto exec_edges_are_rails() -> bool
    {
      TypeRegistry types;
      NodeLibrary lib;
      add_builtin_templates(lib, types);
      Graph g(types);
      const NodeId branch = instantiate(g, lib, "If-Else", 0.0f);
      const NodeId loop = instantiate(g, lib, "For Loop", 300.0f);
      const NodeId value = instantiate(g, lib, "Integer Value", -300.0f);
      // If-Else pins: exec in, Condition, True, False. For Loop pins: exec in, First Index, ...
      const EdgeId flow = g.connect(g.node_pin(branch, 2u), g.node_pin(loop, 0u)).unwrap();
      const EdgeId data = g.connect(g.node_pin(value, 0u), g.node_pin(loop, 1u)).unwrap();
      const u32 flow_flags = g.scene().beziers[flow].flags;
      const u32 data_flags = g.scene().beziers[data].flags;
      return check((flow_flags & iavis::BEZIER_FLAG_RAIL) != 0u, "exec edge is a rail") &&
             check((data_flags & iavis::BEZIER_FLAG_RAIL) == 0u, "data edge is not a rail");
    }

    auto shape_survives_error_and_hide() -> bool
    {
      TypeRegistry types;
      NodeLibrary lib;
      add_builtin_templates(lib, types);
      Graph g(types);
      const NodeId v = instantiate(g, lib, "Integer Value");
      const bool rejected = !g.set_value(v, "x"); // invalid: stored, flagged as an error
      const bool flagged = g.node_has_error(v);
      const bool tag_with_error = shape_of(g, v) == iavis::CardShape2D::Tag;
      const bool good = g.set_value(v, "3");
      const bool removed = g.remove_node(v);
      const bool restored = g.restore_node(v);
      return check(rejected && flagged && good && removed && restored, "edits behave") && check(tag_with_error, "error keeps the shape") &&
             check(shape_of(g, v) == iavis::CardShape2D::Tag, "remove and restore keep the shape");
    }

    auto shapes_after_save_and_load() -> bool
    {
      Project p;
      Graph *g = p.graph(MAIN_GRAPH);
      const NodeId branch = instantiate(*g, p.library(), "If-Else", 0.0f);
      const NodeId cast = instantiate(*g, p.library(), "Cast", 300.0f);
      Vec<u8> bytes;
      p.save(bytes);
      auto loaded = Project::load(Span<const u8>(bytes.data(), bytes.size()), false);
      if (!check(loaded.is_ok(), "load"))
        return false;
      const Graph *lg = loaded.unwrap()->graph(MAIN_GRAPH);
      return check(shape_of(*lg, branch) == iavis::CardShape2D::Chamfer, "If-Else keeps its template style") &&
             check(shape_of(*lg, cast) == iavis::CardShape2D::Soft, "Cast keeps its style");
    }
  };

  const test::AutoRegister<StyleBlock> _registered;
} // namespace
