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
  auto make_indexed_name(char prefix, u32 index, char (&buf)[4]) noexcept -> StringView
  {
    buf[0] = prefix;
    buf[1] = static_cast<char>('0' + (index / 10u) % 10u);
    buf[2] = static_cast<char>('0' + index % 10u);
    buf[3] = '\0';
    return StringView(buf, 3u);
  }

  struct ProjectBlock final : test::Block
  {
    [[nodiscard]] auto get_name() const -> const char * override
    {
      return "lb::project";
    }

    auto declare_tests() -> void override
    {
      add_test("construction", [this] { return construction(); });
      add_test("invalid_id_defaults", [this] { return invalid_id_defaults(); });
      add_test("add_graph", [this] { return add_graph(); });
      add_test("add_graph_errors", [this] { return add_graph_errors(); });
      add_test("add_graph_pointer_stability", [this] { return add_graph_pointer_stability(); });
      add_test("add_function_happy_path", [this] { return add_function_happy_path(); });
      add_test("add_function_name_errors", [this] { return add_function_name_errors(); });
      add_test("add_function_param_errors", [this] { return add_function_param_errors(); });
      add_test("add_function_any_type", [this] { return add_function_any_type(); });
      add_test("add_call_and_recursion", [this] { return add_call_and_recursion(); });
      add_test("add_call_errors", [this] { return add_call_errors(); });
      add_test("find_usages", [this] { return find_usages(); });
      add_test("rename_function", [this] { return rename_function(); });
      add_test("rename_function_errors", [this] { return rename_function_errors(); });
      add_test("set_signature_basic", [this] { return set_signature_basic(); });
      add_test("set_signature_errors", [this] { return set_signature_errors(); });
      add_test("set_signature_rewiring", [this] { return set_signature_rewiring(); });
      add_test("set_signature_removed_call_untouched", [this] { return set_signature_removed_call_untouched(); });
      add_test("set_signature_recursive_call", [this] { return set_signature_recursive_call(); });
    }

    auto construction() -> bool
    {
      Project p;
      const Project &cp = p;
      Graph *main_g = p.graph(MAIN_GRAPH);
      if (!check_eq(p.graph_count(), 1u, "initial graph_count == 1") ||
          !check_eq(p.function_count(), 0u, "initial function_count == 0") ||
          !check_eq(p.graph_name(MAIN_GRAPH), "Main", "graph 0 named Main") ||
          !check(p.graph_kind(MAIN_GRAPH) == GraphKind::Main, "graph 0 kind Main") ||
          !check_eq(p.graph_symbol(MAIN_GRAPH), INVALID_SYMBOL, "graph 0 symbol INVALID_SYMBOL") ||
          !check(main_g != nullptr, "graph(0) non-null") ||
          !check(cp.graph(MAIN_GRAPH) == main_g, "const graph(0) matches mutable") ||
          !check_eq(main_g->node_count(), 0u, "main graph empty") ||
          !check_eq(main_g->pin_count(), 0u, "main graph has 0 pins") ||
          !check_eq(main_g->edge_count(), 0u, "main graph has 0 edges") ||
          !check(p.graph(1u) == nullptr, "graph(1) nullptr") ||
          !check(cp.graph(1u) == nullptr, "const graph(1) nullptr") ||
          !check_eq(p.find_graph("Main"), MAIN_GRAPH, "find_graph Main") ||
          !check_eq(p.find_graph("x"), INVALID_GRAPH, "find_graph x is INVALID_GRAPH"))
        return false;

      return check_neq(p.types().find("boolean"), INVALID_PIN_TYPE, "boolean type registered") &&
             check_neq(p.types().find("integer"), INVALID_PIN_TYPE, "integer type registered") &&
             check_neq(p.types().find("float"), INVALID_PIN_TYPE, "float type registered") &&
             check_neq(p.types().find("string"), INVALID_PIN_TYPE, "string type registered") &&
             check_eq(p.library().count(), BUILTIN_TEMPLATE_COUNT, "builtin templates registered") &&
             check_neq(p.library().find("Integer Value"), INVALID_TEMPLATE, "Integer Value present") &&
             check_neq(p.library().find("For Loop"), INVALID_TEMPLATE, "For Loop present") &&
             check_neq(p.library().find("If-Else"), INVALID_TEMPLATE, "If-Else present");
    }

    auto invalid_id_defaults() -> bool
    {
      Project p;
      const Project &cp = p;
      return check(p.graph(1u) == nullptr, "graph(1) nullptr") &&
             check(cp.graph(INVALID_GRAPH) == nullptr, "graph(INVALID_GRAPH) nullptr") &&
             check_eq(p.graph_name(1u), "", "graph_name(1) empty") &&
             check_eq(p.graph_name(INVALID_GRAPH), "", "graph_name(INVALID_GRAPH) empty") &&
             check(p.graph_kind(1u) == GraphKind::Main, "graph_kind(1) Main") &&
             check(p.graph_kind(INVALID_GRAPH) == GraphKind::Main, "graph_kind(INVALID_GRAPH) Main") &&
             check_eq(p.graph_symbol(1u), INVALID_SYMBOL, "graph_symbol(1) INVALID_SYMBOL") &&
             check_eq(p.graph_symbol(INVALID_GRAPH), INVALID_SYMBOL, "graph_symbol(INVALID_GRAPH) INVALID_SYMBOL") &&
             check_eq(p.find_function("x"), INVALID_SYMBOL, "find_function missing") &&
             check_eq(p.function_name(0u), "", "function_name(0) empty") &&
             check_eq(p.function_name(INVALID_SYMBOL), "", "function_name(INVALID_SYMBOL) empty") &&
             check(p.function_signature(0u) == nullptr, "function_signature(0) nullptr") &&
             check(p.function_signature(INVALID_SYMBOL) == nullptr, "function_signature(INVALID_SYMBOL) nullptr") &&
             check_eq(p.function_graph(0u), INVALID_GRAPH, "function_graph(0) INVALID_GRAPH") &&
             check_eq(p.function_graph(INVALID_SYMBOL), INVALID_GRAPH, "function_graph(INVALID_SYMBOL) INVALID_GRAPH") &&
             check_eq(p.function_entry(0u), INVALID_INDEX, "function_entry(0) INVALID_INDEX") &&
             check_eq(p.function_entry(INVALID_SYMBOL), INVALID_INDEX, "function_entry(INVALID_SYMBOL) INVALID_INDEX") &&
             check_eq(p.function_return(0u), INVALID_INDEX, "function_return(0) INVALID_INDEX") &&
             check_eq(p.function_return(INVALID_SYMBOL), INVALID_INDEX,
                      "function_return(INVALID_SYMBOL) INVALID_INDEX");
    }

    auto add_graph() -> bool
    {
      Project p;
      auto r = p.add_graph("Sub");
      if (!check(r.is_ok(), "add_graph Sub succeeds"))
        return false;
      const GraphId gid = r.unwrap();
      Graph *g = p.graph(gid);
      return check_eq(gid, 1u, "new graph id == 1") &&
             check_eq(p.graph_count(), 2u, "graph_count == 2") &&
             check_eq(p.graph_name(gid), "Sub", "graph_name matches") &&
             check(p.graph_kind(gid) == GraphKind::Main, "graph_kind is Main") &&
             check_eq(p.graph_symbol(gid), INVALID_SYMBOL, "graph_symbol is INVALID_SYMBOL") &&
             check(g != nullptr, "graph pointer non-null") &&
             check(g != p.graph(MAIN_GRAPH), "distinct graph pointer") &&
             check_eq(g->node_count(), 0u, "new graph empty") &&
             check_eq(p.find_graph("Sub"), gid, "find_graph finds Sub");
    }

    auto add_graph_errors() -> bool
    {
      Project p;
      auto r_empty = p.add_graph("");
      if (!check(r_empty.is_err() && r_empty.unwrap_err() == ProjectError::EmptyName, "empty name rejected"))
        return false;

      auto r_main = p.add_graph("Main");
      if (!check(r_main.is_err() && r_main.unwrap_err() == ProjectError::DuplicateName, "Main name rejected"))
        return false;

      if (!check(p.add_graph("Sub").is_ok(), "add Sub"))
        return false;
      auto r_sub = p.add_graph("Sub");
      if (!check(r_sub.is_err() && r_sub.unwrap_err() == ProjectError::DuplicateName, "duplicate Sub rejected"))
        return false;

      const Signature empty_sig;
      if (!check(p.add_function("MyFn", empty_sig).is_ok(), "add function MyFn"))
        return false;

      auto r_fn_name = p.add_graph("MyFn");
      return check(r_fn_name.is_err() && r_fn_name.unwrap_err() == ProjectError::DuplicateName,
                   "function name rejected as duplicate graph name") &&
             check_eq(p.graph_count(), 3u, "graph_count unchanged on errors");
    }

    auto add_graph_pointer_stability() -> bool
    {
      Project p;
      Graph *g0 = p.graph(MAIN_GRAPH);
      if (!check(g0 != nullptr, "graph(0) non-null"))
        return false;

      const TemplateId int_tmpl = p.library().find("Integer Value");
      if (!check_neq(int_tmpl, INVALID_TEMPLATE, "Integer Value exists") ||
          !check(g0->instantiate(p.library(), int_tmpl, 10.0f, 20.0f).is_ok(), "instantiate in Main"))
        return false;
      const u32 count_before = g0->node_count();

      char buf[4];
      for (u32 i = 0u; i < 20u; ++i)
      {
        const StringView name = make_indexed_name('G', i, buf);
        auto r = p.add_graph(name);
        if (!check(r.is_ok(), "add_graph succeeds"))
          return false;
      }

      return check_eq(p.graph_count(), 21u, "21 graphs total") &&
             check(p.graph(MAIN_GRAPH) == g0, "graph(0) pointer stays valid") &&
             check_eq(g0->node_count(), count_before, "node count preserved") &&
             check_eq(g0->node_title(0u), "Integer Value", "node still accessible through g0");
    }

    auto add_function_happy_path() -> bool
    {
      Project p;
      const PinTypeId t_int = p.types().find("integer");
      const PinTypeId t_str = p.types().find("string");
      const PinTypeId t_bool = p.types().find("boolean");
      if (!check_neq(t_int, INVALID_PIN_TYPE, "integer type") ||
          !check_neq(t_str, INVALID_PIN_TYPE, "string type") ||
          !check_neq(t_bool, INVALID_PIN_TYPE, "boolean type"))
        return false;

      Signature sig;
      sig.inputs.push_back({"a", t_int});
      sig.inputs.push_back({"b", t_str});
      sig.outputs.push_back({"ok", t_bool});

      auto r = p.add_function("Compute", sig);
      if (!check(r.is_ok(), "add_function succeeds"))
        return false;
      const SymbolId fn = r.unwrap();
      if (!check_eq(fn, 0u, "first SymbolId is 0") ||
          !check_eq(p.function_count(), 1u, "function_count == 1") ||
          !check_eq(p.find_function("Compute"), fn, "find_function finds Compute") ||
          !check_eq(p.function_name(fn), "Compute", "function_name matches"))
        return false;

      const Signature *stored = p.function_signature(fn);
      if (!check(stored != nullptr, "function_signature non-null") ||
          !check_eq(static_cast<u32>(stored->inputs.size()), 2u, "2 inputs") ||
          !check_eq(static_cast<u32>(stored->outputs.size()), 1u, "1 output") ||
          !check_eq(stored->inputs[0].name, "a", "input 0 name") ||
          !check_eq(stored->inputs[0].type, t_int, "input 0 type") ||
          !check_eq(stored->inputs[1].name, "b", "input 1 name") ||
          !check_eq(stored->inputs[1].type, t_str, "input 1 type") ||
          !check_eq(stored->outputs[0].name, "ok", "output 0 name") ||
          !check_eq(stored->outputs[0].type, t_bool, "output 0 type"))
        return false;

      const GraphId gid = p.function_graph(fn);
      const Graph *g = p.graph(gid);
      if (!check_neq(gid, INVALID_GRAPH, "function_graph valid") ||
          !check_neq(gid, MAIN_GRAPH, "function_graph != MAIN_GRAPH") ||
          !check_eq(p.graph_count(), 2u, "graph_count == 2") ||
          !check(p.graph_kind(gid) == GraphKind::Function, "graph kind Function") ||
          !check_eq(p.graph_symbol(gid), fn, "graph_symbol == fn") ||
          !check_eq(p.graph_name(gid), "Compute", "graph_name == function name") ||
          !check_eq(p.find_graph("Compute"), gid, "find_graph finds function graph") ||
          !check(g != nullptr, "function graph pointer non-null"))
        return false;

      const NodeId entry = p.function_entry(fn);
      const NodeId ret = p.function_return(fn);
      if (!check_eq(g->node_count(), 2u, "function graph has 2 nodes") ||
          !check_eq(g->live_node_count(), 2u, "2 live nodes") ||
          !check_eq(g->edge_count(), 1u, "1 edge") ||
          !check_eq(g->live_edge_count(), 1u, "1 live edge") ||
          !check_neq(entry, INVALID_INDEX, "entry valid") ||
          !check_neq(ret, INVALID_INDEX, "return valid") ||
          !check_neq(entry, ret, "entry != return"))
        return false;

      const Aabb2D entry_rect = g->node_rect(entry);
      const Aabb2D ret_rect = g->node_rect(ret);
      if (!check(g->node_kind(entry) == NodeKind::Entry, "entry kind Entry") ||
          !check_eq(g->node_symbol(entry), fn, "entry symbol == fn") ||
          !check_eq(g->node_title(entry), "Compute", "entry title == function name") ||
          !check_eq(entry_rect.min_x, 0.0f, "entry x == 0") ||
          !check_eq(entry_rect.min_y, 0.0f, "entry y == 0") ||
          !check_eq(g->scene().cards[entry].header_rgba, ENTRY_HEADER_RGBA, "entry header colour") ||
          !check_eq(g->node_pin_count(entry), 3u, "entry has 3 pins") ||
          !check_eq(g->node_input(entry, 0u), INVALID_INDEX, "entry has no inputs") ||
          !check_eq(g->pin_name(g->node_output(entry, 0u)), "", "entry out 0 exec name") ||
          !check_eq(g->pin_type(g->node_output(entry, 0u)), EXEC_TYPE, "entry out 0 exec type") ||
          !check_eq(g->pin_name(g->node_output(entry, 1u)), "a", "entry out 1 name") ||
          !check_eq(g->pin_type(g->node_output(entry, 1u)), t_int, "entry out 1 type") ||
          !check_eq(g->pin_name(g->node_output(entry, 2u)), "b", "entry out 2 name") ||
          !check_eq(g->pin_type(g->node_output(entry, 2u)), t_str, "entry out 2 type"))
        return false;

      if (!check(g->node_kind(ret) == NodeKind::Return, "return kind Return") ||
          !check_eq(g->node_symbol(ret), fn, "return symbol == fn") ||
          !check_eq(g->node_title(ret), "Return", "return title == Return") ||
          !check_eq(ret_rect.min_x, RETURN_NODE_OFFSET_X, "return x == RETURN_NODE_OFFSET_X") ||
          !check_eq(ret_rect.min_y, 0.0f, "return y == 0") ||
          !check_eq(g->scene().cards[ret].header_rgba, RETURN_HEADER_RGBA, "return header colour") ||
          !check_eq(g->node_pin_count(ret), 2u, "return has 2 pins") ||
          !check_eq(g->node_output(ret, 0u), INVALID_INDEX, "return has no outputs") ||
          !check_eq(g->pin_name(g->node_input(ret, 0u)), "", "return in 0 exec name") ||
          !check_eq(g->pin_type(g->node_input(ret, 0u)), EXEC_TYPE, "return in 0 exec type") ||
          !check_eq(g->pin_name(g->node_input(ret, 1u)), "ok", "return in 1 name") ||
          !check_eq(g->pin_type(g->node_input(ret, 1u)), t_bool, "return in 1 type"))
        return false;

      return check(g->is_edge_live(0u), "exec edge is live") &&
             check_eq(g->edge_source(0u), g->node_output(entry, 0u), "exec edge from entry") &&
             check_eq(g->edge_target(0u), g->node_input(ret, 0u), "exec edge to return");
    }

    auto add_function_name_errors() -> bool
    {
      Project p;
      Signature bad_sig;
      bad_sig.inputs.push_back({"x", EXEC_TYPE});
      bad_sig.inputs.push_back({"x", INVALID_PIN_TYPE});

      auto r_empty = p.add_function("", bad_sig);
      if (!check(r_empty.is_err() && r_empty.unwrap_err() == ProjectError::EmptyName,
                 "EmptyName beats param errors") ||
          !check_eq(p.graph_count(), 1u, "graph_count unchanged") ||
          !check_eq(p.function_count(), 0u, "function_count unchanged"))
        return false;

      auto r_main = p.add_function("Main", bad_sig);
      if (!check(r_main.is_err() && r_main.unwrap_err() == ProjectError::DuplicateName,
                 "DuplicateName vs Main beats param errors") ||
          !check_eq(p.graph_count(), 1u, "graph_count unchanged") ||
          !check_eq(p.function_count(), 0u, "function_count unchanged"))
        return false;

      const Signature ok_sig;
      if (!check(p.add_function("Foo", ok_sig).is_ok(), "add valid function Foo"))
        return false;

      auto r_dup_fn = p.add_function("Foo", bad_sig);
      return check(r_dup_fn.is_err() && r_dup_fn.unwrap_err() == ProjectError::DuplicateName,
                   "DuplicateName vs existing function") &&
             check_eq(p.graph_count(), 2u, "graph_count unchanged after duplicate") &&
             check_eq(p.function_count(), 1u, "function_count unchanged after duplicate");
    }

    auto add_function_param_errors() -> bool
    {
      Project p;
      const PinTypeId t_int = p.types().find("integer");
      if (!check_neq(t_int, INVALID_PIN_TYPE, "integer type"))
        return false;

      // Duplicate input names beat InvalidPinType.
      Signature dup_in;
      dup_in.inputs.push_back({"x", EXEC_TYPE});
      dup_in.inputs.push_back({"x", t_int});
      auto r_dup_in = p.add_function("F0", dup_in);
      if (!check(r_dup_in.is_err() && r_dup_in.unwrap_err() == ProjectError::DuplicateParam,
                 "duplicate input name rejected before InvalidPinType"))
        return false;

      // Duplicate output names.
      Signature dup_out;
      dup_out.outputs.push_back({"y", t_int});
      dup_out.outputs.push_back({"y", t_int});
      auto r_dup_out = p.add_function("F1", dup_out);
      if (!check(r_dup_out.is_err() && r_dup_out.unwrap_err() == ProjectError::DuplicateParam,
                 "duplicate output name rejected"))
        return false;

      // Duplicate empty names on inputs or outputs.
      Signature dup_empty_in;
      dup_empty_in.inputs.push_back({"", t_int});
      dup_empty_in.inputs.push_back({"", t_int});
      auto r_dup_empty_in = p.add_function("F2", dup_empty_in);
      if (!check(r_dup_empty_in.is_err() && r_dup_empty_in.unwrap_err() == ProjectError::DuplicateParam,
                 "two empty input names rejected"))
        return false;

      Signature dup_empty_out;
      dup_empty_out.outputs.push_back({"", t_int});
      dup_empty_out.outputs.push_back({"", t_int});
      auto r_dup_empty_out = p.add_function("F3", dup_empty_out);
      if (!check(r_dup_empty_out.is_err() && r_dup_empty_out.unwrap_err() == ProjectError::DuplicateParam,
                 "two empty output names rejected"))
        return false;

      // InvalidPinType cases (EXEC_TYPE, INVALID_PIN_TYPE, out-of-range), and InvalidPinType beats TooManyPins.
      Signature exec_in;
      exec_in.inputs.push_back({"e", EXEC_TYPE});
      auto r_exec_in = p.add_function("F4", exec_in);
      if (!check(r_exec_in.is_err() && r_exec_in.unwrap_err() == ProjectError::InvalidPinType,
                 "EXEC_TYPE input rejected"))
        return false;

      Signature exec_out;
      exec_out.outputs.push_back({"e", EXEC_TYPE});
      auto r_exec_out = p.add_function("F5", exec_out);
      if (!check(r_exec_out.is_err() && r_exec_out.unwrap_err() == ProjectError::InvalidPinType,
                 "EXEC_TYPE output rejected"))
        return false;

      Signature inv_type;
      inv_type.inputs.push_back({"bad", INVALID_PIN_TYPE});
      auto r_inv_type = p.add_function("F6", inv_type);
      if (!check(r_inv_type.is_err() && r_inv_type.unwrap_err() == ProjectError::InvalidPinType,
                 "INVALID_PIN_TYPE rejected"))
        return false;

      Signature oob_type;
      oob_type.outputs.push_back({"oob", 999u});
      auto r_oob_type = p.add_function("F7", oob_type);
      if (!check(r_oob_type.is_err() && r_oob_type.unwrap_err() == ProjectError::InvalidPinType,
                 "out-of-range type rejected"))
        return false;

      char buf[4];
      Signature too_many_in;
      for (u32 i = 0u; i < MAX_PINS_PER_SIDE; ++i)
        too_many_in.inputs.push_back({String(make_indexed_name('I', i, buf)), t_int});
      auto r_many_in = p.add_function("F8", too_many_in);
      if (!check(r_many_in.is_err() && r_many_in.unwrap_err() == ProjectError::TooManyPins,
                 "MAX_PINS_PER_SIDE inputs rejected"))
        return false;

      Signature bad_and_many = too_many_in;
      bad_and_many.inputs[0].type = EXEC_TYPE;
      auto r_bad_many = p.add_function("F9", bad_and_many);
      if (!check(r_bad_many.is_err() && r_bad_many.unwrap_err() == ProjectError::InvalidPinType,
                 "InvalidPinType beats TooManyPins"))
        return false;

      Signature too_many_out;
      for (u32 i = 0u; i < MAX_PINS_PER_SIDE; ++i)
        too_many_out.outputs.push_back({String(make_indexed_name('O', i, buf)), t_int});
      auto r_many_out = p.add_function("F10", too_many_out);
      if (!check(r_many_out.is_err() && r_many_out.unwrap_err() == ProjectError::TooManyPins,
                 "MAX_PINS_PER_SIDE outputs rejected") ||
          !check_eq(p.graph_count(), 1u, "nothing created on errors") ||
          !check_eq(p.function_count(), 0u, "no function created on errors"))
        return false;

      // MAX_PINS_PER_SIDE - 1 on both sides, and shared name between input and output, are valid.
      Signature max_ok;
      for (u32 i = 0u; i < MAX_PINS_PER_SIDE - 1u; ++i)
      {
        const StringView shared_name = make_indexed_name('P', i, buf);
        max_ok.inputs.push_back({String(shared_name), t_int});
        max_ok.outputs.push_back({String(shared_name), t_int});
      }
      return check(p.add_function("MaxOk", max_ok).is_ok(),
                   "MAX_PINS_PER_SIDE - 1 with shared input/output names accepted");
    }

    auto add_function_any_type() -> bool
    {
      Project p;
      Signature sig;
      sig.inputs.push_back({"in_any", ANY_TYPE});
      sig.outputs.push_back({"out_any", ANY_TYPE});

      auto r = p.add_function("AnyFn", sig);
      if (!check(r.is_ok(), "ANY_TYPE params allowed"))
        return false;
      const SymbolId fn = r.unwrap();
      const Graph *g = p.graph(p.function_graph(fn));
      if (!check(g != nullptr, "function graph exists"))
        return false;
      const NodeId entry = p.function_entry(fn);
      const NodeId ret = p.function_return(fn);
      return check_eq(g->pin_type(g->node_output(entry, 1u)), ANY_TYPE, "entry output has ANY_TYPE") &&
             check_eq(g->pin_type(g->node_input(ret, 1u)), ANY_TYPE, "return input has ANY_TYPE");
    }

    auto add_call_and_recursion() -> bool
    {
      Project p;
      const PinTypeId t_int = p.types().find("integer");
      const PinTypeId t_str = p.types().find("string");
      if (!check_neq(t_int, INVALID_PIN_TYPE, "integer") || !check_neq(t_str, INVALID_PIN_TYPE, "string"))
        return false;

      Signature sig;
      sig.inputs.push_back({"x", t_int});
      sig.outputs.push_back({"y", t_str});
      auto r_fn = p.add_function("F", sig);
      if (!check(r_fn.is_ok(), "add_function F"))
        return false;
      const SymbolId fn = r_fn.unwrap();
      const GraphId fn_gid = p.function_graph(fn);

      auto r_main = p.add_call(MAIN_GRAPH, fn, 120.0f, 240.0f);
      if (!check(r_main.is_ok(), "add_call in Main succeeds"))
        return false;
      const NodeId c_main = r_main.unwrap();
      const Graph *g_main = p.graph(MAIN_GRAPH);
      if (!check(g_main != nullptr, "Main graph exists"))
        return false;

      const Aabb2D rect = g_main->node_rect(c_main);
      if (!check(g_main->node_kind(c_main) == NodeKind::Call, "call NodeKind::Call") ||
          !check_eq(g_main->node_symbol(c_main), fn, "call node_symbol == fn") ||
          !check_eq(g_main->node_title(c_main), "F", "call title == F") ||
          !check_eq(g_main->scene().cards[c_main].header_rgba, CALL_HEADER_RGBA, "call header colour") ||
          !check_eq(rect.min_x, 120.0f, "call x") ||
          !check_eq(rect.min_y, 240.0f, "call y") ||
          !check_eq(g_main->node_pin_count(c_main), 4u, "call has 4 pins") ||
          !check_eq(g_main->pin_name(g_main->node_input(c_main, 0u)), "", "call in 0 exec name") ||
          !check_eq(g_main->pin_type(g_main->node_input(c_main, 0u)), EXEC_TYPE, "call in 0 exec type") ||
          !check_eq(g_main->pin_name(g_main->node_input(c_main, 1u)), "x", "call in 1 name") ||
          !check_eq(g_main->pin_type(g_main->node_input(c_main, 1u)), t_int, "call in 1 type") ||
          !check_eq(g_main->node_input(c_main, 2u), INVALID_INDEX, "only 2 inputs") ||
          !check_eq(g_main->pin_name(g_main->node_output(c_main, 0u)), "", "call out 0 exec name") ||
          !check_eq(g_main->pin_type(g_main->node_output(c_main, 0u)), EXEC_TYPE, "call out 0 exec type") ||
          !check_eq(g_main->pin_name(g_main->node_output(c_main, 1u)), "y", "call out 1 name") ||
          !check_eq(g_main->pin_type(g_main->node_output(c_main, 1u)), t_str, "call out 1 type") ||
          !check_eq(g_main->node_output(c_main, 2u), INVALID_INDEX, "only 2 outputs"))
        return false;

      auto r_rec = p.add_call(fn_gid, fn, 300.0f, 50.0f);
      if (!check(r_rec.is_ok(), "recursive add_call in function graph succeeds"))
        return false;
      const NodeId c_rec = r_rec.unwrap();
      const Graph *g_fn = p.graph(fn_gid);
      return check(g_fn != nullptr, "fn graph exists") &&
             check(g_fn->node_kind(c_rec) == NodeKind::Call, "recursive call kind") &&
             check_eq(g_fn->node_symbol(c_rec), fn, "recursive call symbol") &&
             check_eq(g_fn->node_title(c_rec), "F", "recursive call title");
    }

    auto add_call_errors() -> bool
    {
      Project p;
      const Signature sig;
      if (!check(p.add_function("F", sig).is_ok(), "add function F"))
        return false;

      auto r_bad_both = p.add_call(99u, INVALID_SYMBOL, 0.0f, 0.0f);
      auto r_inv_graph = p.add_call(INVALID_GRAPH, 0u, 0.0f, 0.0f);
      auto r_inv_sym = p.add_call(MAIN_GRAPH, INVALID_SYMBOL, 0.0f, 0.0f);
      auto r_oob_sym = p.add_call(MAIN_GRAPH, 5u, 0.0f, 0.0f);

      return check(r_bad_both.is_err() && r_bad_both.unwrap_err() == ProjectError::InvalidGraph,
                   "InvalidGraph beats InvalidSymbol") &&
             check(r_inv_graph.is_err() && r_inv_graph.unwrap_err() == ProjectError::InvalidGraph,
                   "INVALID_GRAPH rejected") &&
             check(r_inv_sym.is_err() && r_inv_sym.unwrap_err() == ProjectError::InvalidSymbol,
                   "INVALID_SYMBOL rejected") &&
             check(r_oob_sym.is_err() && r_oob_sym.unwrap_err() == ProjectError::InvalidSymbol,
                   "out-of-range SymbolId rejected");
    }

    auto find_usages() -> bool
    {
      Project p;
      if (!check(p.find_usages(INVALID_SYMBOL).empty(), "empty for INVALID_SYMBOL") ||
          !check(p.find_usages(0u).empty(), "empty for out-of-range symbol"))
        return false;

      auto r_sub = p.add_graph("Sub");
      auto r_fn = p.add_function("F", Signature{});
      if (!check(r_sub.is_ok() && r_fn.is_ok(), "add Sub and F"))
        return false;
      const GraphId sub_gid = r_sub.unwrap();
      const SymbolId fn = r_fn.unwrap();
      const GraphId fn_gid = p.function_graph(fn);

      // Entry and Return are not usages.
      if (!check(p.find_usages(fn).empty(), "Entry and Return are not usages"))
        return false;

      auto rc0 = p.add_call(MAIN_GRAPH, fn, 0.0f, 0.0f);
      auto rc1 = p.add_call(sub_gid, fn, 10.0f, 0.0f);
      auto rc2 = p.add_call(fn_gid, fn, 20.0f, 0.0f);
      auto rc3 = p.add_call(MAIN_GRAPH, fn, 30.0f, 0.0f);
      if (!check(rc0.is_ok() && rc1.is_ok() && rc2.is_ok() && rc3.is_ok(), "add 4 calls"))
        return false;
      const NodeId c0 = rc0.unwrap();
      const NodeId c1 = rc1.unwrap();
      const NodeId c2 = rc2.unwrap();
      const NodeId c3 = rc3.unwrap();

      Vec<CallSite> u = p.find_usages(fn);
      if (!check_eq(static_cast<u32>(u.size()), 4u, "4 usages") ||
          !check(u[0].graph == MAIN_GRAPH && u[0].node == c0, "usage 0") ||
          !check(u[1].graph == sub_gid && u[1].node == c1, "usage 1") ||
          !check(u[2].graph == fn_gid && u[2].node == c2, "usage 2") ||
          !check(u[3].graph == MAIN_GRAPH && u[3].node == c3, "usage 3"))
        return false;

      if (!check(p.graph(sub_gid)->remove_node(c1), "remove c1"))
        return false;
      u = p.find_usages(fn);
      if (!check_eq(static_cast<u32>(u.size()), 3u, "removed call excluded") ||
          !check(u[0].graph == MAIN_GRAPH && u[0].node == c0, "after remove 0") ||
          !check(u[1].graph == fn_gid && u[1].node == c2, "after remove 1") ||
          !check(u[2].graph == MAIN_GRAPH && u[2].node == c3, "after remove 2"))
        return false;

      if (!check(p.graph(sub_gid)->restore_node(c1), "restore c1"))
        return false;
      u = p.find_usages(fn);
      return check_eq(static_cast<u32>(u.size()), 4u, "restored call returns") &&
             check(u[0].graph == MAIN_GRAPH && u[0].node == c0, "after restore 0") &&
             check(u[1].graph == sub_gid && u[1].node == c1, "after restore 1 in original position") &&
             check(u[2].graph == fn_gid && u[2].node == c2, "after restore 2") &&
             check(u[3].graph == MAIN_GRAPH && u[3].node == c3, "after restore 3");
    }

    auto rename_function() -> bool
    {
      Project p;
      auto r_sub = p.add_graph("Sub");
      auto r_fn = p.add_function("OldFn", Signature{});
      if (!check(r_sub.is_ok() && r_fn.is_ok(), "add Sub and OldFn"))
        return false;
      const GraphId sub_gid = r_sub.unwrap();
      const SymbolId fn = r_fn.unwrap();
      const GraphId fn_gid = p.function_graph(fn);

      auto rc0 = p.add_call(MAIN_GRAPH, fn, 0.0f, 0.0f);
      auto rc1 = p.add_call(sub_gid, fn, 0.0f, 0.0f);
      auto rc2 = p.add_call(fn_gid, fn, 300.0f, 0.0f);
      if (!check(rc0.is_ok() && rc1.is_ok() && rc2.is_ok(), "add 3 calls"))
        return false;
      const NodeId c0 = rc0.unwrap();
      const NodeId c1 = rc1.unwrap();
      const NodeId c2 = rc2.unwrap();
      if (!check(p.graph(sub_gid)->remove_node(c1), "remove c1"))
        return false;

      auto r_ren = p.rename_function(fn, "NewFn");
      if (!check(r_ren.is_ok(), "rename_function succeeds") ||
          !check_eq(r_ren.unwrap(), 3u, "retitled all 3 call nodes including removed"))
        return false;

      if (!check_eq(p.function_name(fn), "NewFn", "function_name updated") ||
          !check_eq(p.find_function("OldFn"), INVALID_SYMBOL, "old function name gone") ||
          !check_eq(p.find_function("NewFn"), fn, "find_function finds NewFn") ||
          !check_eq(p.graph_name(fn_gid), "NewFn", "graph_name updated") ||
          !check_eq(p.find_graph("OldFn"), INVALID_GRAPH, "old graph name gone") ||
          !check_eq(p.find_graph("NewFn"), fn_gid, "find_graph finds NewFn"))
        return false;

      const Graph *g_fn = p.graph(fn_gid);
      Graph *g_sub = p.graph(sub_gid);
      if (!check_eq(g_fn->node_title(p.function_entry(fn)), "NewFn", "entry title updated") ||
          !check_eq(g_fn->node_title(p.function_return(fn)), "Return", "return title unchanged") ||
          !check_eq(p.graph(MAIN_GRAPH)->node_title(c0), "NewFn", "c0 title updated") ||
          !check_eq(g_sub->node_title(c1), "NewFn", "removed c1 title updated") ||
          !check(g_sub->restore_node(c1), "restore c1") ||
          !check_eq(g_sub->node_title(c1), "NewFn", "restored c1 shows NewFn") ||
          !check_eq(g_fn->node_title(c2), "NewFn", "c2 title updated"))
        return false;

      auto r_same = p.rename_function(fn, "NewFn");
      return check(r_same.is_ok(), "renaming to same name is ok") &&
             check_eq(r_same.unwrap(), 3u, "same-name rename still counts all 3 call nodes") &&
             check_eq(p.function_name(fn), "NewFn", "name remains NewFn");
    }

    auto rename_function_errors() -> bool
    {
      Project p;
      auto r_sub = p.add_graph("Sub");
      auto r_fn = p.add_function("FnA", Signature{});
      if (!check(r_sub.is_ok() && r_fn.is_ok(), "add Sub and FnA"))
        return false;
      const SymbolId fn = r_fn.unwrap();

      auto r_inv = p.rename_function(INVALID_SYMBOL, "");
      auto r_oob = p.rename_function(9u, "X");
      auto r_empty = p.rename_function(fn, "");
      auto r_main = p.rename_function(fn, "Main");
      auto r_sub_dup = p.rename_function(fn, "Sub");

      return check(r_inv.is_err() && r_inv.unwrap_err() == ProjectError::InvalidSymbol,
                   "InvalidSymbol beats EmptyName") &&
             check(r_oob.is_err() && r_oob.unwrap_err() == ProjectError::InvalidSymbol, "oob symbol rejected") &&
             check(r_empty.is_err() && r_empty.unwrap_err() == ProjectError::EmptyName, "EmptyName rejected") &&
             check(r_main.is_err() && r_main.unwrap_err() == ProjectError::DuplicateName,
                   "DuplicateName vs Main rejected") &&
             check(r_sub_dup.is_err() && r_sub_dup.unwrap_err() == ProjectError::DuplicateName,
                   "DuplicateName vs Sub rejected") &&
             check_eq(p.function_name(fn), "FnA", "name unchanged on errors");
    }

    auto set_signature_basic() -> bool
    {
      Project p;
      const PinTypeId t_int = p.types().find("integer");
      const PinTypeId t_bool = p.types().find("boolean");
      const PinTypeId t_str = p.types().find("string");
      const PinTypeId t_flt = p.types().find("float");
      if (!check_neq(t_int, INVALID_PIN_TYPE, "integer") ||
          !check_neq(t_bool, INVALID_PIN_TYPE, "boolean") ||
          !check_neq(t_str, INVALID_PIN_TYPE, "string") ||
          !check_neq(t_flt, INVALID_PIN_TYPE, "float"))
        return false;

      Signature s1;
      s1.inputs.push_back({"a", t_int});
      s1.outputs.push_back({"r", t_bool});
      auto r_fn = p.add_function("F", s1);
      if (!check(r_fn.is_ok(), "add_function F"))
        return false;
      const SymbolId fn = r_fn.unwrap();
      const GraphId fn_gid = p.function_graph(fn);
      Graph *g = p.graph(fn_gid);
      const NodeId old_entry = p.function_entry(fn);
      const NodeId old_ret = p.function_return(fn);

      if (!check(g->move_node(old_entry, 25.0f, 35.0f), "move old entry") ||
          !check(g->move_node(old_ret, 625.0f, 35.0f), "move old return"))
        return false;

      Signature s2;
      s2.inputs.push_back({"x", t_str});
      s2.inputs.push_back({"y", t_flt});
      s2.outputs.push_back({"z", t_int});

      auto r_set = p.set_signature(fn, s2);
      if (!check(r_set.is_ok(), "set_signature succeeds"))
        return false;
      const SignatureChange ch = r_set.unwrap();

      const NodeId new_entry = p.function_entry(fn);
      const NodeId new_ret = p.function_return(fn);
      if (!check_neq(new_entry, old_entry, "new entry id") ||
          !check_neq(new_ret, old_ret, "new return id") ||
          !check_not(g->is_node_live(old_entry), "old entry not live") ||
          !check_not(g->is_node_live(old_ret), "old return not live") ||
          !check(g->is_node_live(new_entry), "new entry live") ||
          !check(g->is_node_live(new_ret), "new return live"))
        return false;

      const Aabb2D er = g->node_rect(new_entry);
      const Aabb2D rr = g->node_rect(new_ret);
      if (!check_eq(er.min_x, 25.0f, "new entry at old x") ||
          !check_eq(er.min_y, 35.0f, "new entry at old y") ||
          !check_eq(rr.min_x, 625.0f, "new return at old x") ||
          !check_eq(rr.min_y, 35.0f, "new return at old y") ||
          !check(g->node_kind(new_entry) == NodeKind::Entry, "new entry kind") ||
          !check(g->node_kind(new_ret) == NodeKind::Return, "new return kind") ||
          !check_eq(g->node_symbol(new_entry), fn, "new entry symbol") ||
          !check_eq(g->node_symbol(new_ret), fn, "new return symbol"))
        return false;

      const Signature *stored = p.function_signature(fn);
      if (!check(stored != nullptr, "signature non-null") ||
          !check_eq(static_cast<u32>(stored->inputs.size()), 2u, "2 new inputs") ||
          !check_eq(static_cast<u32>(stored->outputs.size()), 1u, "1 new output") ||
          !check_eq(stored->inputs[0].name, "x", "input 0 name") ||
          !check_eq(stored->inputs[0].type, t_str, "input 0 type") ||
          !check_eq(stored->inputs[1].name, "y", "input 1 name") ||
          !check_eq(stored->inputs[1].type, t_flt, "input 1 type") ||
          !check_eq(stored->outputs[0].name, "z", "output 0 name") ||
          !check_eq(stored->outputs[0].type, t_int, "output 0 type"))
        return false;

      return check_eq(g->pin_name(g->node_output(new_entry, 0u)), "", "entry exec pin") &&
             check_eq(g->pin_name(g->node_output(new_entry, 1u)), "x", "entry pin x") &&
             check_eq(g->pin_type(g->node_output(new_entry, 1u)), t_str, "entry pin x type") &&
             check_eq(g->pin_name(g->node_output(new_entry, 2u)), "y", "entry pin y") &&
             check_eq(g->pin_type(g->node_output(new_entry, 2u)), t_flt, "entry pin y type") &&
             check_eq(g->pin_name(g->node_input(new_ret, 0u)), "", "return exec pin") &&
             check_eq(g->pin_name(g->node_input(new_ret, 1u)), "z", "return pin z") &&
             check_eq(g->pin_type(g->node_input(new_ret, 1u)), t_int, "return pin z type") &&
             check_eq(static_cast<u32>(ch.graphs.size()), 1u, "1 graph affected") &&
             check_eq(ch.graphs[0], fn_gid, "affected graph is fn_gid") &&
             check_eq(ch.nodes_replaced, 2u, "2 nodes replaced") &&
             check_eq(ch.edges_kept, 1u, "entry->return exec edge kept") &&
             check_eq(ch.edges_dropped, 0u, "0 edges dropped");
    }

    auto set_signature_errors() -> bool
    {
      Project p;
      const PinTypeId t_int = p.types().find("integer");
      if (!check_neq(t_int, INVALID_PIN_TYPE, "integer"))
        return false;

      Signature orig;
      orig.inputs.push_back({"a", t_int});
      auto r_fn = p.add_function("F", orig);
      if (!check(r_fn.is_ok(), "add_function F"))
        return false;
      const SymbolId fn = r_fn.unwrap();
      const NodeId entry_before = p.function_entry(fn);
      const NodeId ret_before = p.function_return(fn);

      Signature dup;
      dup.inputs.push_back({"x", EXEC_TYPE});
      dup.inputs.push_back({"x", t_int});
      auto r_inv_sym = p.set_signature(INVALID_SYMBOL, dup);
      if (!check(r_inv_sym.is_err() && r_inv_sym.unwrap_err() == ProjectError::InvalidSymbol,
                 "InvalidSymbol beats param errors"))
        return false;

      auto r_dup = p.set_signature(fn, dup);
      if (!check(r_dup.is_err() && r_dup.unwrap_err() == ProjectError::DuplicateParam, "DuplicateParam rejected"))
        return false;

      Signature bad_type;
      bad_type.outputs.push_back({"e", EXEC_TYPE});
      auto r_type = p.set_signature(fn, bad_type);
      if (!check(r_type.is_err() && r_type.unwrap_err() == ProjectError::InvalidPinType, "InvalidPinType rejected"))
        return false;

      char buf[4];
      Signature too_many;
      for (u32 i = 0u; i < MAX_PINS_PER_SIDE; ++i)
        too_many.inputs.push_back({String(make_indexed_name('P', i, buf)), t_int});
      auto r_many = p.set_signature(fn, too_many);
      if (!check(r_many.is_err() && r_many.unwrap_err() == ProjectError::TooManyPins, "TooManyPins rejected"))
        return false;

      const Signature *stored = p.function_signature(fn);
      return check_eq(p.function_entry(fn), entry_before, "entry unchanged") &&
             check_eq(p.function_return(fn), ret_before, "return unchanged") &&
             check(stored != nullptr && stored->inputs.size() == 1u && stored->inputs[0].name == "a",
                   "signature unchanged");
    }

    auto set_signature_rewiring() -> bool
    {
      Project p;
      const PinTypeId t_int = p.types().find("integer");
      const PinTypeId t_str = p.types().find("string");
      const PinTypeId t_flt = p.types().find("float");
      if (!check_neq(t_int, INVALID_PIN_TYPE, "integer") ||
          !check_neq(t_str, INVALID_PIN_TYPE, "string") ||
          !check_neq(t_flt, INVALID_PIN_TYPE, "float"))
        return false;

      Signature s1;
      s1.inputs.push_back({"a", t_int});
      s1.inputs.push_back({"b", t_int});
      s1.outputs.push_back({"r", t_int});
      auto r_fn = p.add_function("F", s1);
      if (!check(r_fn.is_ok(), "add_function F"))
        return false;
      const SymbolId fn = r_fn.unwrap();
      const GraphId fn_gid = p.function_graph(fn);

      // Wire Main: val_a -> call.a, val_b -> call.b, call.r -> for_loop.First Index, if_else.True -> call.exec.
      Graph *g_main = p.graph(MAIN_GRAPH);
      const TemplateId tmpl_int = p.library().find("Integer Value");
      const TemplateId tmpl_for = p.library().find("For Loop");
      const TemplateId tmpl_if = p.library().find("If-Else");

      auto r_va = g_main->instantiate(p.library(), tmpl_int, 0.0f, 0.0f);
      auto r_vb = g_main->instantiate(p.library(), tmpl_int, 0.0f, 120.0f);
      auto r_if = g_main->instantiate(p.library(), tmpl_if, 0.0f, 240.0f);
      auto r_call = p.add_call(MAIN_GRAPH, fn, 300.0f, 100.0f);
      auto r_fl_main = g_main->instantiate(p.library(), tmpl_for, 600.0f, 100.0f);
      if (!check(r_va.is_ok() && r_vb.is_ok() && r_if.is_ok() && r_call.is_ok() && r_fl_main.is_ok(),
                 "setup Main nodes"))
        return false;

      const NodeId va = r_va.unwrap();
      const NodeId vb = r_vb.unwrap();
      const NodeId n_if = r_if.unwrap();
      const NodeId old_call = r_call.unwrap();
      const NodeId fl_main = r_fl_main.unwrap();

      if (!check(g_main->connect(g_main->node_output(va, 0u), g_main->node_input(old_call, 1u)).is_ok(), "va->call.a") ||
          !check(g_main->connect(g_main->node_output(vb, 0u), g_main->node_input(old_call, 2u)).is_ok(), "vb->call.b") ||
          !check(g_main->connect(g_main->node_output(old_call, 1u), g_main->node_input(fl_main, 1u)).is_ok(),
                 "call.r->fl.FirstIndex") ||
          !check(g_main->connect(g_main->node_output(n_if, 0u), g_main->node_input(old_call, 0u)).is_ok(),
                 "if.True->call.exec"))
        return false;

      // Wire inside F's graph: Entry.a -> fl_a.First Index, Entry.b -> fl_b.First Index (plus Entry->Return exec).
      Graph *g_fn = p.graph(fn_gid);
      const NodeId old_entry = p.function_entry(fn);
      auto r_fl_a = g_fn->instantiate(p.library(), tmpl_for, 300.0f, 150.0f);
      auto r_fl_b = g_fn->instantiate(p.library(), tmpl_for, 300.0f, 350.0f);
      if (!check(r_fl_a.is_ok() && r_fl_b.is_ok(), "setup function graph nodes"))
        return false;
      const NodeId fl_a = r_fl_a.unwrap();
      const NodeId fl_b = r_fl_b.unwrap();

      if (!check(g_fn->connect(g_fn->node_output(old_entry, 1u), g_fn->node_input(fl_a, 1u)).is_ok(),
                 "Entry.a->fl_a") ||
          !check(g_fn->connect(g_fn->node_output(old_entry, 2u), g_fn->node_input(fl_b, 1u)).is_ok(),
                 "Entry.b->fl_b"))
        return false;

      // Change signature to (b:int, c:string) -> (r:float).
      Signature s2;
      s2.inputs.push_back({"b", t_int});
      s2.inputs.push_back({"c", t_str});
      s2.outputs.push_back({"r", t_flt});

      auto r_set = p.set_signature(fn, s2);
      if (!check(r_set.is_ok(), "set_signature succeeds"))
        return false;
      const SignatureChange ch = r_set.unwrap();

      // Exact SignatureChange checks.
      if (!check_eq(static_cast<u32>(ch.graphs.size()), 2u, "2 graphs changed") ||
          !check_eq(ch.graphs[0], MAIN_GRAPH, "graphs[0] == MAIN_GRAPH") ||
          !check_eq(ch.graphs[1], fn_gid, "graphs[1] == fn_gid") ||
          !check_eq(ch.nodes_replaced, 3u, "3 nodes replaced (Entry, Return, call)") ||
          !check_eq(ch.edges_kept, 4u, "4 edges kept (vb->b, exec->exec, Entry->Ret exec, Entry.b->fl_b)") ||
          !check_eq(ch.edges_dropped, 3u, "3 edges dropped (va->a, r->fl_main, Entry.a->fl_a)"))
        return false;

      // Check replaced call in Main.
      const Vec<CallSite> usages = p.find_usages(fn);
      if (!check_eq(static_cast<u32>(usages.size()), 1u, "1 usage") ||
          !check_eq(usages[0].graph, MAIN_GRAPH, "usage in MAIN_GRAPH"))
        return false;
      const NodeId new_call = usages[0].node;
      if (!check_neq(new_call, old_call, "call replaced with new id") ||
          !check_not(g_main->is_node_live(old_call), "old call not live") ||
          !check(g_main->is_node_live(new_call), "new call live") ||
          !check_eq(g_main->node_rect(new_call).min_x, 300.0f, "new call x") ||
          !check_eq(g_main->node_rect(new_call).min_y, 100.0f, "new call y"))
        return false;

      // Check Main edges after rewiring.
      Vec<EdgeId> edges;
      g_main->pin_edges(g_main->node_input(new_call, 0u), edges);
      if (!check_eq(static_cast<u32>(edges.size()), 1u, "new_call.exec has 1 edge") ||
          !check_eq(g_main->edge_source(edges[0]), g_main->node_output(n_if, 0u), "exec kept from if.True"))
        return false;

      edges.clear();
      g_main->pin_edges(g_main->node_input(new_call, 1u), edges);
      if (!check_eq(static_cast<u32>(edges.size()), 1u, "new_call.b has 1 edge") ||
          !check_eq(g_main->edge_source(edges[0]), g_main->node_output(vb, 0u), "value->b kept"))
        return false;

      if (!check_eq(g_main->pin_edge_count(g_main->node_output(va, 0u)), 0u, "va->a dropped") ||
          !check_eq(g_main->pin_edge_count(g_main->node_input(fl_main, 1u)), 0u, "r->fl_main dropped") ||
          !check_eq(g_main->pin_edge_count(g_main->node_input(new_call, 2u)), 0u, "new_call.c unconnected") ||
          !check_eq(g_main->pin_edge_count(g_main->node_output(new_call, 1u)), 0u, "new_call.r unconnected"))
        return false;

      // Check function graph edges after rewiring.
      const NodeId new_entry = p.function_entry(fn);
      const NodeId new_ret = p.function_return(fn);
      edges.clear();
      g_fn->pin_edges(g_fn->node_output(new_entry, 0u), edges);
      if (!check_eq(static_cast<u32>(edges.size()), 1u, "Entry->Return exec kept") ||
          !check_eq(g_fn->edge_target(edges[0]), g_fn->node_input(new_ret, 0u), "exec targets new Return"))
        return false;

      edges.clear();
      g_fn->pin_edges(g_fn->node_input(fl_b, 1u), edges);
      return check_eq(static_cast<u32>(edges.size()), 1u, "Entry.b->fl_b kept") &&
             check_eq(g_fn->edge_source(edges[0]), g_fn->node_output(new_entry, 1u), "b moved to Entry output 1") &&
             check_eq(g_fn->pin_edge_count(g_fn->node_input(fl_a, 1u)), 0u, "Entry.a->fl_a dropped");
    }

    auto set_signature_removed_call_untouched() -> bool
    {
      Project p;
      const PinTypeId t_int = p.types().find("integer");
      const PinTypeId t_str = p.types().find("string");
      if (!check_neq(t_int, INVALID_PIN_TYPE, "integer") || !check_neq(t_str, INVALID_PIN_TYPE, "string"))
        return false;

      Signature s1;
      s1.inputs.push_back({"a", t_int});
      s1.outputs.push_back({"r", t_int});
      auto r_fn = p.add_function("F", s1);
      if (!check(r_fn.is_ok(), "add_function F"))
        return false;
      const SymbolId fn = r_fn.unwrap();

      auto r_live = p.add_call(MAIN_GRAPH, fn, 0.0f, 0.0f);
      auto r_dead = p.add_call(MAIN_GRAPH, fn, 200.0f, 0.0f);
      if (!check(r_live.is_ok() && r_dead.is_ok(), "add live and dead calls"))
        return false;
      const NodeId c_live = r_live.unwrap();
      const NodeId c_dead = r_dead.unwrap();

      Graph *g_main = p.graph(MAIN_GRAPH);
      if (!check(g_main->remove_node(c_dead), "remove c_dead"))
        return false;

      Signature s2;
      s2.inputs.push_back({"x", t_str});
      auto r_set = p.set_signature(fn, s2);
      if (!check(r_set.is_ok(), "set_signature succeeds"))
        return false;
      const SignatureChange ch = r_set.unwrap();

      const Vec<CallSite> usages = p.find_usages(fn);
      return check_eq(ch.nodes_replaced, 3u, "removed call not counted in nodes_replaced") &&
             check_eq(static_cast<u32>(usages.size()), 1u, "only 1 live usage") &&
             check_neq(usages[0].node, c_live, "live call was replaced") &&
             check_neq(usages[0].node, c_dead, "dead call not in usages") &&
             check_not(g_main->is_node_live(c_dead), "removed call stays removed") &&
             check_eq(g_main->node_pin_count(c_dead), 4u, "removed call keeps old pins") &&
             check_eq(g_main->pin_name(g_main->node_input(c_dead, 1u)), "a", "removed call keeps old pin a");
    }

    auto set_signature_recursive_call() -> bool
    {
      Project p;
      const PinTypeId t_int = p.types().find("integer");
      const PinTypeId t_str = p.types().find("string");
      if (!check_neq(t_int, INVALID_PIN_TYPE, "integer") || !check_neq(t_str, INVALID_PIN_TYPE, "string"))
        return false;

      Signature s1;
      s1.inputs.push_back({"a", t_int});
      s1.outputs.push_back({"r", t_int});
      auto r_fn = p.add_function("F", s1);
      if (!check(r_fn.is_ok(), "add_function F"))
        return false;
      const SymbolId fn = r_fn.unwrap();
      const GraphId fn_gid = p.function_graph(fn);
      Graph *g_fn = p.graph(fn_gid);

      auto r_rec = p.add_call(fn_gid, fn, 300.0f, 150.0f);
      if (!check(r_rec.is_ok(), "add recursive call"))
        return false;
      const NodeId old_rec = r_rec.unwrap();
      const NodeId old_entry = p.function_entry(fn);
      const NodeId old_ret = p.function_return(fn);

      if (!check(g_fn->connect(g_fn->node_output(old_entry, 1u), g_fn->node_input(old_rec, 1u)).is_ok(),
                 "Entry.a->rec.a") ||
          !check(g_fn->connect(g_fn->node_output(old_rec, 1u), g_fn->node_input(old_ret, 1u)).is_ok(),
                 "rec.r->Return.r"))
        return false;

      Signature s2;
      s2.inputs.push_back({"a", t_int});
      s2.inputs.push_back({"b", t_str});
      s2.outputs.push_back({"r", t_int});
      auto r_set = p.set_signature(fn, s2);
      if (!check(r_set.is_ok(), "set_signature succeeds"))
        return false;
      const SignatureChange ch = r_set.unwrap();

      const Vec<CallSite> usages = p.find_usages(fn);
      if (!check_eq(static_cast<u32>(usages.size()), 1u, "1 recursive usage") ||
          !check_eq(usages[0].graph, fn_gid, "usage in fn_gid"))
        return false;
      const NodeId new_rec = usages[0].node;

      return check_neq(new_rec, old_rec, "recursive call replaced") &&
             check_not(g_fn->is_node_live(old_rec), "old recursive call not live") &&
             check(g_fn->is_node_live(new_rec), "new recursive call live") &&
             check_eq(g_fn->node_rect(new_rec).min_x, 300.0f, "recursive call x preserved") &&
             check_eq(g_fn->node_rect(new_rec).min_y, 150.0f, "recursive call y preserved") &&
             check_eq(static_cast<u32>(ch.graphs.size()), 1u, "graphs deduplicated to fn_gid") &&
             check_eq(ch.graphs[0], fn_gid, "affected graph is fn_gid") &&
             check_eq(ch.nodes_replaced, 3u, "Entry, Return, recursive call replaced") &&
             check_eq(ch.edges_kept, 3u, "3 edges kept (exec, a, r)") &&
             check_eq(ch.edges_dropped, 0u, "0 edges dropped");
    }
  };

  const test::AutoRegister<ProjectBlock> _registered;
} // namespace
