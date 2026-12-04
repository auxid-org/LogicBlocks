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

  struct KeysBlock final : test::Block
  {
    [[nodiscard]] auto get_name() const -> const char * override
    {
      return "lb::keys";
    }

    auto declare_tests() -> void override
    {
      add_test("api_node_and_graph_keys", [this] { return api_node_and_graph_keys(); });
      add_test("survives_remove_undo_redo_and_collapse",
               [this] { return survives_remove_undo_redo_and_collapse(); });
      add_test("save_load_renumbering_and_byte_identical",
               [this] { return save_load_renumbering_and_byte_identical(); });
      add_test("collapsed_members_keys_saved_and_loaded",
               [this] { return collapsed_members_keys_saved_and_loaded(); });
      add_test("omits_keys_section_and_directory_order",
               [this] { return omits_keys_section_and_directory_order(); });
      add_test("error_bad_keys_and_precedence", [this] { return error_bad_keys_and_precedence(); });
      add_test("lazy_load_graph_and_node_keys", [this] { return lazy_load_graph_and_node_keys(); });
      add_test("set_signature_carries_keys", [this] { return set_signature_carries_keys(); });
      add_test("to_text_key_lines", [this] { return to_text_key_lines(); });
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

    auto api_node_and_graph_keys() -> bool
    {
      Project p;
      Graph *mg = p.graph(MAIN_GRAPH);
      const TemplateId tmpl_int = p.library().find("Integer Value");
      const NodeId n0 = mg->instantiate(p.library(), tmpl_int, 0.0f, 0.0f).unwrap();
      const NodeId n1 = mg->instantiate(p.library(), tmpl_int, 200.0f, 0.0f).unwrap();

      // Defaults and invalid ids
      if (!check_eq(mg->node_key(n0), "", "fresh node key empty") ||
          !check_eq(mg->node_key(99u), "", "oob node_key empty") ||
          !check_eq(mg->node_key(INVALID_INDEX), "", "INVALID_INDEX node_key empty") ||
          !check_not(mg->set_node_key(99u, "k"), "oob set_node_key -> false") ||
          !check_not(mg->set_node_key(INVALID_INDEX, "k"), "INVALID_INDEX set_node_key -> false") ||
          !check_eq(p.graph_key(MAIN_GRAPH), "", "fresh graph key empty") ||
          !check_eq(p.graph_key(99u), "", "oob graph_key empty") ||
          !check_eq(p.graph_key(INVALID_GRAPH), "", "INVALID_GRAPH graph_key empty") ||
          !check_not(p.set_graph_key(99u, "g"), "oob set_graph_key -> false") ||
          !check_not(p.set_graph_key(INVALID_GRAPH, "g"), "INVALID_GRAPH set_graph_key -> false"))
        return false;

      // Set, duplicate keys allowed, clear with ""
      if (!check(mg->set_node_key(n0, "decl:foo"), "set n0 key") ||
          !check(mg->set_node_key(n1, "decl:foo"), "duplicate node key allowed") ||
          !check_eq(mg->node_key(n0), "decl:foo", "read n0 key") ||
          !check_eq(mg->node_key(n1), "decl:foo", "read n1 key") ||
          !check(mg->set_node_key(n0, ""), "clear n0 key with empty") ||
          !check_eq(mg->node_key(n0), "", "cleared n0 key empty") ||
          !check(p.set_graph_key(MAIN_GRAPH, "file:main.cpp"), "set graph key") ||
          !check_eq(p.graph_key(MAIN_GRAPH), "file:main.cpp", "read graph key") ||
          !check(p.set_graph_key(MAIN_GRAPH, ""), "clear graph key") ||
          !check_eq(p.graph_key(MAIN_GRAPH), "", "cleared graph key empty"))
        return false;

      // Proxy node rejects key
      const NodeId members[] = {n1};
      const GroupId grp = mg->add_group(Span<const NodeId>(members, 1u), "G").unwrap();
      if (!check(mg->collapse(grp), "collapse grp"))
        return false;
      const NodeId proxy = mg->group_proxy(grp);
      return check_eq(mg->node_key(proxy), "", "proxy node key empty") &&
             check_not(mg->set_node_key(proxy, "proxy_key"), "proxy rejects set_node_key") &&
             check_eq(mg->node_key(proxy), "", "proxy node key stays empty");
    }

    auto survives_remove_undo_redo_and_collapse() -> bool
    {
      TypeRegistry types;
      NodeLibrary lib;
      add_builtin_templates(lib, types);
      Graph g(types);
      History history;
      Editor editor(g, history, lib);

      const TemplateId tmpl_int = lib.find("Integer Value");
      const NodeId n0 = g.instantiate(lib, tmpl_int, 50.0f, 50.0f).unwrap();
      const NodeId n1 = g.instantiate(lib, tmpl_int, 300.0f, 50.0f).unwrap();
      if (!check(g.set_node_key(n0, "key:n0"), "set n0 key") ||
          !check(g.set_node_key(n1, "key:n1"), "set n1 key"))
        return false;

      // Direct remove_node / restore_node
      if (!check(g.remove_node(n0), "remove n0") ||
          !check_eq(g.node_key(n0), "key:n0", "key kept while Removed") ||
          !check(g.restore_node(n0), "restore n0") ||
          !check_eq(g.node_key(n0), "key:n0", "key kept after restore"))
        return false;

      // Remove and undo/redo via Editor/History (setting key is not in History)
      g.scene().select_only(n0);
      if (!check(editor.delete_selection(), "editor delete n0") ||
          !check_eq(history.undo_count(), 1u, "only 1 edit recorded (not key set)") ||
          !check_not(g.is_node_live(n0), "n0 removed") ||
          !check_eq(g.node_key(n0), "key:n0", "key kept after editor delete") ||
          !check(editor.undo(), "undo delete") ||
          !check(g.is_node_live(n0), "n0 live after undo") ||
          !check_eq(g.node_key(n0), "key:n0", "key kept after undo") ||
          !check(editor.redo(), "redo delete") ||
          !check_not(g.is_node_live(n0), "n0 removed after redo") ||
          !check_eq(g.node_key(n0), "key:n0", "key kept after redo") ||
          !check(editor.undo(), "undo delete again"))
        return false;

      // Collapse / expand keeps member keys
      const NodeId members[] = {n0, n1};
      const GroupId grp = g.add_group(Span<const NodeId>(members, 2u), "Grp").unwrap();
      if (!check(g.collapse(grp), "collapse grp") ||
          !check(g.node_state(n0) == RecordState::Collapsed, "n0 collapsed") ||
          !check_eq(g.node_key(n0), "key:n0", "n0 key kept while Collapsed") ||
          !check_eq(g.node_key(n1), "key:n1", "n1 key kept while Collapsed") ||
          !check(g.expand(grp), "expand grp") ||
          !check_eq(g.node_key(n0), "key:n0", "n0 key kept after expand") ||
          !check_eq(g.node_key(n1), "key:n1", "n1 key kept after expand"))
        return false;

      return true;
    }

    auto save_load_renumbering_and_byte_identical() -> bool
    {
      auto orig = make_project_with_function();
      const GraphId g2 = orig->add_graph("EmptyKeys").unwrap(); // graph with no keys (node_key_count == 0)
      (void)g2;

      if (!check(orig->set_graph_key(MAIN_GRAPH, "graph:main"), "set main graph key") ||
          !check(orig->set_graph_key(1u, "graph:fn"), "set fn graph key"))
        return false;

      Graph *mg = orig->graph(MAIN_GRAPH);
      const TemplateId tmpl_int = orig->library().find("Integer Value");
      // Node 0 is the call node from make_project_with_function.
      const NodeId n_rem = mg->instantiate(orig->library(), tmpl_int, 0.0f, 0.0f).unwrap();   // node 1 (will be removed)
      const NodeId n_after = mg->instantiate(orig->library(), tmpl_int, 200.0f, 0.0f).unwrap(); // node 2 -> becomes 1
      const NodeId n_empty = mg->instantiate(orig->library(), tmpl_int, 400.0f, 0.0f).unwrap(); // node 3 -> becomes 2

      if (!check(mg->set_node_key(0u, "call:0"), "set call key") ||
          !check(mg->set_node_key(n_rem, "removed:1"), "set removed key") ||
          !check(mg->set_node_key(n_after, "after:2"), "set after key") ||
          !check(mg->remove_node(n_rem), "remove n_rem"))
        return false;
      (void)n_empty;

      // Also put a key on Fn's Return node (node 1) while leaving Entry (node 0) empty.
      const SymbolId fn = orig->find_function("Fn");
      Graph *fg = orig->graph(1u);
      if (!check(fg->set_node_key(orig->function_return(fn), "fn:ret"), "set fn return key"))
        return false;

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

        if (!check_eq(loaded->graph_key(MAIN_GRAPH), "graph:main", "loaded main graph key") ||
            !check_eq(loaded->graph_key(1u), "graph:fn", "loaded fn graph key") ||
            !check_eq(loaded->graph_key(2u), "", "loaded empty graph key"))
          return false;

        const Graph *lmg = loaded->graph(MAIN_GRAPH);
        if (!check_eq(lmg->node_count(), 3u, "removed node dropped -> 3 live nodes") ||
            !check_eq(lmg->node_key(0u), "call:0", "renumbered node 0 key") ||
            !check_eq(lmg->node_key(1u), "after:2", "node after removed landed at index 1") ||
            !check_eq(lmg->node_key(2u), "", "node 2 key empty"))
          return false;

        const Graph *lfg = loaded->graph(1u);
        if (!check_eq(lfg->node_key(0u), "", "fn entry key empty") ||
            !check_eq(lfg->node_key(1u), "fn:ret", "fn return key preserved"))
          return false;

        const Graph *lg2 = loaded->graph(2u);
        if (!check_eq(lg2->node_count(), 0u, "g2 empty"))
          return false;

        Vec<u8> resaved;
        loaded->save(resaved);
        if (!check_bytes_eq(Span<const u8>(resaved.data(), resaved.size()),
                            Span<const u8>(bytes_orig.data(), bytes_orig.size()), "save->load->save byte-identical") ||
            !check_eq(loaded->to_text(), text_orig, "to_text matches orig"))
          return false;
      }
      return true;
    }

    auto collapsed_members_keys_saved_and_loaded() -> bool
    {
      Project orig;
      Graph *mg = orig.graph(MAIN_GRAPH);
      const TemplateId tmpl_int = orig.library().find("Integer Value");
      const NodeId n0 = mg->instantiate(orig.library(), tmpl_int, 0.0f, 0.0f).unwrap();
      const NodeId n1 = mg->instantiate(orig.library(), tmpl_int, 200.0f, 0.0f).unwrap();
      if (!check(mg->set_node_key(n0, "m0"), "set m0 key") ||
          !check(mg->set_node_key(n1, "m1"), "set m1 key"))
        return false;

      const NodeId members[] = {n0, n1};
      const GroupId grp = mg->add_group(Span<const NodeId>(members, 2u), "G").unwrap();
      if (!check(mg->collapse(grp), "collapse grp"))
        return false;

      Vec<u8> bytes;
      orig.save(bytes);
      const String text_orig = orig.to_text();

      for (int pass = 0; pass < 2; ++pass)
      {
        auto r = Project::load(Span<const u8>(bytes.data(), bytes.size()), pass == 0);
        if (!check(r.is_ok(), "load collapsed group with keys"))
          return false;
        au::memory::Box<Project> loaded = std::move(r).unwrap();
        Graph *lmg = loaded->graph(MAIN_GRAPH);
        if (!check(lmg->is_group_collapsed(0u), "group stays collapsed") ||
            !check_eq(lmg->node_key(0u), "m0", "collapsed member 0 key") ||
            !check_eq(lmg->node_key(1u), "m1", "collapsed member 1 key") ||
            !check_eq(lmg->node_key(lmg->group_proxy(0u)), "", "proxy node has no key"))
          return false;

        Vec<u8> resaved;
        loaded->save(resaved);
        if (!check_bytes_eq(Span<const u8>(resaved.data(), resaved.size()), Span<const u8>(bytes.data(), bytes.size()),
                            "collapsed group keys save->load->save byte-identical") ||
            !check_eq(loaded->to_text(), text_orig, "to_text matches"))
          return false;
      }
      return true;
    }

    auto omits_keys_section_and_directory_order() -> bool
    {
      // 1. Project with no keys writes no KEYS section; key on removed node only also writes no KEYS section.
      {
        auto p = make_project_with_function();
        Graph *mg = p->graph(MAIN_GRAPH);
        const NodeId rem = mg->instantiate(p->library(), p->library().find("Integer Value"), 0.0f, 0.0f).unwrap();
        (void)mg->set_node_key(rem, "only_removed");
        (void)mg->remove_node(rem);

        Vec<u8> bytes;
        p->save(bytes);
        const LbpHeader hdr = read_header(Span<const u8>(bytes.data(), bytes.size()));
        if (!check_eq(hdr.section_count, LBP_REQUIRED_SECTION_COUNT, "no live keys -> 5 sections"))
          return false;
      }

      // 2. Directory order is GRUP, EXTN, KEYS when all present.
      auto p = make_project_with_function();
      Graph *mg = p->graph(MAIN_GRAPH);
      const NodeId n0 = mg->instantiate(p->library(), p->library().find("Integer Value"), 0.0f, 0.0f).unwrap();
      const NodeId m[] = {n0};
      (void)mg->add_group(Span<const NodeId>(m, 1u), "G").unwrap();
      const u8 ext_data[] = {1u, 2u};
      (void)p->set_extension("host", Span<const u8>(ext_data, sizeof(ext_data)));
      (void)p->set_graph_key(MAIN_GRAPH, "gkey");

      Vec<u8> base;
      p->save(base);
      const Span<const u8> span(base.data(), base.size());
      const LbpHeader hdr = read_header(span);
      if (!check_eq(hdr.section_count, 8u, "8 sections (5 + GRUP + EXTN + KEYS)"))
        return false;

      const LbpSection s5 = read_section(span, 5u);
      const LbpSection s6 = read_section(span, 6u);
      const LbpSection s7 = read_section(span, 7u);
      if (!check(fourcc_equals(s5.fourcc, "GRUP"), "section 5 is GRUP") ||
          !check(fourcc_equals(s6.fourcc, "EXTN"), "section 6 is EXTN") ||
          !check(fourcc_equals(s7.fourcc, "KEYS"), "section 7 is KEYS"))
        return false;

      // KEYS before EXTN -> BadDirectory
      {
        Vec<u8> bad = base;
        write_section(bad, 6u, s7);
        write_section(bad, 7u, s6);
        recompute_dir_hash(bad);
        auto r = Project::load(Span<const u8>(bad.data(), bad.size()));
        if (!check(r.is_err() && r.unwrap_err() == LoadError::BadDirectory, "KEYS before EXTN -> BadDirectory"))
          return false;
      }

      // KEYS before GRUP -> BadDirectory
      {
        Vec<u8> bad = base;
        write_section(bad, 5u, s7);
        write_section(bad, 6u, s5);
        write_section(bad, 7u, s6);
        recompute_dir_hash(bad);
        auto r = Project::load(Span<const u8>(bad.data(), bad.size()));
        if (!check(r.is_err() && r.unwrap_err() == LoadError::BadDirectory, "KEYS before GRUP -> BadDirectory"))
          return false;
      }

      // Duplicate KEYS -> BadDirectory
      {
        Vec<u8> bad = base;
        write_section(bad, 6u, s7);
        recompute_dir_hash(bad);
        auto r = Project::load(Span<const u8>(bad.data(), bad.size()));
        if (!check(r.is_err() && r.unwrap_err() == LoadError::BadDirectory, "duplicate KEYS -> BadDirectory"))
          return false;
      }

      return true;
    }

    auto error_bad_keys_and_precedence() -> bool
    {
      // Base with GRUP + EXTN + KEYS (section 5 = GRUP, 6 = EXTN, 7 = KEYS).
      auto p = make_project_with_function();
      Graph *mg = p->graph(MAIN_GRAPH);
      const NodeId n0 = mg->instantiate(p->library(), p->library().find("Integer Value"), 0.0f, 0.0f).unwrap();
      const NodeId m[] = {n0};
      (void)mg->add_group(Span<const NodeId>(m, 1u), "G").unwrap();
      const u8 ext_data[] = {1u, 2u};
      (void)p->set_extension("host", Span<const u8>(ext_data, sizeof(ext_data)));
      (void)p->set_graph_key(MAIN_GRAPH, "gkey");
      (void)mg->set_node_key(0u, "k0");
      (void)mg->set_node_key(n0, "k1");

      Vec<u8> base;
      p->save(base);
      const LbpSection strs_sec = read_section(Span<const u8>(base.data(), base.size()), 0u);
      const u32 str_count = read_u32_le(base.data() + strs_sec.offset);
      const LbpSection keys_sec = read_section(Span<const u8>(base.data(), base.size()), 7u);
      const Vec<u8> valid_keys =
          make_bytes(Span<const u8>(base.data() + keys_sec.offset, static_cast<usize>(keys_sec.size)));
      // valid_keys layout (2 graphs: graph 0 has 2 nodes, graph 1 has 2 nodes):
      // [0..4): graph_count = 2
      // [4..8): g0 key idx, [8..12): g0 node_key_count = 2, [12..16): n0 idx, [16..20): n1 idx
      // [20..24): g1 key idx (0), [24..28): g1 node_key_count = 0

      const auto expect_bad_keys = [&](const Vec<u8> &kbytes, const char *label) -> bool
      {
        const Vec<u8> corrupted = rewrite_section_bytes(base, 7u, Span<const u8>(kbytes.data(), kbytes.size()));
        auto r = Project::load(Span<const u8>(corrupted.data(), corrupted.size()));
        return check(r.is_err() && r.unwrap_err() == LoadError::BadKeys, label);
      };

      // 1. Section shorter than 4 bytes
      {
        const Vec<u8> too_short = {2u, 0u};
        if (!expect_bad_keys(too_short, "short KEYS section -> BadKeys"))
          return false;
      }

      // 2. graph_count != GRPH count
      {
        Vec<u8> k = valid_keys;
        write_u32_le(k.data(), 1u);
        if (!expect_bad_keys(k, "graph_count < GRPH count -> BadKeys"))
          return false;

        Vec<u8> k2 = valid_keys;
        write_u32_le(k2.data(), 3u);
        if (!expect_bad_keys(k2, "graph_count > GRPH count -> BadKeys"))
          return false;
      }

      // 3. Truncated per-graph header (< 8 bytes remaining)
      {
        Vec<u8> k;
        append_u32(k, 2u);
        append_u32(k, 0u); // missing node_key_count
        if (!expect_bad_keys(k, "truncated graph entry -> BadKeys"))
          return false;
      }

      // 4. graph_key string index out of range
      {
        Vec<u8> k = valid_keys;
        write_u32_le(k.data() + 4u, str_count);
        if (!expect_bad_keys(k, "graph_key index out of range -> BadKeys"))
          return false;
      }

      // 5. node_key_count != 0 and != graph's node count
      {
        Vec<u8> k = valid_keys;
        write_u32_le(k.data() + 8u, 1u); // graph 0 has 2 nodes
        if (!expect_bad_keys(k, "node_key_count 1 != 2 -> BadKeys"))
          return false;

        Vec<u8> k_hi = valid_keys;
        write_u32_le(k_hi.data() + 24u, 3u); // graph 1 has 2 nodes
        if (!expect_bad_keys(k_hi, "node_key_count 3 != 2 -> BadKeys"))
          return false;
      }

      // 6. Truncated node key indices (fewer than node_key_count * 4 bytes)
      {
        Vec<u8> k = valid_keys;
        k.resize(16u); // stops halfway through graph 0's node keys
        if (!expect_bad_keys(k, "truncated node key indices -> BadKeys"))
          return false;
      }

      // 7. node key string index out of range
      {
        Vec<u8> k = valid_keys;
        write_u32_le(k.data() + 16u, str_count);
        if (!expect_bad_keys(k, "node key index out of range -> BadKeys"))
          return false;
      }

      // 8. Bytes left over at the end
      {
        Vec<u8> k = valid_keys;
        k.push_back(0u);
        if (!expect_bad_keys(k, "trailing bytes in KEYS -> BadKeys"))
          return false;
      }

      // 9. BadExtensions checked before BadKeys
      {
        Vec<u8> both_bad = base;
        const LbpSection extn_sec = read_section(Span<const u8>(both_bad.data(), both_bad.size()), 6u);
        write_u32_le(both_bad.data() + extn_sec.offset + 4u, 1u); // nonzero EXTN header reserved
        write_u32_le(both_bad.data() + keys_sec.offset, 99u);     // bad KEYS graph_count
        recompute_section_and_dir_hash(both_bad, 6u);
        recompute_section_and_dir_hash(both_bad, 7u);
        auto r = Project::load(Span<const u8>(both_bad.data(), both_bad.size()));
        if (!check(r.is_err() && r.unwrap_err() == LoadError::BadExtensions,
                   "EXTN checked before KEYS -> BadExtensions"))
          return false;
      }

      return true;
    }

    auto lazy_load_graph_and_node_keys() -> bool
    {
      auto orig = make_project_with_function();
      const GraphId g2 = orig->add_graph("Extra").unwrap();
      (void)orig->set_graph_key(MAIN_GRAPH, "k:main");
      (void)orig->set_graph_key(1u, "k:fn");
      (void)orig->set_graph_key(g2, "k:extra");

      const SymbolId fn = orig->find_function("Fn");
      Graph *fg = orig->graph(1u);
      (void)fg->set_node_key(orig->function_entry(fn), "fn:entry");
      (void)fg->set_node_key(orig->function_return(fn), "fn:ret");

      Graph *eg = orig->graph(g2);
      const NodeId en0 = eg->instantiate(orig->library(), orig->library().find("Integer Value"), 0.0f, 0.0f).unwrap();
      (void)eg->set_node_key(en0, "extra:n0");

      Vec<u8> bytes;
      orig->save(bytes);

      auto r = Project::load(Span<const u8>(bytes.data(), bytes.size()), true);
      if (!check(r.is_ok(), "lazy load ok"))
        return false;
      au::memory::Box<Project> loaded = std::move(r).unwrap();

      // Before decoding: graph 1 and graph 2 are still lazy, yet graph_key() works!
      if (!check(loaded->is_graph_loaded(MAIN_GRAPH), "main graph loaded eagerly") ||
          !check_not(loaded->is_graph_loaded(1u), "fn graph starts lazy") ||
          !check_not(loaded->is_graph_loaded(g2), "extra graph starts lazy") ||
          !check_eq(loaded->graph_key(MAIN_GRAPH), "k:main", "main graph key readable") ||
          !check_eq(loaded->graph_key(1u), "k:fn", "fn graph key readable before decode") ||
          !check_eq(loaded->graph_key(g2), "k:extra", "extra graph key readable before decode") ||
          !check_not(loaded->is_graph_loaded(1u), "graph_key did not decode fn graph") ||
          !check_not(loaded->is_graph_loaded(g2), "graph_key did not decode extra graph"))
        return false;

      // Modify a lazy graph's key before decoding, then decode and check node keys + graph key.
      if (!check(loaded->set_graph_key(g2, "k:extra2"), "set_graph_key on lazy graph") ||
          !check_not(loaded->is_graph_loaded(g2), "set_graph_key did not decode extra graph"))
        return false;

      const Graph *lfg = loaded->graph(1u);
      const Graph *leg = loaded->graph(g2);
      return check(loaded->is_graph_loaded(1u) && loaded->is_graph_loaded(g2), "graphs decoded on access") &&
             check_eq(lfg->node_key(0u), "fn:entry", "lazy fn entry key applied") &&
             check_eq(lfg->node_key(1u), "fn:ret", "lazy fn return key applied") &&
             check_eq(leg->node_key(0u), "extra:n0", "lazy extra node key applied") &&
             check_eq(loaded->graph_key(g2), "k:extra2", "updated graph key kept after decode");
    }

    auto set_signature_carries_keys() -> bool
    {
      Project p;
      const PinTypeId t_int = p.types().find("integer");
      Signature sig;
      sig.inputs.push_back({"a", t_int});
      sig.outputs.push_back({"b", t_int});
      const SymbolId fn = p.add_function("Work", sig).unwrap();
      const GraphId fg_id = p.function_graph(fn);
      const NodeId old_entry = p.function_entry(fn);
      const NodeId old_ret = p.function_return(fn);
      const NodeId old_call = p.add_call(MAIN_GRAPH, fn, 100.0f, 100.0f).unwrap();

      Graph *mg = p.graph(MAIN_GRAPH);
      Graph *fg = p.graph(fg_id);
      if (!check(fg->set_node_key(old_entry, "key:entry"), "set entry key") ||
          !check(fg->set_node_key(old_ret, "key:ret"), "set ret key") ||
          !check(mg->set_node_key(old_call, "key:call"), "set call key"))
        return false;

      Signature new_sig;
      new_sig.inputs.push_back({"a", t_int});
      new_sig.inputs.push_back({"c", t_int});
      new_sig.outputs.push_back({"b", t_int});

      auto res = p.set_signature(fn, new_sig);
      if (!check(res.is_ok(), "set_signature succeeds"))
        return false;

      const NodeId new_entry = p.function_entry(fn);
      const NodeId new_ret = p.function_return(fn);
      const Vec<CallSite> usages = p.find_usages(fn);
      if (!check_neq(new_entry, old_entry, "entry replaced") ||
          !check_neq(new_ret, old_ret, "ret replaced") ||
          !check_eq(static_cast<u32>(usages.size()), 1u, "1 live call site"))
        return false;
      const NodeId new_call = usages[0].node;

      return check_neq(new_call, old_call, "call replaced") &&
             check_eq(fg->node_key(new_entry), "key:entry", "replacement entry got key") &&
             check_eq(fg->node_key(new_ret), "key:ret", "replacement ret got key") &&
             check_eq(mg->node_key(new_call), "key:call", "replacement call got key");
    }

    auto to_text_key_lines() -> bool
    {
      auto p = make_project_with_function();
      Graph *mg = p->graph(MAIN_GRAPH);
      const NodeId n_val = mg->instantiate(p->library(), p->library().find("Integer Value"), 10.0f, 20.0f).unwrap();
      const String base_text = p->to_text();

      (void)p->set_graph_key(MAIN_GRAPH, "g\"m\n");
      (void)p->set_graph_key(1u, "g:fn");
      (void)mg->set_node_key(0u, "call:k");  // has symbol, no value
      (void)mg->set_node_key(n_val, "val:k"); // has template and value

      const String got = p->to_text();
      if (!check_neq(got, base_text, "to_text changed when keys added"))
        return false;

      const StringView sv = got;
      const StringView expected_main_hdr =
          "  0 \"Main\" main\n"
          "    key \"g\\\"m\\n\"\n"
          "    node 0 call \"Fn\" 100 50 FF5A73E8\n"
          "      symbol 0\n"
          "      key \"call:k\"\n";
      const StringView expected_val_sub =
          "      template \"Integer Value\"\n"
          "      key \"val:k\"\n"
          "      value integer ";
      const StringView expected_fn_hdr =
          "  1 \"Fn\" function 0\n"
          "    key \"g:fn\"\n"
          "    node 0 entry \"Fn\" 0 0 FF8AC359\n";

      if (!check(sv.find(expected_main_hdr) != StringView::npos, "main graph key & call node key order") ||
          !check(sv.find(expected_val_sub) != StringView::npos, "value node key between template and value") ||
          !check(sv.find(expected_fn_hdr) != StringView::npos, "function graph key line"))
        return false;

      // Clearing keys returns to_text() back to base_text.
      (void)mg->set_node_key(0u, "");
      (void)mg->set_node_key(n_val, "");
      (void)p->set_graph_key(MAIN_GRAPH, "");
      (void)p->set_graph_key(1u, "");
      return check_eq(p->to_text(), base_text, "clearing keys restores exact base to_text");
    }
  };

  const test::AutoRegister<KeysBlock> _registered;
} // namespace
