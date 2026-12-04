// LogicBlocks: The Visual Logic Engine
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
// Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
//
// This source code is licensed under the Apache License, Version 2.0.
// A copy of this license is included in the LICENSE file at the root of this project,
// and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.

#include <auxid/macros.hpp>

#include <cstdio>
#include <cstring>
#include <utility>

import auxid;
import auxid.test;
import logicblocks;

using namespace au;
using namespace lb;

namespace
{
  auto hex32(u32 v) -> String
  {
    char buf[16];
    const int n = std::snprintf(buf, sizeof(buf), "%08X", static_cast<unsigned>(v));
    if (n <= 0)
      return String();
    return String(buf, static_cast<usize>(n));
  }

  auto format_type_lines(const TypeRegistry &types) -> String
  {
    String out;
    char idx_buf[32];
    const u32 count = types.count();
    const int hdr_n = std::snprintf(idx_buf, sizeof(idx_buf), "types %u\n", static_cast<unsigned>(count));
    if (hdr_n > 0)
      out.append(StringView(idx_buf, static_cast<usize>(hdr_n)));

    for (u32 i = 0u; i < count; ++i)
    {
      const PinTypeId tid = static_cast<PinTypeId>(i);
      const StringView name = types.name(tid);
      const String color_hex = hex32(types.color(tid));
      const int pre_n = std::snprintf(idx_buf, sizeof(idx_buf), "  %u \"", static_cast<unsigned>(i));
      if (pre_n > 0)
        out.append(StringView(idx_buf, static_cast<usize>(pre_n)));
      out.append(name);
      out.append("\" ");
      const StringView color_sv = color_hex;
      out.append(color_sv);
      out.append("\n");
    }
    return out;
  }

  auto read_header(Span<const u8> bytes) -> LbpHeader
  {
    LbpHeader hdr{};
    AU_UNSAFE std::memcpy(&hdr, bytes.data(), sizeof(hdr));
    return hdr;
  }

  auto write_header(Vec<u8> &bytes, const LbpHeader &hdr) -> void
  {
    AU_UNSAFE std::memcpy(bytes.data(), &hdr, sizeof(hdr));
  }

  auto read_section(Span<const u8> bytes, u32 idx) -> LbpSection
  {
    LbpSection sec{};
    const usize off = sizeof(LbpHeader) + static_cast<usize>(idx) * sizeof(LbpSection);
    AU_UNSAFE std::memcpy(&sec, bytes.data() + off, sizeof(sec));
    return sec;
  }

  auto write_section(Vec<u8> &bytes, u32 idx, const LbpSection &sec) -> void
  {
    const usize off = sizeof(LbpHeader) + static_cast<usize>(idx) * sizeof(LbpSection);
    AU_UNSAFE std::memcpy(bytes.data() + off, &sec, sizeof(sec));
  }

  auto fourcc_equals(const char a[4], const char b[4]) noexcept -> bool
  {
    return a[0] == b[0] && a[1] == b[1] && a[2] == b[2] && a[3] == b[3];
  }

  auto recompute_dir_hash(Vec<u8> &bytes) -> void
  {
    LbpHeader hdr = read_header(Span<const u8>(bytes.data(), bytes.size()));
    const usize dir_bytes = static_cast<usize>(hdr.section_count) * sizeof(LbpSection);
    hdr.directory_hash = lbp_hash(Span<const u8>(bytes.data() + sizeof(LbpHeader), dir_bytes));
    write_header(bytes, hdr);
  }

  auto recompute_section_and_dir_hash(Vec<u8> &bytes, u32 sec_idx) -> void
  {
    LbpSection sec = read_section(Span<const u8>(bytes.data(), bytes.size()), sec_idx);
    sec.hash = lbp_hash(Span<const u8>(bytes.data() + sec.offset, static_cast<usize>(sec.size)));
    write_section(bytes, sec_idx, sec);
    recompute_dir_hash(bytes);
  }

  auto read_u32_le(const u8 *p) noexcept -> u32
  {
    u32 v = 0u;
    AU_UNSAFE std::memcpy(&v, p, sizeof(v));
    return v;
  }

  auto write_u32_le(u8 *p, u32 v) noexcept -> void
  {
    AU_UNSAFE std::memcpy(p, &v, sizeof(v));
  }

  auto read_u64_le(const u8 *p) noexcept -> u64
  {
    u64 v = 0u;
    AU_UNSAFE std::memcpy(&v, p, sizeof(v));
    return v;
  }

  auto write_u64_le(u8 *p, u64 v) noexcept -> void
  {
    AU_UNSAFE std::memcpy(p, &v, sizeof(v));
  }

  auto build_small_project_for_errors() -> au::memory::Box<Project>
  {
    auto p = au::memory::make_box<Project>();
    const PinTypeId t_int = p->types().find("integer");
    const PinTypeId t_str = p->types().find("string");

    Signature sig;
    sig.inputs.push_back({"x", t_int});
    sig.outputs.push_back({"y", t_str});
    const SymbolId fn = p->add_function("F", sig).unwrap();

    Graph *main_g = p->graph(MAIN_GRAPH);
    const NodeId n_val = main_g->instantiate(p->library(), p->library().find("Integer Value"), 10.0f, 20.0f).unwrap();
    main_g->set_value(n_val, "5");
    const NodeId n_loop = main_g->instantiate(p->library(), p->library().find("For Loop"), 250.0f, 20.0f).unwrap();
    (void)main_g->connect(main_g->node_output(n_val, 0u), main_g->node_input(n_loop, 1u));
    (void)p->add_call(MAIN_GRAPH, fn, 500.0f, 20.0f);
    return p;
  }

  struct LbpBlock final : test::Block
  {
    [[nodiscard]] auto get_name() const -> const char * override
    {
      return "lb::lbp";
    }

    auto declare_tests() -> void override
    {
      add_test("to_text_format", [this] { return to_text_format(); });
      add_test("to_text_renumbers_densely", [this] { return to_text_renumbers_densely(); });
      add_test("round_trip_fresh", [this] { return round_trip_fresh(); });
      add_test("round_trip_demo", [this] { return round_trip_demo(); });
      add_test("round_trip_edited", [this] { return round_trip_edited(); });
      add_test("saved_header_and_sections", [this] { return saved_header_and_sections(); });
      add_test("lazy_load_initial_state", [this] { return lazy_load_initial_state(); });
      add_test("lazy_load_metadata_queries", [this] { return lazy_load_metadata_queries(); });
      add_test("lazy_load_on_graph_access", [this] { return lazy_load_on_graph_access(); });
      add_test("eager_load_all_loaded", [this] { return eager_load_all_loaded(); });
      add_test("lazy_load_add_call_loads", [this] { return lazy_load_add_call_loads(); });
      add_test("lazy_load_to_text_loads_all", [this] { return lazy_load_to_text_loads_all(); });
      add_test("loaded_graphs_behave", [this] { return loaded_graphs_behave(); });
      add_test("error_too_small", [this] { return error_too_small(); });
      add_test("error_bad_magic", [this] { return error_bad_magic(); });
      add_test("error_unsupported_version", [this] { return error_unsupported_version(); });
      add_test("accepts_higher_minor_version", [this] { return accepts_higher_minor_version(); });
      add_test("error_size_mismatch", [this] { return error_size_mismatch(); });
      add_test("error_bad_directory", [this] { return error_bad_directory(); });
      add_test("error_bad_hash", [this] { return error_bad_hash(); });
      add_test("error_bad_strings", [this] { return error_bad_strings(); });
      add_test("error_bad_types", [this] { return error_bad_types(); });
      add_test("error_bad_graphs", [this] { return error_bad_graphs(); });
      add_test("error_bad_functions", [this] { return error_bad_functions(); });
      add_test("rejects_all_prefixes", [this] { return rejects_all_prefixes(); });
      add_test("groups_none_omits_grup_and_dissolved_not_saved",
               [this] { return groups_none_omits_grup_and_dissolved_not_saved(); });
      add_test("groups_round_trip_lazy_and_eager", [this] { return groups_round_trip_lazy_and_eager(); });
      add_test("to_text_groups", [this] { return to_text_groups(); });
      add_test("error_bad_groups", [this] { return error_bad_groups(); });
      add_test("error_bad_directory_grup", [this] { return error_bad_directory_grup(); });
      add_test("error_bad_graphs_group_kind", [this] { return error_bad_graphs_group_kind(); });
    }

    auto check_bytes_eq(Span<const u8> actual, Span<const u8> expected, const char *label) -> bool
    {
      if (!check_eq(static_cast<u32>(actual.size()), static_cast<u32>(expected.size()), label))
        return false;
      for (usize i = 0u; i < expected.size(); ++i)
      {
        if (actual[i] != expected[i])
          return check_eq(actual[i], expected[i], label);
      }
      return true;
    }

    auto check_round_trip(Project &orig, bool save_lazy_first) -> bool
    {
      Vec<u8> bytes_orig;
      orig.save(bytes_orig);
      const String text_orig = orig.to_text();
      if (!check(!bytes_orig.empty(), "save produces bytes") || !check(!text_orig.empty(), "to_text non-empty"))
        return false;

      auto r_lazy = Project::load(Span<const u8>(bytes_orig.data(), bytes_orig.size()), true);
      if (!check(r_lazy.is_ok(), "lazy load succeeds"))
        return false;
      au::memory::Box<Project> p_lazy = std::move(r_lazy).unwrap();
      if (save_lazy_first)
      {
        Vec<u8> bytes_lazy;
        p_lazy->save(bytes_lazy);
        if (!check_bytes_eq(Span<const u8>(bytes_lazy.data(), bytes_lazy.size()),
                            Span<const u8>(bytes_orig.data(), bytes_orig.size()), "lazy save matches orig") ||
            !check_eq(p_lazy->to_text(), text_orig, "lazy to_text matches orig"))
          return false;
      }
      else
      {
        if (!check_eq(p_lazy->to_text(), text_orig, "lazy to_text matches orig"))
          return false;
        Vec<u8> bytes_lazy;
        p_lazy->save(bytes_lazy);
        if (!check_bytes_eq(Span<const u8>(bytes_lazy.data(), bytes_lazy.size()),
                            Span<const u8>(bytes_orig.data(), bytes_orig.size()), "lazy save matches orig"))
          return false;
      }

      auto r_eager = Project::load(Span<const u8>(bytes_orig.data(), bytes_orig.size()), false);
      if (!check(r_eager.is_ok(), "eager load succeeds"))
        return false;
      au::memory::Box<Project> p_eager = std::move(r_eager).unwrap();
      Vec<u8> bytes_eager;
      p_eager->save(bytes_eager);
      return check_eq(p_eager->to_text(), text_orig, "eager to_text matches orig") &&
             check_bytes_eq(Span<const u8>(bytes_eager.data(), bytes_eager.size()),
                            Span<const u8>(bytes_orig.data(), bytes_orig.size()), "eager save matches orig");
    }

    auto to_text_format() -> bool
    {
      Project p;
      const PinTypeId t_int = p.types().find("integer");
      const PinTypeId t_str = p.types().find("string");
      const TemplateId tmpl_int = p.library().find("Integer Value");
      const TemplateId tmpl_for = p.library().find("For Loop");
      if (!check_neq(t_int, INVALID_PIN_TYPE, "integer type") ||
          !check_neq(t_str, INVALID_PIN_TYPE, "string type") ||
          !check_neq(tmpl_int, INVALID_TEMPLATE, "Integer Value template") ||
          !check_neq(tmpl_for, INVALID_TEMPLATE, "For Loop template"))
        return false;

      Signature sig;
      sig.inputs.push_back({"x", t_int});
      sig.outputs.push_back({"y", t_str});
      auto r_fn = p.add_function("F", sig);
      if (!check(r_fn.is_ok(), "add_function F"))
        return false;
      const SymbolId fn = r_fn.unwrap();

      Graph *main_g = p.graph(MAIN_GRAPH);
      auto r_n0 = main_g->instantiate(p.library(), tmpl_int, 10.0f, 20.0f);
      auto r_n1 = main_g->instantiate(p.library(), tmpl_for, 250.0f, 20.0f);
      auto r_n2 = main_g->instantiate(p.library(), tmpl_int, 10.0f, 140.0f);
      if (!check(r_n0.is_ok() && r_n1.is_ok() && r_n2.is_ok(), "create Main nodes"))
        return false;

      const NodeId n0 = r_n0.unwrap();
      const NodeId n1 = r_n1.unwrap();
      const NodeId n2 = r_n2.unwrap();
      if (!check(main_g->set_value(n0, "5"), "set value 5") ||
          !check_not(main_g->set_value(n2, "abc"), "set invalid value abc") ||
          !check(main_g->set_node_title(n2, "a\"b\\c\nd\x01z"), "set title with escapes") ||
          !check(main_g->connect(main_g->node_output(n0, 0u), main_g->node_input(n1, 1u)).is_ok(),
                 "connect Integer Value -> For Loop First Index"))
        return false;

      auto r_n3 = p.add_call(MAIN_GRAPH, fn, 500.0f, 20.0f);
      if (!check(r_n3.is_ok(), "add call node"))
        return false;

      const String int_hex = hex32(p.types().color(t_int));
      const StringView int_hex_sv = int_hex;

      String expected = format_type_lines(p.types());
      expected.append("functions 1\n"
                      "  0 \"F\" graph 1 entry 0 return 1\n"
                      "    in \"x\" 3\n"
                      "    out \"y\" 5\n"
                      "    call 0 3\n"
                      "graphs 2\n"
                      "  0 \"Main\" main\n"
                      "    node 0 builtin \"Integer Value\" 10 20 ");
      expected.append(int_hex_sv);
      expected.append("\n"
                      "      template \"Integer Value\"\n"
                      "      value integer \"5\"\n"
                      "      pin 0 out \"\" 3\n"
                      "    node 1 builtin \"For Loop\" 250 20 FFDB7DC7\n"
                      "      template \"For Loop\"\n"
                      "      pin 1 in \"\" 0\n"
                      "      pin 2 in \"First Index\" 3\n"
                      "      pin 3 in \"Last Index\" 3\n"
                      "      pin 4 in \"Step\" 3\n"
                      "      pin 5 out \"Loop Body\" 0\n"
                      "      pin 6 out \"Index\" 3\n"
                      "      pin 7 out \"Completed\" 0\n"
                      "    node 2 builtin \"a\\\"b\\\\c\\nd\\x01z\" 10 140 ");
      expected.append(int_hex_sv);
      expected.append("\n"
                      "      template \"Integer Value\"\n"
                      "      value integer \"abc\" error\n"
                      "      pin 8 out \"\" 3\n"
                      "    node 3 call \"F\" 500 20 FF5A73E8\n"
                      "      symbol 0\n"
                      "      pin 9 in \"\" 0\n"
                      "      pin 10 in \"x\" 3\n"
                      "      pin 11 out \"\" 0\n"
                      "      pin 12 out \"y\" 5\n"
                      "    edge 0 0 2\n"
                      "  1 \"F\" function 0\n"
                      "    node 0 entry \"F\" 0 0 FF8AC359\n"
                      "      symbol 0\n"
                      "      pin 0 out \"\" 0\n"
                      "      pin 1 out \"x\" 3\n"
                      "    node 1 return \"Return\" 600 0 FF7E60D9\n"
                      "      symbol 0\n"
                      "      pin 2 in \"\" 0\n"
                      "      pin 3 in \"y\" 5\n"
                      "    edge 0 0 2\n");

      return check_eq(p.to_text(), expected, "exact to_text output");
    }

    auto to_text_renumbers_densely() -> bool
    {
      Project p;
      const PinTypeId t_int = p.types().find("integer");
      const TemplateId tmpl_int = p.library().find("Integer Value");
      const TemplateId tmpl_for = p.library().find("For Loop");
      auto r_fn = p.add_function("F", Signature{});
      if (!check(r_fn.is_ok(), "add_function F"))
        return false;
      const SymbolId fn = r_fn.unwrap();

      Graph *g = p.graph(MAIN_GRAPH);
      const NodeId n0 = g->instantiate(p.library(), tmpl_int, 0.0f, 0.0f).unwrap();
      const NodeId n1 = g->instantiate(p.library(), tmpl_int, 0.0f, 100.0f).unwrap();
      const NodeId n2 = g->instantiate(p.library(), tmpl_int, 0.0f, 200.0f).unwrap();
      const NodeId n3 = g->instantiate(p.library(), tmpl_for, 300.0f, 0.0f).unwrap();
      const NodeId n4 = p.add_call(MAIN_GRAPH, fn, 600.0f, 0.0f).unwrap();
      const NodeId n5 = p.add_call(MAIN_GRAPH, fn, 600.0f, 150.0f).unwrap();
      g = p.graph(MAIN_GRAPH);

      g->set_value(n0, "1");
      g->set_value(n1, "2");
      g->set_value(n2, "3");

      const EdgeId e0 = g->connect(g->node_output(n0, 0u), g->node_input(n3, 1u)).unwrap();
      (void)g->connect(g->node_output(n1, 0u), g->node_input(n3, 2u)).unwrap();
      (void)g->connect(g->node_output(n2, 0u), g->node_input(n3, 3u)).unwrap();

      if (!check(g->remove_edge(e0), "remove edge e0") ||
          !check(g->remove_node(n1), "remove node n1") ||
          !check(g->remove_node(n4), "remove call node n4"))
        return false;

      const String int_hex = hex32(p.types().color(t_int));
      const StringView int_hex_sv = int_hex;

      String expected = format_type_lines(p.types());
      expected.append("functions 1\n"
                      "  0 \"F\" graph 1 entry 0 return 1\n"
                      "    call 0 3\n"
                      "graphs 2\n"
                      "  0 \"Main\" main\n"
                      "    node 0 builtin \"Integer Value\" 0 0 ");
      expected.append(int_hex_sv);
      expected.append("\n"
                      "      template \"Integer Value\"\n"
                      "      value integer \"1\"\n"
                      "      pin 0 out \"\" 3\n"
                      "    node 1 builtin \"Integer Value\" 0 200 ");
      expected.append(int_hex_sv);
      expected.append("\n"
                      "      template \"Integer Value\"\n"
                      "      value integer \"3\"\n"
                      "      pin 1 out \"\" 3\n"
                      "    node 2 builtin \"For Loop\" 300 0 FFDB7DC7\n"
                      "      template \"For Loop\"\n"
                      "      pin 2 in \"\" 0\n"
                      "      pin 3 in \"First Index\" 3\n"
                      "      pin 4 in \"Last Index\" 3\n"
                      "      pin 5 in \"Step\" 3\n"
                      "      pin 6 out \"Loop Body\" 0\n"
                      "      pin 7 out \"Index\" 3\n"
                      "      pin 8 out \"Completed\" 0\n"
                      "    node 3 call \"F\" 600 150 FF5A73E8\n"
                      "      symbol 0\n"
                      "      pin 9 in \"\" 0\n"
                      "      pin 10 out \"\" 0\n"
                      "    edge 0 1 5\n"
                      "  1 \"F\" function 0\n"
                      "    node 0 entry \"F\" 0 0 FF8AC359\n"
                      "      symbol 0\n"
                      "      pin 0 out \"\" 0\n"
                      "    node 1 return \"Return\" 600 0 FF7E60D9\n"
                      "      symbol 0\n"
                      "      pin 1 in \"\" 0\n"
                      "    edge 0 0 1\n");

      return check_eq(p.to_text(), expected, "dense renumbering in to_text");
    }

    auto round_trip_fresh() -> bool
    {
      Project p;
      return check_round_trip(p, false);
    }

    auto round_trip_demo() -> bool
    {
      Project p;
      auto r = build_demo_project(p, DemoLayout{2u, 2u});
      if (!check(r.is_ok(), "build_demo_project {2, 2} succeeds"))
        return false;
      return check_round_trip(p, true);
    }

    auto round_trip_edited() -> bool
    {
      Project p;
      const PinTypeId t_int = p.types().find("integer");
      const PinTypeId t_str = p.types().find("string");
      const TemplateId tmpl_int = p.library().find("Integer Value");
      const TemplateId tmpl_for = p.library().find("For Loop");

      Signature s1;
      s1.inputs.push_back({"a", t_int});
      s1.outputs.push_back({"r", t_int});
      const SymbolId fn = p.add_function("OrigFn", s1).unwrap();

      Graph *main_g = p.graph(MAIN_GRAPH);
      const NodeId n0 = main_g->instantiate(p.library(), tmpl_int, 0.0f, 0.0f).unwrap();
      const NodeId n1 = main_g->instantiate(p.library(), tmpl_int, 0.0f, 100.0f).unwrap();
      const NodeId n2 = main_g->instantiate(p.library(), tmpl_for, 300.0f, 0.0f).unwrap();
      const NodeId c0 = p.add_call(MAIN_GRAPH, fn, 600.0f, 0.0f).unwrap();
      const NodeId c1 = p.add_call(MAIN_GRAPH, fn, 600.0f, 200.0f).unwrap();
      main_g = p.graph(MAIN_GRAPH);

      const EdgeId e0 = main_g->connect(main_g->node_output(n0, 0u), main_g->node_input(n2, 1u)).unwrap();
      (void)main_g->connect(main_g->node_output(n1, 0u), main_g->node_input(n2, 2u));
      (void)main_g->connect(main_g->node_output(n1, 0u), main_g->node_input(c1, 1u));

      main_g->remove_edge(e0);
      main_g->remove_node(n0);
      main_g->remove_node(c0);

      if (!check(p.rename_function(fn, "RenamedFn").is_ok(), "rename_function"))
        return false;

      Signature s2;
      s2.inputs.push_back({"a", t_int});
      s2.inputs.push_back({"b", t_str});
      s2.outputs.push_back({"r", t_int});
      if (!check(p.set_signature(fn, s2).is_ok(), "set_signature"))
        return false;

      return check_round_trip(p, false);
    }

    auto saved_header_and_sections() -> bool
    {
      auto p = build_small_project_for_errors();
      Vec<u8> bytes;
      p->save(bytes);

      const usize min_size = sizeof(LbpHeader) + static_cast<usize>(LBP_REQUIRED_SECTION_COUNT) * sizeof(LbpSection);
      if (!check(bytes.size() >= min_size, "saved bytes >= header + directory"))
        return false;

      const Span<const u8> span(bytes.data(), bytes.size());
      const LbpHeader hdr = read_header(span);
      if (!check(fourcc_equals(hdr.magic, LBP_MAGIC), "magic is LBP1") ||
          !check_eq(hdr.version_major, LBP_VERSION_MAJOR, "version_major == 1") ||
          !check_eq(hdr.version_minor, LBP_VERSION_MINOR, "version_minor == 1") ||
          !check_eq(hdr.section_count, LBP_REQUIRED_SECTION_COUNT, "section_count == 5") ||
          !check_eq(hdr.file_size, static_cast<u64>(bytes.size()), "file_size == bytes.size()"))
        return false;

      const u64 expected_dir_hash =
          lbp_hash(Span<const u8>(bytes.data() + sizeof(LbpHeader), LBP_REQUIRED_SECTION_COUNT * sizeof(LbpSection)));
      if (!check_eq(hdr.directory_hash, expected_dir_hash, "directory_hash matches"))
        return false;

      const char expected_fourccs[5][4] = {
          {'S', 'T', 'R', 'S'},
          {'T', 'Y', 'P', 'E'},
          {'F', 'U', 'N', 'C'},
          {'G', 'R', 'P', 'H'},
          {'G', 'B', 'L', 'K'},
      };
      for (u32 i = 0u; i < LBP_REQUIRED_SECTION_COUNT; ++i)
      {
        const LbpSection sec = read_section(span, i);
        if (!check(fourcc_equals(sec.fourcc, expected_fourccs[i]), "section fourcc in order") ||
            !check(sec.offset + sec.size <= bytes.size(), "section within bounds"))
          return false;
        const u64 sec_hash = lbp_hash(Span<const u8>(bytes.data() + sec.offset, static_cast<usize>(sec.size)));
        if (!check_eq(sec.hash, sec_hash, "section hash matches"))
          return false;
      }
      return true;
    }

    auto build_two_fn_bytes(Vec<u8> &out_bytes, SymbolId &out_fn0, SymbolId &out_fn1) -> bool
    {
      Project p;
      const PinTypeId t_int = p.types().find("integer");
      Signature sig;
      sig.inputs.push_back({"x", t_int});
      sig.outputs.push_back({"y", t_int});

      auto r0 = p.add_function("Fn0", sig);
      auto r1 = p.add_function("Fn1", sig);
      if (!check(r0.is_ok() && r1.is_ok(), "add two functions"))
        return false;
      out_fn0 = r0.unwrap();
      out_fn1 = r1.unwrap();

      if (!check(p.add_call(MAIN_GRAPH, out_fn0, 100.0f, 100.0f).is_ok(), "add call in Main") ||
          !check(p.add_call(p.function_graph(out_fn0), out_fn1, 200.0f, 150.0f).is_ok(), "add call in Fn0"))
        return false;

      p.save(out_bytes);
      return check(!out_bytes.empty(), "saved non-empty bytes");
    }

    auto lazy_load_initial_state() -> bool
    {
      Vec<u8> bytes;
      SymbolId fn0 = INVALID_SYMBOL;
      SymbolId fn1 = INVALID_SYMBOL;
      if (!build_two_fn_bytes(bytes, fn0, fn1))
        return false;

      auto r = Project::load(Span<const u8>(bytes.data(), bytes.size()), true);
      if (!check(r.is_ok(), "lazy load succeeds"))
        return false;
      au::memory::Box<Project> p = std::move(r).unwrap();
      const Project &cp = *p;

      return check(cp.is_graph_loaded(MAIN_GRAPH), "MAIN_GRAPH loaded") &&
             check_not(cp.is_graph_loaded(1u), "function graph 1 pending") &&
             check_not(cp.is_graph_loaded(2u), "function graph 2 pending") &&
             check_not(cp.is_graph_loaded(99u), "out-of-range id not loaded") &&
             check_not(cp.is_graph_loaded(INVALID_GRAPH), "INVALID_GRAPH not loaded") &&
             check(cp.graph(MAIN_GRAPH) != nullptr, "const graph(MAIN_GRAPH) non-null") &&
             check(cp.graph(1u) == nullptr, "const graph(1) nullptr while pending") &&
             check(cp.graph(2u) == nullptr, "const graph(2) nullptr while pending");
    }

    auto lazy_load_metadata_queries() -> bool
    {
      Vec<u8> bytes;
      SymbolId fn0 = INVALID_SYMBOL;
      SymbolId fn1 = INVALID_SYMBOL;
      if (!build_two_fn_bytes(bytes, fn0, fn1))
        return false;

      auto r = Project::load(Span<const u8>(bytes.data(), bytes.size()), true);
      if (!check(r.is_ok(), "lazy load succeeds"))
        return false;
      au::memory::Box<Project> p = std::move(r).unwrap();

      const Vec<CallSite> u0 = p->find_usages(fn0);
      const Vec<CallSite> u1 = p->find_usages(fn1);
      return check_eq(p->graph_count(), 3u, "graph_count == 3") &&
             check_eq(p->graph_name(1u), "Fn0", "graph 1 name") &&
             check(p->graph_kind(1u) == GraphKind::Function, "graph 1 kind") &&
             check_eq(p->graph_symbol(1u), fn0, "graph 1 symbol") &&
             check_eq(p->find_graph("Fn1"), 2u, "find_graph Fn1") &&
             check_eq(p->function_count(), 2u, "function_count == 2") &&
             check_eq(p->find_function("Fn0"), fn0, "find_function Fn0") &&
             check_eq(p->function_name(fn0), "Fn0", "function_name Fn0") &&
             check(p->function_signature(fn0) != nullptr, "function_signature non-null") &&
             check_eq(p->function_graph(fn0), 1u, "function_graph == 1") &&
             check_eq(p->function_entry(fn0), 0u, "function_entry == 0") &&
             check_eq(p->function_return(fn0), 1u, "function_return == 1") &&
             check_eq(static_cast<u32>(u0.size()), 1u, "u0 size == 1") &&
             check_eq(static_cast<u32>(u1.size()), 1u, "u1 size == 1") &&
             check_not(p->is_graph_loaded(1u), "graph 1 stays pending after metadata queries") &&
             check_not(p->is_graph_loaded(2u), "graph 2 stays pending after metadata queries");
    }

    auto lazy_load_on_graph_access() -> bool
    {
      Vec<u8> bytes;
      SymbolId fn0 = INVALID_SYMBOL;
      SymbolId fn1 = INVALID_SYMBOL;
      if (!build_two_fn_bytes(bytes, fn0, fn1))
        return false;

      auto r = Project::load(Span<const u8>(bytes.data(), bytes.size()), true);
      if (!check(r.is_ok(), "lazy load succeeds"))
        return false;
      au::memory::Box<Project> p = std::move(r).unwrap();
      const Project &cp = *p;

      Graph *g1 = p->graph(1u);
      if (!check(g1 != nullptr, "non-const graph(1) returns non-null") ||
          !check(p->is_graph_loaded(1u), "graph 1 marked loaded") ||
          !check(cp.graph(1u) == g1, "const graph(1) now non-null") ||
          !check_not(p->is_graph_loaded(2u), "graph 2 remains pending"))
        return false;

      return check_eq(g1->node_count(), 3u, "graph 1 has Entry, Return, and Call") &&
             check_eq(g1->scene().card_count(), 3u, "scene card_count matches node_count") &&
             check_eq(static_cast<u32>(g1->scene().card_adj_offset.size()), 4u, "scene CSR finalized") &&
             check_eq(g1->scene().index.hit_test(10.0f, 10.0f, g1->scene().card_items()), 0u, "scene BVH built");
    }

    auto eager_load_all_loaded() -> bool
    {
      Vec<u8> bytes;
      SymbolId fn0 = INVALID_SYMBOL;
      SymbolId fn1 = INVALID_SYMBOL;
      if (!build_two_fn_bytes(bytes, fn0, fn1))
        return false;

      auto r = Project::load(Span<const u8>(bytes.data(), bytes.size()), false);
      if (!check(r.is_ok(), "eager load succeeds"))
        return false;
      au::memory::Box<Project> p = std::move(r).unwrap();
      const Project &cp = *p;

      return check(cp.is_graph_loaded(MAIN_GRAPH), "MAIN_GRAPH loaded") &&
             check(cp.is_graph_loaded(1u), "graph 1 loaded") &&
             check(cp.is_graph_loaded(2u), "graph 2 loaded") &&
             check(cp.graph(1u) != nullptr, "const graph(1) non-null") &&
             check(cp.graph(2u) != nullptr, "const graph(2) non-null") &&
             check_eq(cp.graph(1u)->node_count(), 3u, "graph 1 nodes present") &&
             check_eq(cp.graph(2u)->node_count(), 2u, "graph 2 nodes present");
    }

    auto lazy_load_add_call_loads() -> bool
    {
      Vec<u8> bytes;
      SymbolId fn0 = INVALID_SYMBOL;
      SymbolId fn1 = INVALID_SYMBOL;
      if (!build_two_fn_bytes(bytes, fn0, fn1))
        return false;

      auto r = Project::load(Span<const u8>(bytes.data(), bytes.size()), true);
      if (!check(r.is_ok(), "lazy load succeeds"))
        return false;
      au::memory::Box<Project> p = std::move(r).unwrap();

      if (!check_not(p->is_graph_loaded(1u), "graph 1 pending before add_call"))
        return false;

      auto rc = p->add_call(1u, fn0, 300.0f, 300.0f);
      if (!check(rc.is_ok(), "add_call into pending graph succeeds") ||
          !check(p->is_graph_loaded(1u), "graph 1 loaded by add_call") ||
          !check_not(p->is_graph_loaded(2u), "graph 2 remains pending"))
        return false;

      const Project &cp = *p;
      const Graph *g1 = cp.graph(1u);
      return check(g1 != nullptr, "const graph(1) available") &&
             check_eq(g1->node_count(), 4u, "new call added to decoded nodes");
    }

    auto lazy_load_to_text_loads_all() -> bool
    {
      Vec<u8> bytes;
      SymbolId fn0 = INVALID_SYMBOL;
      SymbolId fn1 = INVALID_SYMBOL;
      if (!build_two_fn_bytes(bytes, fn0, fn1))
        return false;

      auto r = Project::load(Span<const u8>(bytes.data(), bytes.size()), true);
      if (!check(r.is_ok(), "lazy load succeeds"))
        return false;
      au::memory::Box<Project> p = std::move(r).unwrap();

      const String text = p->to_text();
      return check(!text.empty(), "to_text non-empty") &&
             check(p->is_graph_loaded(MAIN_GRAPH), "MAIN_GRAPH loaded") &&
             check(p->is_graph_loaded(1u), "graph 1 loaded by to_text") &&
             check(p->is_graph_loaded(2u), "graph 2 loaded by to_text");
    }

    auto loaded_graphs_behave() -> bool
    {
      Project orig;
      const PinTypeId t_int = orig.types().find("integer");
      Signature sig;
      sig.inputs.push_back({"x", t_int});
      sig.outputs.push_back({"y", t_int});
      const SymbolId fn = orig.add_function("F", sig).unwrap();

      Graph *mg = orig.graph(MAIN_GRAPH);
      const TemplateId tmpl_int = orig.library().find("Integer Value");
      const TemplateId tmpl_for = orig.library().find("For Loop");
      const NodeId removed_n = mg->instantiate(orig.library(), tmpl_int, 0.0f, 0.0f).unwrap();
      const NodeId err_n = mg->instantiate(orig.library(), tmpl_int, 0.0f, 100.0f).unwrap();
      const NodeId loop_n = mg->instantiate(orig.library(), tmpl_for, 250.0f, 100.0f).unwrap();
      (void)orig.add_call(MAIN_GRAPH, fn, 550.0f, 100.0f).unwrap();

      mg->set_value(err_n, "abc");
      (void)mg->remove_node(removed_n);

      Vec<u8> bytes;
      orig.save(bytes);

      auto r = Project::load(Span<const u8>(bytes.data(), bytes.size()), true);
      if (!check(r.is_ok(), "load succeeds"))
        return false;
      au::memory::Box<Project> p = std::move(r).unwrap();

      // err_n was node 1 -> dense node 0; loop_n was node 2 -> dense node 1; call was node 3 -> dense node 2.
      const Vec<CallSite> usages = p->find_usages(fn);
      if (!check_eq(static_cast<u32>(usages.size()), 1u, "1 usage") ||
          !check_eq(usages[0].graph, MAIN_GRAPH, "usage in Main") ||
          !check_eq(usages[0].node, 2u, "usage node is dense id 2"))
        return false;

      Graph *g = p->graph(MAIN_GRAPH);
      if (!check(g != nullptr, "Main graph loaded") ||
          !check_eq(g->node_count(), 3u, "3 live nodes after compaction") ||
          !check(g->node_has_error(0u), "error node flagged") ||
          !check((g->scene().cards[0u].flags & iavis::CARD_FLAG_ERROR) != 0u, "CARD_FLAG_ERROR restored") ||
          !check_eq(g->error_node_count(), 1u, "error_node_count == 1") ||
          !check(g->node_kind(2u) == NodeKind::Call, "call node keeps NodeKind::Call") ||
          !check_eq(g->node_symbol(2u), fn, "call node keeps symbol"))
        return false;

      auto rc = g->connect(g->node_output(0u, 0u), g->node_input(1u, 1u));
      if (!check(rc.is_ok(), "connect works on loaded graph") ||
          !check_eq(g->live_edge_count(), 1u, "1 live edge after connect") ||
          !check(g->remove_edge(rc.unwrap()), "remove_edge works on loaded graph") ||
          !check_eq(g->live_edge_count(), 0u, "0 live edges after remove_edge") ||
          !check(g->remove_node(1u), "remove_node works on loaded graph") ||
          !check_eq(g->live_node_count(), 2u, "2 live nodes") ||
          !check(g->restore_node(1u), "restore_node works on loaded graph") ||
          !check_eq(g->live_node_count(), 3u, "3 live nodes after restore"))
        return false;

      const Graph *fg = p->graph(p->function_graph(fn));
      return check(fg != nullptr, "function graph loads") &&
             check(fg->node_kind(p->function_entry(fn)) == NodeKind::Entry, "entry keeps NodeKind::Entry") &&
             check_eq(fg->node_symbol(p->function_entry(fn)), fn, "entry keeps symbol") &&
             check(fg->node_kind(p->function_return(fn)) == NodeKind::Return, "return keeps NodeKind::Return") &&
             check_eq(fg->node_symbol(p->function_return(fn)), fn, "return keeps symbol");
    }

    auto error_too_small() -> bool
    {
      const u8 small[10] = {'L', 'B', 'P', '1', 1, 0, 0, 0, 5, 0};
      auto r = Project::load(Span<const u8>(small, sizeof(small)));
      return check(r.is_err() && r.unwrap_err() == LoadError::TooSmall, "10 bytes -> TooSmall");
    }

    auto error_bad_magic() -> bool
    {
      auto p = build_small_project_for_errors();
      Vec<u8> bytes;
      p->save(bytes);
      if (!check(bytes.size() >= sizeof(LbpHeader), "valid save"))
        return false;
      bytes[3] = 'X';
      auto r = Project::load(Span<const u8>(bytes.data(), bytes.size()));
      return check(r.is_err() && r.unwrap_err() == LoadError::BadMagic, "bad magic -> BadMagic");
    }

    auto error_unsupported_version() -> bool
    {
      auto p = build_small_project_for_errors();
      Vec<u8> bytes;
      p->save(bytes);
      if (!check(bytes.size() >= sizeof(LbpHeader), "valid save"))
        return false;
      LbpHeader hdr = read_header(Span<const u8>(bytes.data(), bytes.size()));
      hdr.version_major = 2u;
      write_header(bytes, hdr);
      auto r = Project::load(Span<const u8>(bytes.data(), bytes.size()));
      return check(r.is_err() && r.unwrap_err() == LoadError::UnsupportedVersion,
                   "major version 2 -> UnsupportedVersion");
    }

    auto accepts_higher_minor_version() -> bool
    {
      auto p = build_small_project_for_errors();
      const String orig_text = p->to_text();
      Vec<u8> bytes;
      p->save(bytes);
      if (!check(bytes.size() >= sizeof(LbpHeader), "valid save"))
        return false;
      LbpHeader hdr = read_header(Span<const u8>(bytes.data(), bytes.size()));
      hdr.version_minor = 7u;
      write_header(bytes, hdr);
      auto r = Project::load(Span<const u8>(bytes.data(), bytes.size()));
      if (!check(r.is_ok(), "minor version 7 accepted"))
        return false;
      const au::memory::Box<Project> loaded = std::move(r).unwrap();
      return check_eq(loaded->to_text(), orig_text, "loaded text matches");
    }

    auto error_size_mismatch() -> bool
    {
      auto p = build_small_project_for_errors();
      Vec<u8> bytes;
      p->save(bytes);
      if (!check(bytes.size() >= sizeof(LbpHeader), "valid save"))
        return false;
      bytes.push_back(0u);
      auto r = Project::load(Span<const u8>(bytes.data(), bytes.size()));
      return check(r.is_err() && r.unwrap_err() == LoadError::SizeMismatch, "appended byte -> SizeMismatch");
    }

    auto error_bad_directory() -> bool
    {
      auto p = build_small_project_for_errors();
      Vec<u8> base;
      p->save(base);
      if (!check(base.size() >= sizeof(LbpHeader) + LBP_REQUIRED_SECTION_COUNT * sizeof(LbpSection), "valid save"))
        return false;

      // 1. section_count == 4
      {
        Vec<u8> bytes = base;
        LbpHeader hdr = read_header(Span<const u8>(bytes.data(), bytes.size()));
        hdr.section_count = 4u;
        write_header(bytes, hdr);
        auto r = Project::load(Span<const u8>(bytes.data(), bytes.size()));
        if (!check(r.is_err() && r.unwrap_err() == LoadError::BadDirectory, "section_count 4 -> BadDirectory"))
          return false;
      }

      // 2. swapped fourcc order
      {
        Vec<u8> bytes = base;
        const Span<const u8> span(bytes.data(), bytes.size());
        const LbpSection s0 = read_section(span, 0u);
        const LbpSection s1 = read_section(span, 1u);
        write_section(bytes, 0u, s1);
        write_section(bytes, 1u, s0);
        recompute_dir_hash(bytes);
        auto r = Project::load(Span<const u8>(bytes.data(), bytes.size()));
        if (!check(r.is_err() && r.unwrap_err() == LoadError::BadDirectory, "swapped order -> BadDirectory"))
          return false;
      }

      // 3. section offset past the end
      {
        Vec<u8> bytes = base;
        LbpSection gblk = read_section(Span<const u8>(bytes.data(), bytes.size()), 4u);
        gblk.offset = static_cast<u64>(bytes.size()) + 8u;
        write_section(bytes, 4u, gblk);
        recompute_dir_hash(bytes);
        auto r = Project::load(Span<const u8>(bytes.data(), bytes.size()));
        if (!check(r.is_err() && r.unwrap_err() == LoadError::BadDirectory, "offset past end -> BadDirectory"))
          return false;
      }

      // 4. directory hash wrong
      {
        Vec<u8> bytes = base;
        LbpHeader hdr = read_header(Span<const u8>(bytes.data(), bytes.size()));
        hdr.directory_hash ^= 1ull;
        write_header(bytes, hdr);
        auto r = Project::load(Span<const u8>(bytes.data(), bytes.size()));
        if (!check(r.is_err() && r.unwrap_err() == LoadError::BadDirectory, "wrong dir hash -> BadDirectory"))
          return false;
      }

      return true;
    }

    auto error_bad_hash() -> bool
    {
      auto p = build_small_project_for_errors();
      Vec<u8> base;
      p->save(base);
      if (!check(base.size() >= sizeof(LbpHeader) + LBP_REQUIRED_SECTION_COUNT * sizeof(LbpSection), "valid save"))
        return false;

      // 1. flip a byte inside GBLK without fixing hashes
      {
        Vec<u8> bytes = base;
        const LbpSection gblk = read_section(Span<const u8>(bytes.data(), bytes.size()), 4u);
        if (!check(gblk.size > 0u, "GBLK non-empty"))
          return false;
        bytes[static_cast<usize>(gblk.offset)] ^= 0xFFu;
        auto r = Project::load(Span<const u8>(bytes.data(), bytes.size()));
        if (!check(r.is_err() && r.unwrap_err() == LoadError::BadHash, "GBLK byte flip -> BadHash"))
          return false;
      }

      // 2. flip a byte inside graph 0 block, fix GBLK hash and directory hash, leave GRPH block_hash wrong
      {
        Vec<u8> bytes = base;
        const Span<const u8> span(bytes.data(), bytes.size());
        const LbpSection grph = read_section(span, 3u);
        const LbpSection gblk = read_section(span, 4u);
        if (!check(grph.size >= 4u + 48u, "GRPH has graph 0"))
          return false;
        const u64 block_offset = read_u64_le(bytes.data() + static_cast<usize>(grph.offset) + 4u + 24u);
        const u64 block_size = read_u64_le(bytes.data() + static_cast<usize>(grph.offset) + 4u + 32u);
        if (!check(block_size > 0u && block_offset + block_size <= gblk.size, "graph 0 block valid"))
          return false;

        bytes[static_cast<usize>(gblk.offset + block_offset)] ^= 0xFFu;
        recompute_section_and_dir_hash(bytes, 4u);
        auto r = Project::load(Span<const u8>(bytes.data(), bytes.size()));
        if (!check(r.is_err() && r.unwrap_err() == LoadError::BadHash, "GRPH block_hash mismatch -> BadHash"))
          return false;
      }

      return true;
    }

    auto error_bad_strings() -> bool
    {
      auto p = build_small_project_for_errors();
      Vec<u8> bytes;
      p->save(bytes);
      if (!check(bytes.size() >= sizeof(LbpHeader) + LBP_REQUIRED_SECTION_COUNT * sizeof(LbpSection), "valid save"))
        return false;

      const LbpSection strs = read_section(Span<const u8>(bytes.data(), bytes.size()), 0u);
      if (!check(strs.size >= 12u, "STRS has >= 2 strings"))
        return false;

      // ends[0] is at offset + 4; changing 0 to 1 makes string 0 non-empty while keeping ends[0] <= ends[1].
      write_u32_le(bytes.data() + static_cast<usize>(strs.offset) + 4u, 1u);
      recompute_section_and_dir_hash(bytes, 0u);

      auto r = Project::load(Span<const u8>(bytes.data(), bytes.size()));
      return check(r.is_err() && r.unwrap_err() == LoadError::BadStrings, "non-empty string 0 -> BadStrings");
    }

    auto error_bad_types() -> bool
    {
      auto p = build_small_project_for_errors();
      Vec<u8> bytes;
      p->save(bytes);
      if (!check(bytes.size() >= sizeof(LbpHeader) + LBP_REQUIRED_SECTION_COUNT * sizeof(LbpSection), "valid save"))
        return false;

      const Span<const u8> span(bytes.data(), bytes.size());
      const LbpSection strs = read_section(span, 0u);
      const LbpSection type_sec = read_section(span, 1u);
      if (!check(type_sec.size >= 12u, "TYPE has entries"))
        return false;

      const u32 str_count = read_u32_le(bytes.data() + static_cast<usize>(strs.offset));
      const u32 type0_str_idx = read_u32_le(bytes.data() + static_cast<usize>(type_sec.offset) + 4u);
      if (!check(type0_str_idx > 0u && type0_str_idx < str_count, "type 0 string index valid"))
        return false;

      const usize ends_off = static_cast<usize>(strs.offset) + 4u;
      const u32 prev_end = read_u32_le(bytes.data() + ends_off + static_cast<usize>(type0_str_idx - 1u) * 4u);
      const u32 cur_end = read_u32_le(bytes.data() + ends_off + static_cast<usize>(type0_str_idx) * 4u);
      if (!check_eq(cur_end - prev_end, 4u, "type 0 name length == 4 (exec)"))
        return false;

      const usize data_off = ends_off + static_cast<usize>(str_count) * 4u + prev_end;
      const char repl[4] = {'f', 'l', 'o', 'w'};
      AU_UNSAFE std::memcpy(bytes.data() + data_off, repl, 4u);
      recompute_section_and_dir_hash(bytes, 0u);

      auto r = Project::load(Span<const u8>(bytes.data(), bytes.size()));
      return check(r.is_err() && r.unwrap_err() == LoadError::BadTypes, "type 0 renamed flow -> BadTypes");
    }

    auto error_bad_graphs() -> bool
    {
      auto p = build_small_project_for_errors();
      Vec<u8> base;
      p->save(base);
      if (!check(base.size() >= sizeof(LbpHeader) + LBP_REQUIRED_SECTION_COUNT * sizeof(LbpSection), "valid save"))
        return false;

      // 1. pin with type id 99
      {
        Vec<u8> bytes = base;
        const Span<const u8> span(bytes.data(), bytes.size());
        const LbpSection grph = read_section(span, 3u);
        const LbpSection gblk = read_section(span, 4u);
        const usize g0_off = static_cast<usize>(grph.offset) + 4u;
        const u32 node_count = read_u32_le(bytes.data() + g0_off + 12u);
        const u32 pin_count = read_u32_le(bytes.data() + g0_off + 16u);
        const u64 block_offset = read_u64_le(bytes.data() + g0_off + 24u);
        const u64 block_size = read_u64_le(bytes.data() + g0_off + 32u);
        if (!check(node_count > 0u && pin_count > 0u, "graph 0 has nodes and pins"))
          return false;

        const usize pin0_off = static_cast<usize>(gblk.offset + block_offset) + static_cast<usize>(node_count) * sizeof(LbpNode);
        LbpPin pin0{};
        AU_UNSAFE std::memcpy(&pin0, bytes.data() + pin0_off, sizeof(pin0));
        pin0.type = 99u;
        AU_UNSAFE std::memcpy(bytes.data() + pin0_off, &pin0, sizeof(pin0));

        const u64 new_block_hash =
            lbp_hash(Span<const u8>(bytes.data() + gblk.offset + block_offset, static_cast<usize>(block_size)));
        write_u64_le(bytes.data() + g0_off + 40u, new_block_hash);
        recompute_section_and_dir_hash(bytes, 3u);
        recompute_section_and_dir_hash(bytes, 4u);

        auto r = Project::load(Span<const u8>(bytes.data(), bytes.size()));
        if (!check(r.is_err() && r.unwrap_err() == LoadError::BadGraphs, "pin type 99 -> BadGraphs"))
          return false;
      }

      // 2. edge between two inputs
      {
        Vec<u8> bytes = base;
        const Span<const u8> span(bytes.data(), bytes.size());
        const LbpSection grph = read_section(span, 3u);
        const LbpSection gblk = read_section(span, 4u);
        const usize g0_off = static_cast<usize>(grph.offset) + 4u;
        const u32 node_count = read_u32_le(bytes.data() + g0_off + 12u);
        const u32 pin_count = read_u32_le(bytes.data() + g0_off + 16u);
        const u32 edge_count = read_u32_le(bytes.data() + g0_off + 20u);
        const u64 block_offset = read_u64_le(bytes.data() + g0_off + 24u);
        const u64 block_size = read_u64_le(bytes.data() + g0_off + 32u);
        if (!check(edge_count > 0u && pin_count >= 4u, "graph 0 has edges and pins"))
          return false;

        // Node 1 (For Loop) pins: 1..7 (2 = First Index in). Node 2 (Call F) pins: 8..11 (9 = x in).
        const usize edge0_off = static_cast<usize>(gblk.offset + block_offset) +
                                static_cast<usize>(node_count) * sizeof(LbpNode) +
                                static_cast<usize>(pin_count) * sizeof(LbpPin);
        LbpEdge edge0{};
        AU_UNSAFE std::memcpy(&edge0, bytes.data() + edge0_off, sizeof(edge0));
        edge0.source = 9u; // input pin "x" on Call F -> First Index input on For Loop
        AU_UNSAFE std::memcpy(bytes.data() + edge0_off, &edge0, sizeof(edge0));

        const u64 new_block_hash =
            lbp_hash(Span<const u8>(bytes.data() + gblk.offset + block_offset, static_cast<usize>(block_size)));
        write_u64_le(bytes.data() + g0_off + 40u, new_block_hash);
        recompute_section_and_dir_hash(bytes, 3u);
        recompute_section_and_dir_hash(bytes, 4u);

        auto r = Project::load(Span<const u8>(bytes.data(), bytes.size()));
        if (!check(r.is_err() && r.unwrap_err() == LoadError::BadGraphs, "edge between two inputs -> BadGraphs"))
          return false;
      }

      // 3. duplicate graph name
      {
        Vec<u8> bytes = base;
        const LbpSection grph = read_section(Span<const u8>(bytes.data(), bytes.size()), 3u);
        if (!check(grph.size >= 4u + 2u * 48u, "GRPH has 2 graphs"))
          return false;
        const u32 g0_name = read_u32_le(bytes.data() + static_cast<usize>(grph.offset) + 4u);
        write_u32_le(bytes.data() + static_cast<usize>(grph.offset) + 4u + 48u, g0_name);
        recompute_section_and_dir_hash(bytes, 3u);

        auto r = Project::load(Span<const u8>(bytes.data(), bytes.size()));
        if (!check(r.is_err() && r.unwrap_err() == LoadError::BadGraphs, "duplicate graph name -> BadGraphs"))
          return false;
      }

      return true;
    }

    auto error_bad_functions() -> bool
    {
      Project p;
      const SymbolId fn = p.add_function("F", Signature{}).unwrap();
      Graph *fg = p.graph(p.function_graph(fn));
      const NodeId builtin_n = fg->instantiate(p.library(), p.library().find("Integer Value"), 100.0f, 100.0f).unwrap();
      if (!check_eq(builtin_n, 2u, "builtin node is index 2"))
        return false;

      Vec<u8> bytes;
      p.save(bytes);
      if (!check(bytes.size() >= sizeof(LbpHeader) + LBP_REQUIRED_SECTION_COUNT * sizeof(LbpSection), "valid save"))
        return false;
      const LbpSection func = read_section(Span<const u8>(bytes.data(), bytes.size()), 2u);
      if (!check(func.offset + func.size <= bytes.size() && func.size >= 4u + 28u, "FUNC has function 0"))
        return false;

      // Function 0 record: {name(0), graph(4), entry(8), ret(12), ...}
      write_u32_le(bytes.data() + static_cast<usize>(func.offset) + 4u + 8u, builtin_n);
      recompute_section_and_dir_hash(bytes, 2u);

      auto r = Project::load(Span<const u8>(bytes.data(), bytes.size()));
      return check(r.is_err() && r.unwrap_err() == LoadError::BadFunctions,
                   "entry pointing at Builtin node -> BadFunctions");
    }

    auto rejects_all_prefixes() -> bool
    {
      auto p = build_small_project_for_errors();
      Vec<u8> bytes;
      p->save(bytes);
      if (!check(bytes.size() > sizeof(LbpHeader), "valid file larger than header"))
        return false;

      for (usize len = 0u; len < bytes.size(); ++len)
      {
        auto r = Project::load(Span<const u8>(bytes.data(), len));
        if (!check(r.is_err(), "truncated prefix rejected"))
          return false;
      }
      return true;
    }

    static auto build_with_grup_section(const Vec<u8> &base_5, Span<const u32> grup_words, const char fourcc[4])
        -> Vec<u8>
    {
      const usize old_dir_end = sizeof(LbpHeader) + LBP_REQUIRED_SECTION_COUNT * sizeof(LbpSection);
      const usize new_dir_end = sizeof(LbpHeader) + (LBP_REQUIRED_SECTION_COUNT + 1u) * sizeof(LbpSection);
      const usize payload_bytes = base_5.size() - old_dir_end;

      Vec<u8> out(new_dir_end + payload_bytes, 0u);
      AU_UNSAFE std::memcpy(out.data(), base_5.data(), sizeof(LbpHeader));
      AU_UNSAFE std::memcpy(out.data() + new_dir_end, base_5.data() + old_dir_end, payload_bytes);

      for (u32 i = 0u; i < LBP_REQUIRED_SECTION_COUNT; ++i)
      {
        LbpSection sec = read_section(Span<const u8>(base_5.data(), base_5.size()), i);
        sec.offset += sizeof(LbpSection);
        write_section(out, i, sec);
      }

      while ((out.size() & 7u) != 0u)
        out.push_back(0u);
      const u64 grup_off = static_cast<u64>(out.size());
      const u64 grup_size = static_cast<u64>(grup_words.size()) * sizeof(u32);
      for (u32 w : grup_words)
      {
        const usize pos = out.size();
        out.resize(pos + sizeof(u32));
        write_u32_le(out.data() + pos, w);
      }
      while ((out.size() & 7u) != 0u)
        out.push_back(0u);

      LbpSection grup_sec{};
      AU_UNSAFE std::memcpy(grup_sec.fourcc, fourcc, 4u);
      grup_sec.reserved = 0u;
      grup_sec.offset = grup_off;
      grup_sec.size = grup_size;
      grup_sec.hash = lbp_hash(Span<const u8>(out.data() + grup_off, static_cast<usize>(grup_size)));
      write_section(out, LBP_REQUIRED_SECTION_COUNT, grup_sec);

      LbpHeader hdr = read_header(Span<const u8>(out.data(), out.size()));
      hdr.section_count = LBP_REQUIRED_SECTION_COUNT + 1u;
      hdr.file_size = static_cast<u64>(out.size());
      write_header(out, hdr);
      recompute_dir_hash(out);
      return out;
    }

    auto groups_none_omits_grup_and_dissolved_not_saved() -> bool
    {
      auto p_plain = build_small_project_for_errors();
      Vec<u8> bytes_plain_1;
      Vec<u8> bytes_plain_2;
      p_plain->save(bytes_plain_1);
      p_plain->save(bytes_plain_2);
      if (!check(bytes_plain_1.size() >= sizeof(LbpHeader), "plain save non-empty"))
        return false;
      const LbpHeader hdr1 = read_header(Span<const u8>(bytes_plain_1.data(), bytes_plain_1.size()));
      if (!check_eq(hdr1.section_count, LBP_REQUIRED_SECTION_COUNT, "no groups -> section_count 5") ||
          !check_bytes_eq(Span<const u8>(bytes_plain_2.data(), bytes_plain_2.size()),
                          Span<const u8>(bytes_plain_1.data(), bytes_plain_1.size()), "save twice byte-identical"))
        return false;

      // Same project, with a group added, collapsed, and dissolved -> still 5 sections and identical bytes.
      auto p_dissolved = build_small_project_for_errors();
      Graph *mg = p_dissolved->graph(MAIN_GRAPH);
      const NodeId members[] = {0u, 1u};
      auto rg = mg->add_group(Span<const NodeId>(members, 2u), "Temp");
      if (!check(rg.is_ok(), "add_group succeeds") ||
          !check(mg->collapse(rg.unwrap()), "collapse succeeds") ||
          !check(mg->ungroup(rg.unwrap()), "ungroup dissolves group"))
        return false;

      Vec<u8> bytes_dissolved;
      p_dissolved->save(bytes_dissolved);
      if (!check(bytes_dissolved.size() >= sizeof(LbpHeader), "dissolved save non-empty"))
        return false;
      const LbpHeader hdr_d = read_header(Span<const u8>(bytes_dissolved.data(), bytes_dissolved.size()));
      return check_eq(hdr_d.section_count, LBP_REQUIRED_SECTION_COUNT, "dissolved group -> section_count 5") &&
             check_bytes_eq(Span<const u8>(bytes_dissolved.data(), bytes_dissolved.size()),
                            Span<const u8>(bytes_plain_1.data(), bytes_plain_1.size()),
                            "dissolved group bytes match project without group");
    }

    auto groups_round_trip_lazy_and_eager() -> bool
    {
      Project orig;
      const PinTypeId t_int = orig.types().find("integer");
      const TemplateId tmpl_int = orig.library().find("Integer Value");
      const TemplateId tmpl_for = orig.library().find("For Loop");

      Signature sig;
      sig.inputs.push_back({"x", t_int});
      sig.outputs.push_back({"y", t_int});
      const SymbolId fn = orig.add_function("F", sig).unwrap();
      const GraphId fn_gid = orig.function_graph(fn);

      // Main: dead node 0 (to verify dense renumbering of members), then n1, n2, n3, n4.
      Graph *mg = orig.graph(MAIN_GRAPH);
      const NodeId m_dead = mg->instantiate(orig.library(), tmpl_int, 0.0f, 0.0f).unwrap();
      const NodeId m1 = mg->instantiate(orig.library(), tmpl_int, 10.0f, 20.0f).unwrap();
      const NodeId m2 = mg->instantiate(orig.library(), tmpl_for, 250.0f, 20.0f).unwrap();
      const NodeId m3 = mg->instantiate(orig.library(), tmpl_int, 10.0f, 200.0f).unwrap();
      const NodeId m4 = orig.add_call(MAIN_GRAPH, fn, 500.0f, 200.0f).unwrap();
      mg = orig.graph(MAIN_GRAPH);
      (void)mg->connect(mg->node_output(m1, 0u), mg->node_input(m2, 1u));
      (void)mg->connect(mg->node_output(m3, 0u), mg->node_input(m4, 1u));
      (void)mg->remove_node(m_dead);

      const NodeId main_exp_m[] = {m1, m2};
      const NodeId main_col_m[] = {m3, m4};
      auto r_g0 = mg->add_group(Span<const NodeId>(main_exp_m, 2u), "MainExp");
      auto r_g1 = mg->add_group(Span<const NodeId>(main_col_m, 2u), "MainCol");
      if (!check(r_g0.is_ok() && r_g1.is_ok(), "add Main groups") ||
          !check(mg->collapse(r_g1.unwrap()), "collapse MainCol"))
        return false;

      // Function graph: group over Entry + Return, collapsed.
      Graph *fg = orig.graph(fn_gid);
      const NodeId fn_m[] = {orig.function_entry(fn), orig.function_return(fn)};
      auto r_fg = fg->add_group(Span<const NodeId>(fn_m, 2u), "FnCol");
      if (!check(r_fg.is_ok(), "add Function group") ||
          !check(fg->collapse(r_fg.unwrap()), "collapse FnCol"))
        return false;

      Vec<u8> bytes_orig;
      orig.save(bytes_orig);
      const String text_orig = orig.to_text();
      if (!check(bytes_orig.size() >= sizeof(LbpHeader) + (LBP_REQUIRED_SECTION_COUNT + 1u) * sizeof(LbpSection),
                 "saved with 6 sections"))
        return false;

      const LbpHeader hdr = read_header(Span<const u8>(bytes_orig.data(), bytes_orig.size()));
      const LbpSection last_sec = read_section(Span<const u8>(bytes_orig.data(), bytes_orig.size()), 5u);
      if (!check_eq(hdr.section_count, LBP_REQUIRED_SECTION_COUNT + 1u, "section_count == 6") ||
          !check(fourcc_equals(last_sec.fourcc, "GRUP"), "last section fourcc == GRUP"))
        return false;

      for (int pass = 0; pass < 2; ++pass)
      {
        const bool lazy = (pass == 0);
        auto r_load = Project::load(Span<const u8>(bytes_orig.data(), bytes_orig.size()), lazy);
        if (!check(r_load.is_ok(), lazy ? "lazy load succeeds" : "eager load succeeds"))
          return false;
        au::memory::Box<Project> loaded = std::move(r_load).unwrap();

        if (lazy && !check_not(loaded->is_graph_loaded(fn_gid), "function graph initially pending in lazy load"))
          return false;

        // Check loaded groups in Main and Function graph.
        const Graph *lmg = loaded->graph(MAIN_GRAPH);
        if (!check(lmg != nullptr, "Main graph loaded") ||
            !check_eq(lmg->group_count(), 2u, "Main has 2 groups") ||
            !check_eq(lmg->group_title(0u), "MainExp", "Main group 0 title") ||
            !check_not(lmg->is_group_collapsed(0u), "Main group 0 expanded") ||
            !check_eq(lmg->group_proxy(0u), INVALID_INDEX, "Main group 0 has no proxy") ||
            !check_eq(lmg->group_title(1u), "MainCol", "Main group 1 title") ||
            !check(lmg->is_group_collapsed(1u), "Main group 1 collapsed") ||
            !check_neq(lmg->group_proxy(1u), INVALID_INDEX, "Main group 1 has proxy") ||
            !check(lmg->is_node_live(lmg->group_proxy(1u)), "Main group 1 proxy live") ||
            !check(lmg->is_proxy_node(lmg->group_proxy(1u)), "Main group 1 proxy is_proxy_node"))
          return false;

        const Span<const NodeId> lm0 = lmg->group_members(0u);
        const Span<const NodeId> lm1 = lmg->group_members(1u);
        if (!check_eq(static_cast<u32>(lm0.size()), 2u, "MainExp 2 members") ||
            !check_eq(lm0[0], 0u, "MainExp dense member 0") ||
            !check_eq(lm0[1], 1u, "MainExp dense member 1") ||
            !check_eq(static_cast<u32>(lm1.size()), 2u, "MainCol 2 members") ||
            !check_eq(lm1[0], 2u, "MainCol dense member 2") ||
            !check_eq(lm1[1], 3u, "MainCol dense member 3"))
          return false;

        const Graph *lfg = loaded->graph(fn_gid);
        if (!check(lfg != nullptr, "Function graph decoded") ||
            !check_eq(lfg->group_count(), 1u, "Function graph has 1 group") ||
            !check_eq(lfg->group_title(0u), "FnCol", "FnCol title") ||
            !check(lfg->is_group_collapsed(0u), "FnCol collapsed") ||
            !check_neq(lfg->group_proxy(0u), INVALID_INDEX, "FnCol has proxy") ||
            !check(lfg->is_node_live(lfg->group_proxy(0u)), "FnCol proxy live"))
          return false;

        const Span<const NodeId> lfm = lfg->group_members(0u);
        if (!check_eq(static_cast<u32>(lfm.size()), 2u, "FnCol 2 members") ||
            !check_eq(lfm[0], 0u, "FnCol member 0") ||
            !check_eq(lfm[1], 1u, "FnCol member 1"))
          return false;

        if (!check_eq(loaded->to_text(), text_orig, "loaded to_text matches original"))
          return false;

        Vec<u8> bytes_resaved;
        loaded->save(bytes_resaved);
        if (!check_bytes_eq(Span<const u8>(bytes_resaved.data(), bytes_resaved.size()),
                            Span<const u8>(bytes_orig.data(), bytes_orig.size()), "resaved bytes match original"))
          return false;
      }

      return true;
    }

    auto to_text_groups() -> bool
    {
      Project p;
      const PinTypeId t_int = p.types().find("integer");
      const TemplateId tmpl_int = p.library().find("Integer Value");
      const TemplateId tmpl_for = p.library().find("For Loop");
      Graph *g = p.graph(MAIN_GRAPH);

      const NodeId n_dead = g->instantiate(p.library(), tmpl_int, 0.0f, 0.0f).unwrap();
      const NodeId n1 = g->instantiate(p.library(), tmpl_int, 0.0f, 100.0f).unwrap();
      const NodeId n_dead_member = g->instantiate(p.library(), tmpl_int, 0.0f, 200.0f).unwrap();
      const NodeId n2 = g->instantiate(p.library(), tmpl_for, 300.0f, 0.0f).unwrap();
      const NodeId n3 = g->instantiate(p.library(), tmpl_int, 0.0f, 300.0f).unwrap();

      g->set_value(n1, "1");
      g->set_value(n3, "3");
      (void)g->connect(g->node_output(n1, 0u), g->node_input(n2, 1u)).unwrap();

      const NodeId m_dis[] = {n3};
      auto r_dis = g->add_group(Span<const NodeId>(m_dis, 1u), "Dis");
      const NodeId m_col[] = {n1, n_dead_member, n2};
      auto r_col = g->add_group(Span<const NodeId>(m_col, 3u), "G");
      const NodeId m_emp[] = {n_dead};
      auto r_emp = g->add_group(Span<const NodeId>(m_emp, 1u), "Empty");
      if (!check(r_dis.is_ok() && r_col.is_ok() && r_emp.is_ok(), "add groups") ||
          !check(g->ungroup(r_dis.unwrap()), "ungroup Dis") ||
          !check(g->remove_node(n_dead), "remove n_dead") ||
          !check(g->remove_node(n_dead_member), "remove n_dead_member") ||
          !check(g->collapse(r_col.unwrap()), "collapse G"))
        return false;

      const NodeId m_exp[] = {n3};
      auto r_exp = g->add_group(Span<const NodeId>(m_exp, 1u), "H");
      if (!check(r_exp.is_ok(), "add group H"))
        return false;

      const String int_hex = hex32(p.types().color(t_int));
      const StringView int_hex_sv = int_hex;

      String expected = format_type_lines(p.types());
      expected.append("functions 0\n"
                      "graphs 1\n"
                      "  0 \"Main\" main\n"
                      "    node 0 builtin \"Integer Value\" 0 100 ");
      expected.append(int_hex_sv);
      expected.append("\n"
                      "      template \"Integer Value\"\n"
                      "      value integer \"1\"\n"
                      "      pin 0 out \"\" 3\n"
                      "    node 1 builtin \"For Loop\" 300 0 FFDB7DC7\n"
                      "      template \"For Loop\"\n"
                      "      pin 1 in \"\" 0\n"
                      "      pin 2 in \"First Index\" 3\n"
                      "      pin 3 in \"Last Index\" 3\n"
                      "      pin 4 in \"Step\" 3\n"
                      "      pin 5 out \"Loop Body\" 0\n"
                      "      pin 6 out \"Index\" 3\n"
                      "      pin 7 out \"Completed\" 0\n"
                      "    node 2 builtin \"Integer Value\" 0 300 ");
      expected.append(int_hex_sv);
      expected.append("\n"
                      "      template \"Integer Value\"\n"
                      "      value integer \"3\"\n"
                      "      pin 8 out \"\" 3\n"
                      "    edge 0 0 2\n"
                      "    group 0 \"G\" collapsed 0 1\n"
                      "    group 1 \"H\" expanded 2\n");

      return check_eq(p.to_text(), expected, "to_text group lines with dense ids and dropped removed member");
    }

    auto error_bad_groups() -> bool
    {
      auto p = build_small_project_for_errors();
      Vec<u8> base;
      p->save(base);
      if (!check(base.size() >= sizeof(LbpHeader) + LBP_REQUIRED_SECTION_COUNT * sizeof(LbpSection), "valid save"))
        return false;

      // Graph 0 has 3 nodes (0, 1, 2); Graph 1 has 2 nodes (0, 1). String 0 is "".
      // 1. member id out of range
      {
        const Vec<u32> words = {2u, 1u, 0u, 0u, 2u, 0u, 99u, 0u};
        const Vec<u8> bytes = build_with_grup_section(base, Span<const u32>(words.data(), words.size()), "GRUP");
        auto r = Project::load(Span<const u8>(bytes.data(), bytes.size()));
        if (!check(r.is_err() && r.unwrap_err() == LoadError::BadGroups, "member id out of range -> BadGroups"))
          return false;
      }

      // 2. a node in two groups
      {
        const Vec<u32> words = {2u, 2u, 0u, 0u, 1u, 0u, 0u, 0u, 1u, 0u, 0u};
        const Vec<u8> bytes = build_with_grup_section(base, Span<const u32>(words.data(), words.size()), "GRUP");
        auto r = Project::load(Span<const u8>(bytes.data(), bytes.size()));
        if (!check(r.is_err() && r.unwrap_err() == LoadError::BadGroups, "node in two groups -> BadGroups"))
          return false;
      }

      // 3. empty group (member_count == 0)
      {
        const Vec<u32> words = {2u, 1u, 0u, 0u, 0u, 0u};
        const Vec<u8> bytes = build_with_grup_section(base, Span<const u32>(words.data(), words.size()), "GRUP");
        auto r = Project::load(Span<const u8>(bytes.data(), bytes.size()));
        if (!check(r.is_err() && r.unwrap_err() == LoadError::BadGroups, "empty group -> BadGroups"))
          return false;
      }

      // 4. collapsed value 2
      {
        const Vec<u32> words = {2u, 1u, 0u, 2u, 1u, 0u, 0u};
        const Vec<u8> bytes = build_with_grup_section(base, Span<const u32>(words.data(), words.size()), "GRUP");
        auto r = Project::load(Span<const u8>(bytes.data(), bytes.size()));
        if (!check(r.is_err() && r.unwrap_err() == LoadError::BadGroups, "collapsed value 2 -> BadGroups"))
          return false;
      }

      // 5. graph_count mismatch
      {
        const Vec<u32> words = {1u, 1u, 0u, 0u, 1u, 0u};
        const Vec<u8> bytes = build_with_grup_section(base, Span<const u32>(words.data(), words.size()), "GRUP");
        auto r = Project::load(Span<const u8>(bytes.data(), bytes.size()));
        if (!check(r.is_err() && r.unwrap_err() == LoadError::BadGroups, "graph_count mismatch -> BadGroups"))
          return false;
      }

      return true;
    }

    auto error_bad_directory_grup() -> bool
    {
      auto p = build_small_project_for_errors();
      Vec<u8> base;
      p->save(base);
      if (!check(base.size() >= sizeof(LbpHeader) + LBP_REQUIRED_SECTION_COUNT * sizeof(LbpSection), "valid save"))
        return false;

      const Vec<u32> words = {2u, 1u, 0u, 0u, 1u, 0u, 0u};
      const Vec<u8> bytes = build_with_grup_section(base, Span<const u32>(words.data(), words.size()), "STRS");
      auto r = Project::load(Span<const u8>(bytes.data(), bytes.size()));
      return check(r.is_err() && r.unwrap_err() == LoadError::BadDirectory,
                   "section_count 6 with required fourcc STRS after GBLK -> BadDirectory");
    }

    auto error_bad_graphs_group_kind() -> bool
    {
      auto p = build_small_project_for_errors();
      Vec<u8> bytes;
      p->save(bytes);
      if (!check(bytes.size() >= sizeof(LbpHeader) + LBP_REQUIRED_SECTION_COUNT * sizeof(LbpSection), "valid save"))
        return false;

      const Span<const u8> span(bytes.data(), bytes.size());
      const LbpSection grph = read_section(span, 3u);
      const LbpSection gblk = read_section(span, 4u);
      const usize g0_off = static_cast<usize>(grph.offset) + 4u;
      const u32 node_count = read_u32_le(bytes.data() + g0_off + 12u);
      const u64 block_offset = read_u64_le(bytes.data() + g0_off + 24u);
      const u64 block_size = read_u64_le(bytes.data() + g0_off + 32u);
      if (!check(node_count > 0u, "graph 0 has nodes"))
        return false;

      const usize node0_off = static_cast<usize>(gblk.offset + block_offset);
      LbpNode node0{};
      AU_UNSAFE std::memcpy(&node0, bytes.data() + node0_off, sizeof(node0));
      node0.kind = static_cast<u8>(NodeKind::Group); // 4
      AU_UNSAFE std::memcpy(bytes.data() + node0_off, &node0, sizeof(node0));

      const u64 new_block_hash =
          lbp_hash(Span<const u8>(bytes.data() + gblk.offset + block_offset, static_cast<usize>(block_size)));
      write_u64_le(bytes.data() + g0_off + 40u, new_block_hash);
      recompute_section_and_dir_hash(bytes, 3u);
      recompute_section_and_dir_hash(bytes, 4u);

      auto r = Project::load(Span<const u8>(bytes.data(), bytes.size()));
      return check(r.is_err() && r.unwrap_err() == LoadError::BadGraphs, "GBLK node with kind 4 (Group) -> BadGraphs");
    }
  };

  const test::AutoRegister<LbpBlock> _registered;
} // namespace
