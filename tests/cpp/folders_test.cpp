// LogicBlocks: The Visual Logic Engine
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
// Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
//
// This source code is licensed under the Apache License, Version 2.0.
// A copy of this license is included in the LICENSE file at the root of this project,
// and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.

#include <auxid/macros.hpp>

#include <cstring>
#include <utility>

import auxid;
import auxid.test;
import logicblocks;

using namespace au;
using namespace lb;

namespace
{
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

  auto write_u32_le(u8 *p, u32 v) noexcept -> void
  {
    AU_UNSAFE std::memcpy(p, &v, sizeof(v));
  }

  auto read_u32_le(const u8 *p) noexcept -> u32
  {
    u32 v = 0u;
    AU_UNSAFE std::memcpy(&v, p, sizeof(v));
    return v;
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

  auto append_bytes(Vec<u8> &out, const void *src, usize n) -> void
  {
    if (n == 0u)
      return;
    const usize old = out.size();
    out.resize(old + n);
    AU_UNSAFE std::memcpy(out.data() + old, src, n);
  }

  auto append_u32(Vec<u8> &out, u32 v) -> void
  {
    append_bytes(out, &v, sizeof(v));
  }

  auto make_bytes(Span<const u8> init) -> Vec<u8>
  {
    Vec<u8> out;
    out.resize(init.size());
    if (!init.empty())
      AU_UNSAFE std::memcpy(out.data(), init.data(), init.size());
    return out;
  }

  struct SectionBlob
  {
    char fourcc[4];
    Vec<u8> data;
  };

  auto rewrite_section_bytes(const Vec<u8> &base, u32 sec_idx, Span<const u8> new_data) -> Vec<u8>
  {
    const LbpHeader old_hdr = read_header(Span<const u8>(base.data(), base.size()));
    const usize dir_bytes = static_cast<usize>(old_hdr.section_count) * sizeof(LbpSection);
    usize cursor = (sizeof(LbpHeader) + dir_bytes + 7u) & ~usize(7u);

    Vec<SectionBlob> all;
    all.reserve(old_hdr.section_count);
    for (u32 i = 0u; i < old_hdr.section_count; ++i)
    {
      const LbpSection sec = read_section(Span<const u8>(base.data(), base.size()), i);
      SectionBlob blob{};
      AU_UNSAFE std::memcpy(blob.fourcc, sec.fourcc, 4u);
      if (i == sec_idx)
      {
        blob.data.resize(new_data.size());
        if (!new_data.empty())
          AU_UNSAFE std::memcpy(blob.data.data(), new_data.data(), new_data.size());
      }
      else
      {
        blob.data.resize(static_cast<usize>(sec.size));
        if (sec.size > 0u)
          AU_UNSAFE std::memcpy(blob.data.data(), base.data() + sec.offset, static_cast<usize>(sec.size));
      }
      all.push_back(std::move(blob));
    }

    Vec<LbpSection> dir(old_hdr.section_count);
    for (u32 i = 0u; i < old_hdr.section_count; ++i)
    {
      AU_UNSAFE std::memcpy(dir[i].fourcc, all[i].fourcc, 4u);
      dir[i].reserved = 0u;
      dir[i].offset = static_cast<u64>(cursor);
      dir[i].size = static_cast<u64>(all[i].data.size());
      dir[i].hash = lbp_hash(Span<const u8>(all[i].data.data(), all[i].data.size()));
      cursor = (cursor + all[i].data.size() + 7u) & ~usize(7u);
    }

    Vec<u8> out(cursor, 0u);
    for (u32 i = 0u; i < old_hdr.section_count; ++i)
    {
      if (!all[i].data.empty())
        AU_UNSAFE std::memcpy(out.data() + dir[i].offset, all[i].data.data(), all[i].data.size());
    }
    AU_UNSAFE std::memcpy(out.data() + sizeof(LbpHeader), dir.data(), dir_bytes);

    LbpHeader hdr = old_hdr;
    hdr.file_size = static_cast<u64>(out.size());
    write_header(out, hdr);
    recompute_dir_hash(out);
    return out;
  }

  auto make_project_with_function() -> au::memory::Box<Project>
  {
    auto p = au::memory::make_box<Project>();
    const PinTypeId t_int = p->types().find("integer");
    Signature sig;
    sig.inputs.push_back({"x", t_int});
    sig.outputs.push_back({"y", t_int});
    const SymbolId fn = p->add_function("Fn", sig).unwrap();
    (void)p->add_call(MAIN_GRAPH, fn, 100.0f, 50.0f);
    return p;
  }

  struct FoldersBlock final : test::Block
  {
    [[nodiscard]] auto get_name() const -> const char * override
    {
      return "lb::folders";
    }

    auto declare_tests() -> void override
    {
      add_test("set_get_and_errors", [this] { return set_get_and_errors(); });
      add_test("tree_queries_graphs_and_subfolders", [this] { return tree_queries_graphs_and_subfolders(); });
      add_test("save_load_lazy_eager_and_no_fldr", [this] { return save_load_lazy_eager_and_no_fldr(); });
      add_test("directory_order_and_errors", [this] { return directory_order_and_errors(); });
      add_test("error_bad_folders_and_precedence", [this] { return error_bad_folders_and_precedence(); });
      add_test("to_text_folder_lines", [this] { return to_text_folder_lines(); });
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

    auto check_graph_list(const Vec<GraphId> &actual, Span<const GraphId> expected, const char *label) -> bool
    {
      if (!check_eq(static_cast<u32>(actual.size()), static_cast<u32>(expected.size()), label))
        return false;
      for (usize i = 0u; i < expected.size(); ++i)
      {
        if (!check_eq(actual[i], expected[i], label))
          return false;
      }
      return true;
    }

    auto check_string_list(const Vec<String> &actual, Span<const char *const> expected, const char *label) -> bool
    {
      if (!check_eq(static_cast<u32>(actual.size()), static_cast<u32>(expected.size()), label))
        return false;
      for (usize i = 0u; i < expected.size(); ++i)
      {
        if (!check_eq(actual[i], expected[i], label))
          return false;
      }
      return true;
    }

    auto set_get_and_errors() -> bool
    {
      auto p = make_project_with_function();
      const GraphId fn_gid = 1u;
      const GraphId g2 = p->add_graph("Extra").unwrap();

      // Defaults and invalid GraphIds
      if (!check_eq(p->graph_folder(MAIN_GRAPH), "", "fresh main folder is root") ||
          !check_eq(p->graph_folder(fn_gid), "", "fresh fn folder is root") ||
          !check_eq(p->graph_folder(g2), "", "fresh extra folder is root") ||
          !check_eq(p->graph_folder(99u), "", "oob graph_folder is empty") ||
          !check_eq(p->graph_folder(INVALID_GRAPH), "", "INVALID_GRAPH graph_folder is empty"))
        return false;

      auto r_oob = p->set_graph_folder(99u, "A");
      auto r_inv = p->set_graph_folder(INVALID_GRAPH, "/bad"); // InvalidGraph checked before BadFolder
      if (!check(r_oob.is_err() && r_oob.unwrap_err() == ProjectError::InvalidGraph, "oob -> InvalidGraph") ||
          !check(r_inv.is_err() && r_inv.unwrap_err() == ProjectError::InvalidGraph, "INVALID_GRAPH -> InvalidGraph"))
        return false;

      // Set valid folders on Main, Function, and extra graphs
      if (!check(p->set_graph_folder(MAIN_GRAPH, "Entry").is_ok(), "set main folder") ||
          !check(p->set_graph_folder(fn_gid, "Mathlib/Algebra/Group").is_ok(), "set fn folder") ||
          !check(p->set_graph_folder(g2, "A/B").is_ok(), "set extra folder") ||
          !check_eq(p->graph_folder(MAIN_GRAPH), "Entry", "read main folder") ||
          !check_eq(p->graph_folder(fn_gid), "Mathlib/Algebra/Group", "read fn folder") ||
          !check_eq(p->graph_folder(g2), "A/B", "read extra folder"))
        return false;

      // BadFolder cases (and existing folder stays unchanged)
      const char *const bad_folders[] = {"/", "/A", "/A/B", "A/", "A/B/", "A//B", "A///B"};
      for (const char *bad : bad_folders)
      {
        auto r = p->set_graph_folder(g2, bad);
        if (!check(r.is_err() && r.unwrap_err() == ProjectError::BadFolder, bad) ||
            !check_eq(p->graph_folder(g2), "A/B", "folder unchanged after BadFolder"))
          return false;
      }

      // Move back to root with ""
      if (!check(p->set_graph_folder(fn_gid, "").is_ok(), "reset fn folder to root") ||
          !check_eq(p->graph_folder(fn_gid), "", "fn folder is root again") ||
          !check(p->set_graph_folder(MAIN_GRAPH, "").is_ok(), "reset main folder to root") ||
          !check_eq(p->graph_folder(MAIN_GRAPH), "", "main folder is root again"))
        return false;

      return true;
    }

    auto tree_queries_graphs_and_subfolders() -> bool
    {
      Project p;
      const PinTypeId t_int = p.types().find("integer");
      Signature sig;
      sig.inputs.push_back({"x", t_int});

      // Graph 0 (Main): root
      const GraphId g1 = p.add_graph("G1").unwrap();             // "E"
      const GraphId g2 = p.add_graph("G2").unwrap();             // "A/B/C"
      const GraphId g3 = p.add_graph("G3").unwrap();             // "A"
      const SymbolId fn = p.add_function("FnTree", sig).unwrap();
      const GraphId g4 = p.function_graph(fn);                   // "A/D"
      const GraphId g5 = p.add_graph("G5").unwrap();             // "A/B/C"
      const GraphId g6 = p.add_graph("G6").unwrap();             // "a" (lowercase tests byte-wise sort)
      const GraphId g7 = p.add_graph("G7").unwrap();             // "A"
      const GraphId g8 = p.add_graph("G8").unwrap();             // root ""
      const GraphId g9 = p.add_graph("G9").unwrap();             // "AB/Z" (prefix trap for "A")

      if (!check(p.set_graph_folder(g1, "E").is_ok(), "g1 -> E") ||
          !check(p.set_graph_folder(g2, "A/B/C").is_ok(), "g2 -> A/B/C") ||
          !check(p.set_graph_folder(g3, "A").is_ok(), "g3 -> A") ||
          !check(p.set_graph_folder(g4, "A/D").is_ok(), "g4 (fn) -> A/D") ||
          !check(p.set_graph_folder(g5, "A/B/C").is_ok(), "g5 -> A/B/C") ||
          !check(p.set_graph_folder(g6, "a").is_ok(), "g6 -> a") ||
          !check(p.set_graph_folder(g7, "A").is_ok(), "g7 -> A") ||
          !check(p.set_graph_folder(g9, "AB/Z").is_ok(), "g9 -> AB/Z"))
        return false;
      (void)g8;

      const GraphId exp_root[] = {MAIN_GRAPH, g8};
      const GraphId exp_a[] = {g3, g7};
      const GraphId exp_abc[] = {g2, g5};
      const GraphId exp_ad[] = {g4};
      const GraphId exp_e[] = {g1};
      if (!check_graph_list(p.graphs_in_folder(""), exp_root, "graphs_in_folder root") ||
          !check_graph_list(p.graphs_in_folder("A"), exp_a, "graphs_in_folder A") ||
          !check_graph_list(p.graphs_in_folder("A/B"), {}, "graphs_in_folder A/B empty") ||
          !check_graph_list(p.graphs_in_folder("A/B/C"), exp_abc, "graphs_in_folder A/B/C") ||
          !check_graph_list(p.graphs_in_folder("A/D"), exp_ad, "graphs_in_folder A/D") ||
          !check_graph_list(p.graphs_in_folder("E"), exp_e, "graphs_in_folder E") ||
          !check_graph_list(p.graphs_in_folder("Missing"), {}, "graphs_in_folder Missing empty") ||
          !check_graph_list(p.graphs_in_folder("A/"), {}, "graphs_in_folder invalid empty"))
        return false;

      // subfolders("") -> ["A", "AB", "E", "a"] (sorted byte-wise ascending, no duplicates)
      const char *const exp_top[] = {"A", "AB", "E", "a"};
      // subfolders("A") -> ["B", "D"] ("B" only has graphs deeper down in "A/B/C")
      const char *const exp_sub_a[] = {"B", "D"};
      const char *const exp_sub_ab[] = {"C"};
      const char *const exp_sub_ab2[] = {"Z"};
      if (!check_string_list(p.subfolders(""), exp_top, "subfolders root sorted unique") ||
          !check_string_list(p.subfolders("A"), exp_sub_a, "subfolders A includes B from A/B/C") ||
          !check_string_list(p.subfolders("A/B"), exp_sub_ab, "subfolders A/B") ||
          !check_string_list(p.subfolders("A/B/C"), {}, "subfolders A/B/C leaf") ||
          !check_string_list(p.subfolders("AB"), exp_sub_ab2, "subfolders AB") ||
          !check_string_list(p.subfolders("E"), {}, "subfolders E leaf") ||
          !check_string_list(p.subfolders("Missing"), {}, "subfolders Missing") ||
          !check_string_list(p.subfolders("A/"), {}, "subfolders invalid"))
        return false;

      return true;
    }

    auto save_load_lazy_eager_and_no_fldr() -> bool
    {
      // 1. All root -> no FLDR section written (even after moving to a folder and back to "").
      {
        auto p = make_project_with_function();
        (void)p->set_graph_folder(1u, "Temp");
        (void)p->set_graph_folder(1u, "");
        Vec<u8> bytes;
        p->save(bytes);
        const LbpHeader hdr = read_header(Span<const u8>(bytes.data(), bytes.size()));
        if (!check_eq(hdr.section_count, LBP_REQUIRED_SECTION_COUNT, "all root -> 5 sections (no FLDR)"))
          return false;
      }

      // 2. Mixed root and nested folders, including Function graph, lazy + eager load, byte-identical re-save.
      auto orig = make_project_with_function();
      const GraphId g2 = orig->add_graph("Extra").unwrap();
      const GraphId g3 = orig->add_graph("RootToo").unwrap();
      if (!check(orig->set_graph_folder(MAIN_GRAPH, "Top").is_ok(), "main folder") ||
          !check(orig->set_graph_folder(1u, "Mathlib/Algebra/Group").is_ok(), "fn folder") ||
          !check(orig->set_graph_folder(g2, "Mathlib/Topology").is_ok(), "extra folder"))
        return false;
      (void)g3;

      Vec<u8> bytes_orig;
      orig->save(bytes_orig);
      const String text_orig = orig->to_text();

      for (int pass = 0; pass < 2; ++pass)
      {
        const bool lazy = (pass == 0);
        auto r = Project::load(Span<const u8>(bytes_orig.data(), bytes_orig.size()), lazy);
        if (!check(r.is_ok(), lazy ? "lazy load ok" : "eager load ok"))
          return false;
        au::memory::Box<Project> loaded = std::move(r).unwrap();

        if (lazy)
        {
          if (!check(loaded->is_graph_loaded(MAIN_GRAPH), "main graph loaded eagerly") ||
              !check_not(loaded->is_graph_loaded(1u), "fn graph starts lazy") ||
              !check_not(loaded->is_graph_loaded(g2), "extra graph starts lazy"))
            return false;
        }

        if (!check_eq(loaded->graph_folder(MAIN_GRAPH), "Top", "loaded main folder") ||
            !check_eq(loaded->graph_folder(1u), "Mathlib/Algebra/Group", "loaded fn folder") ||
            !check_eq(loaded->graph_folder(g2), "Mathlib/Topology", "loaded extra folder") ||
            !check_eq(loaded->graph_folder(g3), "", "loaded root folder"))
          return false;

        const char *const exp_top[] = {"Mathlib", "Top"};
        const char *const exp_math[] = {"Algebra", "Topology"};
        const GraphId exp_root[] = {g3};
        if (!check_string_list(loaded->subfolders(""), exp_top, "subfolders root on loaded") ||
            !check_string_list(loaded->subfolders("Mathlib"), exp_math, "subfolders Mathlib on loaded") ||
            !check_graph_list(loaded->graphs_in_folder(""), exp_root, "graphs_in_folder root on loaded"))
          return false;

        if (lazy)
        {
          if (!check_not(loaded->is_graph_loaded(1u), "folder queries did not decode fn graph") ||
              !check_not(loaded->is_graph_loaded(g2), "folder queries did not decode extra graph"))
            return false;
        }

        Vec<u8> resaved;
        loaded->save(resaved);
        if (!check_bytes_eq(Span<const u8>(resaved.data(), resaved.size()),
                            Span<const u8>(bytes_orig.data(), bytes_orig.size()), "save->load->save byte-identical") ||
            !check_eq(loaded->to_text(), text_orig, "to_text matches orig"))
          return false;

        if (lazy)
        {
          // Also verify set_graph_folder works on a lazy graph without decoding it.
          auto r2 = Project::load(Span<const u8>(bytes_orig.data(), bytes_orig.size()), true);
          if (!check(r2.is_ok(), "second lazy load ok"))
            return false;
          au::memory::Box<Project> lazy_mut = std::move(r2).unwrap();
          if (!check(lazy_mut->set_graph_folder(g2, "Moved/Before/Decode").is_ok(), "set folder on lazy graph") ||
              !check_not(lazy_mut->is_graph_loaded(g2), "set_graph_folder did not decode graph"))
            return false;
          const Graph *decoded_g2 = lazy_mut->graph(g2);
          if (!check(decoded_g2 != nullptr && lazy_mut->is_graph_loaded(g2), "decode g2") ||
              !check_eq(lazy_mut->graph_folder(g2), "Moved/Before/Decode", "updated folder kept after decode"))
            return false;
        }
      }
      return true;
    }

    auto directory_order_and_errors() -> bool
    {
      auto p = make_project_with_function();
      Graph *mg = p->graph(MAIN_GRAPH);
      const NodeId n0 = mg->instantiate(p->library(), p->library().find("Integer Value"), 0.0f, 0.0f).unwrap();
      const NodeId m[] = {n0};
      (void)mg->add_group(Span<const NodeId>(m, 1u), "G").unwrap();
      const u8 ext_data[] = {1u, 2u};
      (void)p->set_extension("host", Span<const u8>(ext_data, sizeof(ext_data)));
      (void)p->set_graph_key(MAIN_GRAPH, "gkey");
      (void)p->set_graph_folder(MAIN_GRAPH, "A/B");

      Vec<u8> base;
      p->save(base);
      const Span<const u8> span(base.data(), base.size());
      const LbpHeader hdr = read_header(span);
      if (!check_eq(hdr.section_count, 9u, "9 sections (5 + GRUP + EXTN + KEYS + FLDR)"))
        return false;

      const LbpSection s5 = read_section(span, 5u);
      const LbpSection s6 = read_section(span, 6u);
      const LbpSection s7 = read_section(span, 7u);
      const LbpSection s8 = read_section(span, 8u);
      if (!check(fourcc_equals(s5.fourcc, "GRUP"), "section 5 is GRUP") ||
          !check(fourcc_equals(s6.fourcc, "EXTN"), "section 6 is EXTN") ||
          !check(fourcc_equals(s7.fourcc, "KEYS"), "section 7 is KEYS") ||
          !check(fourcc_equals(s8.fourcc, "FLDR"), "section 8 is FLDR"))
        return false;

      // FLDR before KEYS -> BadDirectory
      {
        Vec<u8> bad = base;
        write_section(bad, 7u, s8);
        write_section(bad, 8u, s7);
        recompute_dir_hash(bad);
        auto r = Project::load(Span<const u8>(bad.data(), bad.size()));
        if (!check(r.is_err() && r.unwrap_err() == LoadError::BadDirectory, "FLDR before KEYS -> BadDirectory"))
          return false;
      }

      // FLDR before EXTN -> BadDirectory
      {
        Vec<u8> bad = base;
        write_section(bad, 6u, s8);
        write_section(bad, 7u, s6);
        write_section(bad, 8u, s7);
        recompute_dir_hash(bad);
        auto r = Project::load(Span<const u8>(bad.data(), bad.size()));
        if (!check(r.is_err() && r.unwrap_err() == LoadError::BadDirectory, "FLDR before EXTN -> BadDirectory"))
          return false;
      }

      // FLDR before GRUP -> BadDirectory
      {
        Vec<u8> bad = base;
        write_section(bad, 5u, s8);
        write_section(bad, 6u, s5);
        write_section(bad, 7u, s6);
        write_section(bad, 8u, s7);
        recompute_dir_hash(bad);
        auto r = Project::load(Span<const u8>(bad.data(), bad.size()));
        if (!check(r.is_err() && r.unwrap_err() == LoadError::BadDirectory, "FLDR before GRUP -> BadDirectory"))
          return false;
      }

      // Duplicate FLDR -> BadDirectory
      {
        Vec<u8> bad = base;
        write_section(bad, 7u, s8);
        recompute_dir_hash(bad);
        auto r = Project::load(Span<const u8>(bad.data(), bad.size()));
        if (!check(r.is_err() && r.unwrap_err() == LoadError::BadDirectory, "duplicate FLDR -> BadDirectory"))
          return false;
      }

      return true;
    }

    auto error_bad_folders_and_precedence() -> bool
    {
      // Base with GRUP + EXTN + KEYS + FLDR (section 5 = GRUP, 6 = EXTN, 7 = KEYS, 8 = FLDR).
      // Also store invalid-folder-shaped strings in node keys so they exist in STRS for testing.
      auto p = make_project_with_function();
      Graph *mg = p->graph(MAIN_GRAPH);
      const TemplateId tmpl_int = p->library().find("Integer Value");
      const NodeId n0 = mg->instantiate(p->library(), tmpl_int, 0.0f, 0.0f).unwrap();
      const NodeId n1 = mg->instantiate(p->library(), tmpl_int, 100.0f, 0.0f).unwrap();
      const NodeId n2 = mg->instantiate(p->library(), tmpl_int, 200.0f, 0.0f).unwrap();
      const NodeId n3 = mg->instantiate(p->library(), tmpl_int, 300.0f, 0.0f).unwrap();
      const NodeId m[] = {n0};
      (void)mg->add_group(Span<const NodeId>(m, 1u), "G").unwrap();
      const u8 ext_data[] = {1u, 2u};
      (void)p->set_extension("host", Span<const u8>(ext_data, sizeof(ext_data)));
      (void)p->set_graph_key(MAIN_GRAPH, "gkey");
      (void)mg->set_node_key(n0, "/leading");
      (void)mg->set_node_key(n1, "trailing/");
      (void)mg->set_node_key(n2, "mid//dle");
      (void)mg->set_node_key(n3, "/");
      (void)p->set_graph_folder(MAIN_GRAPH, "A/B");

      Vec<u8> base;
      p->save(base);
      const LbpSection strs_sec = read_section(Span<const u8>(base.data(), base.size()), 0u);
      const u32 str_count = read_u32_le(base.data() + strs_sec.offset);
      const LbpSection keys_sec = read_section(Span<const u8>(base.data(), base.size()), 7u);
      const LbpSection fldr_sec = read_section(Span<const u8>(base.data(), base.size()), 8u);
      const Vec<u8> valid_fldr =
          make_bytes(Span<const u8>(base.data() + fldr_sec.offset, static_cast<usize>(fldr_sec.size)));
      // Locate the STRS indices of the invalid-folder node keys from KEYS (graph 0 has 5 nodes: call + n0..n3).
      // Graph 0 in KEYS: [0..4): graph_count, [4..8): g0 key, [8..12): node_key_count = 5,
      // [12..16): call(0), [16..20): n0, [20..24): n1, [24..28): n2, [28..32): n3.
      const u32 idx_leading = read_u32_le(base.data() + keys_sec.offset + 16u);
      const u32 idx_trailing = read_u32_le(base.data() + keys_sec.offset + 20u);
      const u32 idx_double = read_u32_le(base.data() + keys_sec.offset + 24u);
      const u32 idx_slash = read_u32_le(base.data() + keys_sec.offset + 28u);

      const auto expect_bad_folders = [&](const Vec<u8> &fbytes, const char *label) -> bool
      {
        const Vec<u8> corrupted = rewrite_section_bytes(base, 8u, Span<const u8>(fbytes.data(), fbytes.size()));
        auto r = Project::load(Span<const u8>(corrupted.data(), corrupted.size()));
        return check(r.is_err() && r.unwrap_err() == LoadError::BadFolders, label);
      };

      // 1. Section shorter than 4 bytes
      {
        const Vec<u8> too_short = {2u, 0u};
        if (!expect_bad_folders(too_short, "short FLDR section -> BadFolders"))
          return false;
      }

      // 2. graph_count != GRPH count (with original size and with matching 4 + 4*graph_count size)
      {
        Vec<u8> f1 = valid_fldr;
        write_u32_le(f1.data(), 1u);
        if (!expect_bad_folders(f1, "graph_count < GRPH count -> BadFolders"))
          return false;

        Vec<u8> f1_sized;
        append_u32(f1_sized, 1u);
        append_u32(f1_sized, 0u);
        if (!expect_bad_folders(f1_sized, "graph_count 1 with 8 bytes -> BadFolders"))
          return false;

        Vec<u8> f3 = valid_fldr;
        write_u32_le(f3.data(), 3u);
        if (!expect_bad_folders(f3, "graph_count > GRPH count -> BadFolders"))
          return false;

        Vec<u8> f3_sized;
        append_u32(f3_sized, 3u);
        append_u32(f3_sized, 0u);
        append_u32(f3_sized, 0u);
        append_u32(f3_sized, 0u);
        if (!expect_bad_folders(f3_sized, "graph_count 3 with 16 bytes -> BadFolders"))
          return false;
      }

      // 3. section size != 4 + 4 * graph_count (truncated and trailing bytes)
      {
        Vec<u8> f_trunc = valid_fldr;
        f_trunc.resize(8u); // only 1 graph entry instead of 2
        if (!expect_bad_folders(f_trunc, "truncated FLDR entries -> BadFolders"))
          return false;

        Vec<u8> f_extra = valid_fldr;
        f_extra.push_back(0u);
        if (!expect_bad_folders(f_extra, "trailing byte in FLDR -> BadFolders"))
          return false;
      }

      // 4. string index out of range
      {
        Vec<u8> f_oob = valid_fldr;
        write_u32_le(f_oob.data() + 4u, str_count);
        if (!expect_bad_folders(f_oob, "folder string index out of range -> BadFolders"))
          return false;
      }

      // 5. folder string rejected by set_graph_folder
      const u32 bad_str_indices[] = {idx_leading, idx_trailing, idx_double, idx_slash};
      const char *const bad_labels[] = {
          "leading '/' in FLDR -> BadFolders",
          "trailing '/' in FLDR -> BadFolders",
          "'//' in FLDR -> BadFolders",
          "'/' in FLDR -> BadFolders",
      };
      for (usize i = 0u; i < 4u; ++i)
      {
        Vec<u8> f_bad = valid_fldr;
        write_u32_le(f_bad.data() + 8u, bad_str_indices[i]);
        if (!expect_bad_folders(f_bad, bad_labels[i]))
          return false;
      }

      // 6. BadKeys checked before BadFolders
      {
        Vec<u8> both_bad = base;
        write_u32_le(both_bad.data() + keys_sec.offset, 99u); // bad KEYS graph_count
        write_u32_le(both_bad.data() + fldr_sec.offset, 99u); // bad FLDR graph_count
        recompute_section_and_dir_hash(both_bad, 7u);
        recompute_section_and_dir_hash(both_bad, 8u);
        auto r = Project::load(Span<const u8>(both_bad.data(), both_bad.size()));
        if (!check(r.is_err() && r.unwrap_err() == LoadError::BadKeys, "KEYS checked before FLDR -> BadKeys"))
          return false;
      }

      return true;
    }

    auto to_text_folder_lines() -> bool
    {
      auto p = make_project_with_function();
      const GraphId g2 = p->add_graph("RootGraph").unwrap();
      const String base_text = p->to_text();

      // Graph 0 has both folder and key -> folder must come BEFORE key.
      if (!check(p->set_graph_folder(MAIN_GRAPH, "Mathlib/Algebra").is_ok(), "set main folder") ||
          !check(p->set_graph_key(MAIN_GRAPH, "g:main"), "set main key") ||
          // Graph 1 (Fn) has folder only (with escape characters), no key.
          !check(p->set_graph_folder(1u, "Helpers\\1\n").is_ok(), "set fn folder") ||
          // Graph 2 (RootGraph) has key only, root folder "".
          !check(p->set_graph_key(g2, "g:root"), "set root graph key"))
        return false;

      const String got = p->to_text();
      if (!check_neq(got, base_text, "to_text changed when folders added"))
        return false;

      const StringView sv = got;
      const StringView expected_main_hdr =
          "  0 \"Main\" main\n"
          "    folder \"Mathlib/Algebra\"\n"
          "    key \"g:main\"\n"
          "    node 0 call \"Fn\" 100 50 FF2E6BD9\n";
      const StringView expected_fn_hdr =
          "  1 \"Fn\" function 0\n"
          "    folder \"Helpers\\\\1\\n\"\n"
          "    node 0 entry \"Fn\" 0 0 FF3C9A2E\n";
      const StringView expected_root_hdr =
          "  2 \"RootGraph\" main\n"
          "    key \"g:root\"\n";

      if (!check(sv.find(expected_main_hdr) != StringView::npos, "main folder before key") ||
          !check(sv.find(expected_fn_hdr) != StringView::npos, "function folder line without key") ||
          !check(sv.find(expected_root_hdr) != StringView::npos, "root graph omits folder line"))
        return false;

      // Clearing folders and keys returns to exact base_text.
      (void)p->set_graph_folder(MAIN_GRAPH, "");
      (void)p->set_graph_key(MAIN_GRAPH, "");
      (void)p->set_graph_folder(1u, "");
      (void)p->set_graph_key(g2, "");
      return check_eq(p->to_text(), base_text, "clearing folders and keys restores base to_text");
    }
  };

  const test::AutoRegister<FoldersBlock> _registered;
} // namespace
