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

  auto write_u64_le(u8 *p, u64 v) noexcept -> void
  {
    AU_UNSAFE std::memcpy(p, &v, sizeof(v));
  }

  auto read_u32_le(const u8 *p) noexcept -> u32
  {
    u32 v = 0u;
    AU_UNSAFE std::memcpy(&v, p, sizeof(v));
    return v;
  }

  auto read_u64_le(const u8 *p) noexcept -> u64
  {
    u64 v = 0u;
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

  auto append_u64(Vec<u8> &out, u64 v) -> void
  {
    append_bytes(out, &v, sizeof(v));
  }

  // Rebuilds an .lbp file from `base` with extra sections inserted or replaced, recomputing
  // offsets, section hashes, directory hash, and file_size.
  struct SectionBlob
  {
    char fourcc[4];
    Vec<u8> data;
  };

  auto rebuild_with_sections(const Vec<u8> &base, Span<const SectionBlob> extra_sections) -> Vec<u8>
  {
    const LbpHeader old_hdr = read_header(Span<const u8>(base.data(), base.size()));
    const u32 total_count = old_hdr.section_count + static_cast<u32>(extra_sections.size());
    const usize new_dir_bytes = static_cast<usize>(total_count) * sizeof(LbpSection);
    usize cursor = (sizeof(LbpHeader) + new_dir_bytes + 7u) & ~usize(7u);

    Vec<SectionBlob> all;
    all.reserve(total_count);
    for (u32 i = 0u; i < old_hdr.section_count; ++i)
    {
      const LbpSection sec = read_section(Span<const u8>(base.data(), base.size()), i);
      SectionBlob blob{};
      AU_UNSAFE std::memcpy(blob.fourcc, sec.fourcc, 4u);
      blob.data.resize(static_cast<usize>(sec.size));
      if (sec.size > 0u)
        AU_UNSAFE std::memcpy(blob.data.data(), base.data() + sec.offset, static_cast<usize>(sec.size));
      all.push_back(std::move(blob));
    }
    for (const SectionBlob &extra : extra_sections)
    {
      SectionBlob blob{};
      AU_UNSAFE std::memcpy(blob.fourcc, extra.fourcc, 4u);
      blob.data = extra.data;
      all.push_back(std::move(blob));
    }

    Vec<LbpSection> dir(total_count);
    for (u32 i = 0u; i < total_count; ++i)
    {
      AU_UNSAFE std::memcpy(dir[i].fourcc, all[i].fourcc, 4u);
      dir[i].reserved = 0u;
      dir[i].offset = static_cast<u64>(cursor);
      dir[i].size = static_cast<u64>(all[i].data.size());
      dir[i].hash = lbp_hash(Span<const u8>(all[i].data.data(), all[i].data.size()));
      cursor = (cursor + all[i].data.size() + 7u) & ~usize(7u);
    }

    Vec<u8> out(cursor, 0u);
    for (u32 i = 0u; i < total_count; ++i)
    {
      if (!all[i].data.empty())
        AU_UNSAFE std::memcpy(out.data() + dir[i].offset, all[i].data.data(), all[i].data.size());
    }
    AU_UNSAFE std::memcpy(out.data() + sizeof(LbpHeader), dir.data(), new_dir_bytes);

    LbpHeader hdr = old_hdr;
    hdr.section_count = total_count;
    hdr.file_size = static_cast<u64>(out.size());
    write_header(out, hdr);
    recompute_dir_hash(out);
    return out;
  }

  // Replaces section `sec_idx`'s payload with `new_data`, updating that section's size/hash,
  // directory hash, and file_size (rebuilding subsequent sections if any).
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

  auto make_bytes(Span<const u8> init) -> Vec<u8>
  {
    Vec<u8> out;
    out.resize(init.size());
    if (!init.empty())
      AU_UNSAFE std::memcpy(out.data(), init.data(), init.size());
    return out;
  }

  auto hex64(u64 v) -> String
  {
    char buf[24];
    const int n = std::snprintf(buf, sizeof(buf), "%016llX", static_cast<unsigned long long>(v));
    if (n <= 0)
      return String();
    return String(buf, static_cast<usize>(n));
  }

  struct ExtensionBlock final : test::Block
  {
    [[nodiscard]] auto get_name() const -> const char * override
    {
      return "lb::extension";
    }

    auto declare_tests() -> void override
    {
      add_test("api_basics", [this] { return api_basics(); });
      add_test("to_text_extensions", [this] { return to_text_extensions(); });
      add_test("round_trip_lazy_and_eager", [this] { return round_trip_lazy_and_eager(); });
      add_test("payload_sizes_and_zero_padding", [this] { return payload_sizes_and_zero_padding(); });
      add_test("grup_and_extn_order_and_round_trip", [this] { return grup_and_extn_order_and_round_trip(); });
      add_test("version_minor_and_omits_empty_extn", [this] { return version_minor_and_omits_empty_extn(); });
      add_test("loads_version_1_0_files", [this] { return loads_version_1_0_files(); });
      add_test("unknown_optional_sections", [this] { return unknown_optional_sections(); });
      add_test("error_bad_directory_optional_rules", [this] { return error_bad_directory_optional_rules(); });
      add_test("error_bad_extensions", [this] { return error_bad_extensions(); });
      add_test("bad_groups_checked_before_bad_extensions",
               [this] { return bad_groups_checked_before_bad_extensions(); });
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

    auto api_basics() -> bool
    {
      Project p;
      if (!check(p.extension_owners().empty(), "fresh project has no extension owners") ||
          !check(p.find_extension("missing") == nullptr, "find_extension missing -> nullptr") ||
          !check(p.find_extension("") == nullptr, "find_extension empty -> nullptr") ||
          !check_not(p.remove_extension("missing"), "remove_extension missing -> false") ||
          !check_not(p.remove_extension(""), "remove_extension empty -> false"))
        return false;

      const u8 dummy[] = {1u, 2u, 3u};
      auto r_empty_name = p.set_extension("", Span<const u8>(dummy, sizeof(dummy)));
      if (!check(r_empty_name.is_err() && r_empty_name.unwrap_err() == ProjectError::EmptyName,
                 "empty owner -> EmptyName"))
        return false;

      // Insert out of order, including high-byte (>= 0x80) and uppercase/lowercase to test byte-wise sort.
      const u8 b_bytes[] = {10u, 20u};
      const u8 a_bytes[] = {30u};
      const u8 hi_bytes[] = {40u};
      if (!check(p.set_extension("zeta", Span<const u8>(b_bytes, sizeof(b_bytes))).is_ok(), "set zeta") ||
          !check(p.set_extension("Alpha", Span<const u8>(a_bytes, sizeof(a_bytes))).is_ok(), "set Alpha") ||
          !check(p.set_extension("empty", Span<const u8>{}).is_ok(), "set empty payload") ||
          !check(p.set_extension("\x80hi", Span<const u8>(hi_bytes, sizeof(hi_bytes))).is_ok(), "set 0x80hi"))
        return false;

      const Vec<String> owners = p.extension_owners();
      if (!check_eq(static_cast<u32>(owners.size()), 4u, "4 owners") ||
          !check_eq(owners[0], "Alpha", "owner 0 Alpha") ||
          !check_eq(owners[1], "empty", "owner 1 empty") ||
          !check_eq(owners[2], "zeta", "owner 2 zeta") ||
          !check_eq(owners[3], "\x80hi", "owner 3 0x80hi"))
        return false;

      const Vec<u8> *found_empty = p.find_extension("empty");
      const Vec<u8> *found_zeta = p.find_extension("zeta");
      if (!check(found_empty != nullptr && found_empty->empty(), "empty payload allowed and found") ||
          !check(found_zeta != nullptr, "zeta found") ||
          !check_bytes_eq(Span<const u8>(found_zeta->data(), found_zeta->size()),
                          Span<const u8>(b_bytes, sizeof(b_bytes)), "zeta bytes match"))
        return false;

      // Replace existing
      const u8 zeta_new[] = {99u, 98u, 97u};
      if (!check(p.set_extension("zeta", Span<const u8>(zeta_new, sizeof(zeta_new))).is_ok(), "replace zeta"))
        return false;
      found_zeta = p.find_extension("zeta");
      if (!check(found_zeta != nullptr, "replaced zeta found") ||
          !check_bytes_eq(Span<const u8>(found_zeta->data(), found_zeta->size()),
                          Span<const u8>(zeta_new, sizeof(zeta_new)), "replaced zeta bytes match") ||
          !check_eq(static_cast<u32>(p.extension_owners().size()), 4u, "replace keeps owner count"))
        return false;

      // Remove
      if (!check(p.remove_extension("empty"), "remove empty -> true") ||
          !check_not(p.remove_extension("empty"), "remove empty twice -> false") ||
          !check(p.find_extension("empty") == nullptr, "removed empty -> nullptr"))
        return false;

      const Vec<String> owners_after = p.extension_owners();
      return check_eq(static_cast<u32>(owners_after.size()), 3u, "3 owners after remove") &&
             check_eq(owners_after[0], "Alpha", "after 0 Alpha") &&
             check_eq(owners_after[1], "zeta", "after 1 zeta") &&
             check_eq(owners_after[2], "\x80hi", "after 2 0x80hi");
    }

    auto to_text_extensions() -> bool
    {
      Project p;
      const String base_text = p.to_text();

      const u8 payload1[] = {1u, 2u, 3u, 4u};
      const u64 h1 = lbp_hash(Span<const u8>(payload1, sizeof(payload1)));
      const u64 h0 = lbp_hash(Span<const u8>{});

      if (!check(p.set_extension("z\"o\n", Span<const u8>(payload1, sizeof(payload1))).is_ok(), "set escaped owner") ||
          !check(p.set_extension("a", Span<const u8>{}).is_ok(), "set empty owner"))
        return false;

      String expected = base_text;
      expected.append("extensions 2\n  \"a\" 0 ");
      expected.append(hex64(h0));
      expected.append("\n  \"z\\\"o\\n\" 4 ");
      expected.append(hex64(h1));
      expected.append("\n");

      if (!check_eq(p.to_text(), expected, "to_text with extensions"))
        return false;

      (void)p.remove_extension("a");
      (void)p.remove_extension("z\"o\n");
      return check_eq(p.to_text(), base_text, "to_text omits extensions again when all removed");
    }

    auto round_trip_lazy_and_eager() -> bool
    {
      auto orig = make_project_with_function();
      const u8 d1[] = {0x11u, 0x22u, 0x33u};
      const u8 d2[] = {0x44u, 0x55u, 0x66u, 0x77u, 0x88u};
      // Insert in reverse order to check sorted output on reload.
      if (!check(orig->set_extension("z.host", Span<const u8>(d2, sizeof(d2))).is_ok(), "set z.host") ||
          !check(orig->set_extension("a.host", Span<const u8>(d1, sizeof(d1))).is_ok(), "set a.host") ||
          !check(orig->set_extension("m.empty", Span<const u8>{}).is_ok(), "set m.empty"))
        return false;

      Vec<u8> bytes_orig;
      orig->save(bytes_orig);
      const String text_orig = orig->to_text();

      for (int pass = 0; pass < 2; ++pass)
      {
        const bool lazy = (pass == 0);
        auto r = Project::load(Span<const u8>(bytes_orig.data(), bytes_orig.size()), lazy);
        if (!check(r.is_ok(), lazy ? "lazy load succeeds" : "eager load succeeds"))
          return false;
        au::memory::Box<Project> loaded = std::move(r).unwrap();

        if (lazy && !check_not(loaded->is_graph_loaded(1u), "function graph stays lazy"))
          return false;

        // Extensions are loaded eagerly even with lazy = true.
        const Vec<String> owners = loaded->extension_owners();
        if (!check_eq(static_cast<u32>(owners.size()), 3u, "3 owners") ||
            !check_eq(owners[0], "a.host", "owner 0") ||
            !check_eq(owners[1], "m.empty", "owner 1") ||
            !check_eq(owners[2], "z.host", "owner 2"))
          return false;

        const Vec<u8> *fa = loaded->find_extension("a.host");
        const Vec<u8> *fm = loaded->find_extension("m.empty");
        const Vec<u8> *fz = loaded->find_extension("z.host");
        if (!check(fa != nullptr && fm != nullptr && fz != nullptr, "all 3 extensions found") ||
            !check_bytes_eq(Span<const u8>(fa->data(), fa->size()), Span<const u8>(d1, sizeof(d1)), "a.host bytes") ||
            !check(fm->empty(), "m.empty empty") ||
            !check_bytes_eq(Span<const u8>(fz->data(), fz->size()), Span<const u8>(d2, sizeof(d2)), "z.host bytes"))
          return false;

        if (lazy && !check_not(loaded->is_graph_loaded(1u), "extension queries do not force lazy graph decode"))
          return false;

        Vec<u8> bytes_resaved;
        loaded->save(bytes_resaved);
        if (!check_bytes_eq(Span<const u8>(bytes_resaved.data(), bytes_resaved.size()),
                            Span<const u8>(bytes_orig.data(), bytes_orig.size()), "save->load->save byte-identical") ||
            !check_eq(loaded->to_text(), text_orig, "to_text matches orig"))
          return false;
      }

      return true;
    }

    auto payload_sizes_and_zero_padding() -> bool
    {
      Project orig;
      const u32 sizes[] = {0u, 1u, 7u, 8u, 9u, 1000u};
      const char *names[] = {"s0", "s1", "s2", "s3", "s4", "s5"};
      Vec<Vec<u8>> expected_payloads(6);

      for (usize i = 0u; i < 6u; ++i)
      {
        expected_payloads[i].resize(sizes[i]);
        for (u32 j = 0u; j < sizes[i]; ++j)
          expected_payloads[i][j] = static_cast<u8>((i * 37u + j * 13u + 1u) & 0xFFu);
        if (!check(orig.set_extension(names[i],
                                      Span<const u8>(expected_payloads[i].data(), expected_payloads[i].size()))
                       .is_ok(),
                   "set payload"))
          return false;
      }

      Vec<u8> bytes;
      orig.save(bytes);
      const Span<const u8> span(bytes.data(), bytes.size());
      const LbpHeader hdr = read_header(span);
      if (!check_eq(hdr.section_count, 6u, "6 sections with EXTN"))
        return false;
      const LbpSection extn_sec = read_section(span, 5u);
      if (!check(fourcc_equals(extn_sec.fourcc, "EXTN"), "section 5 is EXTN"))
        return false;

      // Verify exact layout inside EXTN: 8-byte header + 6*16-byte entry table = 104 bytes,
      // then payloads at 8-aligned offsets with zero padding between payloads, and section size
      // ending right at the end of payload 5 (no trailing padding inside extn_sec.size).
      const Span<const u8> extn_data(bytes.data() + extn_sec.offset, static_cast<usize>(extn_sec.size));
      const u32 count = read_u32_le(extn_data.data());
      const u32 reserved = read_u32_le(extn_data.data() + 4u);
      if (!check_eq(count, 6u, "EXTN count == 6") || !check_eq(reserved, 0u, "EXTN reserved == 0"))
        return false;

      usize pos = 8u + 6u * 16u;
      for (usize i = 0u; i < 6u; ++i)
      {
        if (i > 0u)
        {
          const usize aligned = (pos + 7u) & ~usize(7u);
          for (usize p = pos; p < aligned; ++p)
          {
            if (!check_eq(extn_data[p], static_cast<u8>(0u), "padding byte between payloads is 0"))
              return false;
          }
          pos = aligned;
        }
        if (!check_eq(pos & 7u, usize(0u), "payload starts 8-aligned"))
          return false;
        const u64 rec_size = read_u64_le(extn_data.data() + 8u + i * 16u + 8u);
        if (!check_eq(static_cast<u32>(rec_size), sizes[i], "entry size matches"))
          return false;
        pos += sizes[i];
      }
      if (!check_eq(static_cast<u64>(pos), extn_sec.size, "EXTN size ends at end of last payload"))
        return false;

      for (int pass = 0; pass < 2; ++pass)
      {
        auto r = Project::load(span, pass == 0);
        if (!check(r.is_ok(), "load payload sizes"))
          return false;
        const au::memory::Box<Project> loaded = std::move(r).unwrap();
        for (usize i = 0u; i < 6u; ++i)
        {
          const Vec<u8> *got = loaded->find_extension(names[i]);
          if (!check(got != nullptr, "payload found") ||
              !check_bytes_eq(Span<const u8>(got->data(), got->size()),
                              Span<const u8>(expected_payloads[i].data(), expected_payloads[i].size()),
                              "payload bytes round-trip"))
            return false;
        }
      }
      return true;
    }

    auto grup_and_extn_order_and_round_trip() -> bool
    {
      auto orig = make_project_with_function();
      Graph *mg = orig->graph(MAIN_GRAPH);
      const TemplateId tmpl_int = orig->library().find("Integer Value");
      const NodeId n0 = mg->instantiate(orig->library(), tmpl_int, 0.0f, 0.0f).unwrap();
      const NodeId n1 = mg->instantiate(orig->library(), tmpl_int, 200.0f, 0.0f).unwrap();
      const NodeId members[] = {n0, n1};
      const GroupId grp = mg->add_group(Span<const NodeId>(members, 2u), "MyGroup").unwrap();
      if (!check(mg->collapse(grp), "collapse MyGroup"))
        return false;

      const u8 ext_bytes[] = {7u, 8u, 9u};
      if (!check(orig->set_extension("host.data", Span<const u8>(ext_bytes, sizeof(ext_bytes))).is_ok(), "set ext"))
        return false;

      Vec<u8> bytes_orig;
      orig->save(bytes_orig);
      const String text_orig = orig->to_text();
      const Span<const u8> span(bytes_orig.data(), bytes_orig.size());
      const LbpHeader hdr = read_header(span);
      if (!check_eq(hdr.section_count, 7u, "7 sections (5 + GRUP + EXTN)"))
        return false;

      const LbpSection s5 = read_section(span, 5u);
      const LbpSection s6 = read_section(span, 6u);
      if (!check(fourcc_equals(s5.fourcc, "GRUP"), "section 5 is GRUP") ||
          !check(fourcc_equals(s6.fourcc, "EXTN"), "section 6 is EXTN"))
        return false;

      for (int pass = 0; pass < 2; ++pass)
      {
        auto r = Project::load(span, pass == 0);
        if (!check(r.is_ok(), "load GRUP + EXTN"))
          return false;
        au::memory::Box<Project> loaded = std::move(r).unwrap();
        const Graph *lmg = loaded->graph(MAIN_GRAPH);
        const Vec<u8> *got = loaded->find_extension("host.data");
        if (!check(lmg != nullptr && lmg->group_count() == 1u && lmg->is_group_collapsed(0u), "group preserved") ||
            !check(got != nullptr, "ext preserved") ||
            !check_bytes_eq(Span<const u8>(got->data(), got->size()), Span<const u8>(ext_bytes, sizeof(ext_bytes)),
                            "ext bytes match") ||
            !check_eq(loaded->to_text(), text_orig, "to_text matches"))
          return false;

        Vec<u8> resaved;
        loaded->save(resaved);
        if (!check_bytes_eq(Span<const u8>(resaved.data(), resaved.size()), span, "resaved bytes identical"))
          return false;
      }
      return true;
    }

    auto version_minor_and_omits_empty_extn() -> bool
    {
      auto p = make_project_with_function();
      Vec<u8> bytes_no_ext;
      p->save(bytes_no_ext);
      const LbpHeader hdr0 = read_header(Span<const u8>(bytes_no_ext.data(), bytes_no_ext.size()));
      if (!check_eq(hdr0.version_minor, static_cast<u16>(1u), "version_minor == 1 without EXTN") ||
          !check_eq(hdr0.section_count, LBP_REQUIRED_SECTION_COUNT, "no EXTN -> 5 sections"))
        return false;

      const u8 payload[] = {1u};
      (void)p->set_extension("host", Span<const u8>(payload, sizeof(payload)));
      Vec<u8> bytes_with_ext;
      p->save(bytes_with_ext);
      const LbpHeader hdr1 = read_header(Span<const u8>(bytes_with_ext.data(), bytes_with_ext.size()));
      if (!check_eq(hdr1.version_minor, static_cast<u16>(1u), "version_minor == 1 with EXTN") ||
          !check_eq(hdr1.section_count, 6u, "with EXTN -> 6 sections"))
        return false;

      (void)p->remove_extension("host");
      Vec<u8> bytes_removed;
      p->save(bytes_removed);
      const LbpHeader hdr2 = read_header(Span<const u8>(bytes_removed.data(), bytes_removed.size()));
      return check_eq(hdr2.section_count, LBP_REQUIRED_SECTION_COUNT, "removed all EXTN -> 5 sections");
    }

    auto loads_version_1_0_files() -> bool
    {
      // Without GRUP (5 sections), patched to minor 0, nothing else changed.
      {
        auto p = make_project_with_function();
        const String orig_text = p->to_text();
        Vec<u8> bytes;
        p->save(bytes);
        LbpHeader hdr = read_header(Span<const u8>(bytes.data(), bytes.size()));
        hdr.version_minor = 0u;
        write_header(bytes, hdr);

        auto r = Project::load(Span<const u8>(bytes.data(), bytes.size()));
        if (!check(r.is_ok(), "1.0 file (5 sections) loads") ||
            !check_eq(r.unwrap()->to_text(), orig_text, "1.0 file (5 sections) to_text matches"))
          return false;
      }

      // With GRUP (6 sections), patched to minor 0, nothing else changed.
      {
        auto p = make_project_with_function();
        Graph *mg = p->graph(MAIN_GRAPH);
        const NodeId n0 = mg->instantiate(p->library(), p->library().find("Integer Value"), 0.0f, 0.0f).unwrap();
        const NodeId m[] = {n0};
        (void)mg->add_group(Span<const NodeId>(m, 1u), "G").unwrap();
        const String orig_text = p->to_text();

        Vec<u8> bytes;
        p->save(bytes);
        LbpHeader hdr = read_header(Span<const u8>(bytes.data(), bytes.size()));
        hdr.version_minor = 0u;
        write_header(bytes, hdr);

        auto r = Project::load(Span<const u8>(bytes.data(), bytes.size()));
        if (!check(r.is_ok(), "1.0 file (6 sections with GRUP) loads") ||
            !check_eq(r.unwrap()->to_text(), orig_text, "1.0 file (6 sections) to_text matches"))
          return false;
      }
      return true;
    }

    auto unknown_optional_sections() -> bool
    {
      // 1. Append "ZZZZ" after GBLK.
      {
        auto p = make_project_with_function();
        const String orig_text = p->to_text();
        Vec<u8> base;
        p->save(base);

        SectionBlob zzzz{{'Z', 'Z', 'Z', 'Z'}, {1u, 2u, 3u, 4u, 5u}};
        const Vec<u8> with_z = rebuild_with_sections(base, Span<const SectionBlob>(&zzzz, 1u));
        auto r = Project::load(Span<const u8>(with_z.data(), with_z.size()));
        if (!check(r.is_ok(), "unknown section ZZZZ loads"))
          return false;
        const au::memory::Box<Project> loaded = std::move(r).unwrap();
        if (!check_eq(loaded->to_text(), orig_text, "unknown section does not change to_text"))
          return false;

        // Corrupt a byte in ZZZZ -> BadHash (unknown sections are still hash-checked).
        Vec<u8> bad_hash = with_z;
        const LbpSection zsec = read_section(Span<const u8>(bad_hash.data(), bad_hash.size()), 5u);
        bad_hash[static_cast<usize>(zsec.offset)] ^= 0xFFu;
        auto rh = Project::load(Span<const u8>(bad_hash.data(), bad_hash.size()));
        if (!check(rh.is_err() && rh.unwrap_err() == LoadError::BadHash, "unknown section bad hash -> BadHash"))
          return false;

        // Out-of-bounds unknown section -> BadDirectory.
        Vec<u8> bad_bounds = with_z;
        LbpSection bsec = read_section(Span<const u8>(bad_bounds.data(), bad_bounds.size()), 5u);
        bsec.size = static_cast<u64>(bad_bounds.size()) + 1u;
        write_section(bad_bounds, 5u, bsec);
        recompute_dir_hash(bad_bounds);
        auto rb = Project::load(Span<const u8>(bad_bounds.data(), bad_bounds.size()));
        if (!check(rb.is_err() && rb.unwrap_err() == LoadError::BadDirectory,
                   "unknown section out of bounds -> BadDirectory"))
          return false;
      }

      // 2. Unknown section between GRUP and EXTN: [5]=GRUP, [6]=ZZZZ, [7]=EXTN.
      {
        auto p = make_project_with_function();
        Graph *mg = p->graph(MAIN_GRAPH);
        const NodeId n0 = mg->instantiate(p->library(), p->library().find("Integer Value"), 0.0f, 0.0f).unwrap();
        const NodeId m[] = {n0};
        (void)mg->add_group(Span<const NodeId>(m, 1u), "G").unwrap();
        const u8 ext_data[] = {9u, 8u, 7u};
        (void)p->set_extension("ext", Span<const u8>(ext_data, sizeof(ext_data)));
        const String orig_text = p->to_text();

        Vec<u8> base;
        p->save(base); // sections: 0..4 req, 5 GRUP, 6 EXTN
        SectionBlob zzzz{{'Z', 'Z', 'Z', 'Z'}, {0xAAu, 0xBBu}};
        Vec<u8> with_z = rebuild_with_sections(base, Span<const SectionBlob>(&zzzz, 1u));
        // Swap directory entries 6 (EXTN) and 7 (ZZZZ) -> GRUP, ZZZZ, EXTN
        const LbpSection s6 = read_section(Span<const u8>(with_z.data(), with_z.size()), 6u);
        const LbpSection s7 = read_section(Span<const u8>(with_z.data(), with_z.size()), 7u);
        write_section(with_z, 6u, s7);
        write_section(with_z, 7u, s6);
        recompute_dir_hash(with_z);

        auto r = Project::load(Span<const u8>(with_z.data(), with_z.size()));
        if (!check(r.is_ok(), "GRUP, ZZZZ, EXTN loads"))
          return false;
        const au::memory::Box<Project> loaded = std::move(r).unwrap();
        const Vec<u8> *got = loaded->find_extension("ext");
        if (!check(got != nullptr, "ext loaded after ZZZZ") ||
            !check_bytes_eq(Span<const u8>(got->data(), got->size()), Span<const u8>(ext_data, sizeof(ext_data)),
                            "ext bytes match") ||
            !check_eq(loaded->to_text(), orig_text, "GRUP+ZZZZ+EXTN to_text matches"))
          return false;
      }

      // 3. Up to LBP_MAX_SECTION_COUNT (16) sections load cleanly.
      {
        auto p = make_project_with_function();
        Vec<u8> base;
        p->save(base);
        Vec<SectionBlob> extras;
        for (u32 i = 0u; i < 11u; ++i)
        {
          SectionBlob b{};
          b.fourcc[0] = 'U';
          b.fourcc[1] = 'N';
          b.fourcc[2] = static_cast<char>('0' + (i / 10u));
          b.fourcc[3] = static_cast<char>('0' + (i % 10u));
          b.data = {static_cast<u8>(i)};
          extras.push_back(std::move(b));
        }
        const Vec<u8> max16 = rebuild_with_sections(base, Span<const SectionBlob>(extras.data(), extras.size()));
        auto r = Project::load(Span<const u8>(max16.data(), max16.size()));
        if (!check(r.is_ok(), "section_count 16 loads"))
          return false;
      }

      return true;
    }

    auto error_bad_directory_optional_rules() -> bool
    {
      // Base with GRUP + EXTN (7 sections)
      auto p = make_project_with_function();
      Graph *mg = p->graph(MAIN_GRAPH);
      const NodeId n0 = mg->instantiate(p->library(), p->library().find("Integer Value"), 0.0f, 0.0f).unwrap();
      const NodeId m[] = {n0};
      (void)mg->add_group(Span<const NodeId>(m, 1u), "G").unwrap();
      const u8 ext_data[] = {1u, 2u};
      (void)p->set_extension("host", Span<const u8>(ext_data, sizeof(ext_data)));
      Vec<u8> base_ge;
      p->save(base_ge);

      // 1. EXTN before GRUP
      {
        Vec<u8> bytes = base_ge;
        const LbpSection s5 = read_section(Span<const u8>(bytes.data(), bytes.size()), 5u);
        const LbpSection s6 = read_section(Span<const u8>(bytes.data(), bytes.size()), 6u);
        write_section(bytes, 5u, s6);
        write_section(bytes, 6u, s5);
        recompute_dir_hash(bytes);
        auto r = Project::load(Span<const u8>(bytes.data(), bytes.size()));
        if (!check(r.is_err() && r.unwrap_err() == LoadError::BadDirectory, "EXTN before GRUP -> BadDirectory"))
          return false;
      }

      // 2. Duplicate EXTN
      {
        Vec<u8> bytes = base_ge;
        const LbpSection s6 = read_section(Span<const u8>(bytes.data(), bytes.size()), 6u);
        write_section(bytes, 5u, s6);
        recompute_dir_hash(bytes);
        auto r = Project::load(Span<const u8>(bytes.data(), bytes.size()));
        if (!check(r.is_err() && r.unwrap_err() == LoadError::BadDirectory, "duplicate EXTN -> BadDirectory"))
          return false;
      }

      // 3. Duplicate GRUP
      {
        Vec<u8> bytes = base_ge;
        const LbpSection s5 = read_section(Span<const u8>(bytes.data(), bytes.size()), 5u);
        write_section(bytes, 6u, s5);
        recompute_dir_hash(bytes);
        auto r = Project::load(Span<const u8>(bytes.data(), bytes.size()));
        if (!check(r.is_err() && r.unwrap_err() == LoadError::BadDirectory, "duplicate GRUP -> BadDirectory"))
          return false;
      }

      // 4. Required fourcc repeated after GBLK
      {
        auto p5 = make_project_with_function();
        Vec<u8> base5;
        p5->save(base5);
        const char reqs[5][4] = {
            {'S', 'T', 'R', 'S'},
            {'T', 'Y', 'P', 'E'},
            {'F', 'U', 'N', 'C'},
            {'G', 'R', 'P', 'H'},
            {'G', 'B', 'L', 'K'},
        };
        for (u32 ridx = 0u; ridx < 5u; ++ridx)
        {
          SectionBlob dup{};
          AU_UNSAFE std::memcpy(dup.fourcc, reqs[ridx], 4u);
          dup.data = {0u};
          const Vec<u8> bad = rebuild_with_sections(base5, Span<const SectionBlob>(&dup, 1u));
          auto r = Project::load(Span<const u8>(bad.data(), bad.size()));
          if (!check(r.is_err() && r.unwrap_err() == LoadError::BadDirectory,
                     "required fourcc after GBLK -> BadDirectory"))
            return false;
        }
      }

      // 5. section_count 4 and 17 -> BadDirectory
      {
        auto p5 = make_project_with_function();
        Vec<u8> base5;
        p5->save(base5);

        Vec<u8> b4 = base5;
        LbpHeader h4 = read_header(Span<const u8>(b4.data(), b4.size()));
        h4.section_count = 4u;
        write_header(b4, h4);
        auto r4 = Project::load(Span<const u8>(b4.data(), b4.size()));
        if (!check(r4.is_err() && r4.unwrap_err() == LoadError::BadDirectory, "section_count 4 -> BadDirectory"))
          return false;

        Vec<SectionBlob> extras;
        for (u32 i = 0u; i < 12u; ++i)
        {
          SectionBlob b{};
          b.fourcc[0] = 'U';
          b.fourcc[1] = 'N';
          b.fourcc[2] = static_cast<char>('0' + (i / 10u));
          b.fourcc[3] = static_cast<char>('0' + (i % 10u));
          b.data = {static_cast<u8>(i)};
          extras.push_back(std::move(b));
        }
        const Vec<u8> b17 = rebuild_with_sections(base5, Span<const SectionBlob>(extras.data(), extras.size()));
        auto r17 = Project::load(Span<const u8>(b17.data(), b17.size()));
        if (!check(r17.is_err() && r17.unwrap_err() == LoadError::BadDirectory, "section_count 17 -> BadDirectory"))
          return false;
      }

      return true;
    }

    auto error_bad_extensions() -> bool
    {
      auto p = make_project_with_function();
      const u8 pa[] = {0x11u};
      const u8 pb[] = {0x22u, 0x33u};
      (void)p->set_extension("aaa", Span<const u8>(pa, sizeof(pa)));
      (void)p->set_extension("bbb", Span<const u8>(pb, sizeof(pb)));

      Vec<u8> base;
      p->save(base);
      const LbpSection strs_sec = read_section(Span<const u8>(base.data(), base.size()), 0u);
      const u32 str_count = read_u32_le(base.data() + strs_sec.offset);
      const LbpSection extn_sec = read_section(Span<const u8>(base.data(), base.size()), 5u);
      const Vec<u8> valid_extn = make_bytes(
          Span<const u8>(base.data() + extn_sec.offset, static_cast<usize>(extn_sec.size)));
      // valid_extn layout:
      // [0..4): count = 2, [4..8): reserved = 0
      // [8..24): entry 0 ("aaa", reserved=0, size=1)
      // [24..40): entry 1 ("bbb", reserved=0, size=2)
      // [40]: payload 0 (1 byte)
      // [41..48): 7 bytes zero padding
      // [48..50): payload 1 (2 bytes)

      const auto expect_bad_ext = [&](const Vec<u8> &ext_bytes, const char *label) -> bool
      {
        const Vec<u8> corrupted =
            rewrite_section_bytes(base, 5u, Span<const u8>(ext_bytes.data(), ext_bytes.size()));
        auto r = Project::load(Span<const u8>(corrupted.data(), corrupted.size()));
        return check(r.is_err() && r.unwrap_err() == LoadError::BadExtensions, label);
      };

      // 1. Section shorter than 8-byte EXTN header
      {
        const Vec<u8> short_ext = {2u, 0u, 0u, 0u};
        if (!expect_bad_ext(short_ext, "short EXTN header -> BadExtensions"))
          return false;
      }

      // 2. owner index 0
      {
        Vec<u8> e = valid_extn;
        write_u32_le(e.data() + 8u, 0u);
        if (!expect_bad_ext(e, "owner index 0 -> BadExtensions"))
          return false;
      }

      // 3. owner index out of range
      {
        Vec<u8> e = valid_extn;
        write_u32_le(e.data() + 24u, str_count);
        if (!expect_bad_ext(e, "owner index out of range -> BadExtensions"))
          return false;
      }

      // 4. owners unsorted (swap owner indices of entry 0 and entry 1)
      {
        Vec<u8> e = valid_extn;
        const u32 owner0 = read_u32_le(e.data() + 8u);
        const u32 owner1 = read_u32_le(e.data() + 24u);
        write_u32_le(e.data() + 8u, owner1);
        write_u32_le(e.data() + 24u, owner0);
        if (!expect_bad_ext(e, "owners unsorted -> BadExtensions"))
          return false;
      }

      // 5. duplicate owner
      {
        Vec<u8> e = valid_extn;
        const u32 owner0 = read_u32_le(e.data() + 8u);
        write_u32_le(e.data() + 24u, owner0);
        if (!expect_bad_ext(e, "duplicate owner -> BadExtensions"))
          return false;
      }

      // 6. nonzero header reserved
      {
        Vec<u8> e = valid_extn;
        write_u32_le(e.data() + 4u, 1u);
        if (!expect_bad_ext(e, "nonzero header reserved -> BadExtensions"))
          return false;
      }

      // 7. nonzero entry reserved
      {
        Vec<u8> e = valid_extn;
        write_u32_le(e.data() + 24u + 4u, 1u);
        if (!expect_bad_ext(e, "nonzero entry reserved -> BadExtensions"))
          return false;
      }

      // 8. nonzero padding between payloads
      {
        Vec<u8> e = valid_extn;
        e[44u] = 0x01u;
        if (!expect_bad_ext(e, "nonzero padding byte -> BadExtensions"))
          return false;
      }

      // 9. payload past the section end
      {
        Vec<u8> e = valid_extn;
        write_u64_le(e.data() + 24u + 8u, 3u); // only 2 bytes left
        if (!expect_bad_ext(e, "payload past section end -> BadExtensions"))
          return false;
      }

      // 10. section size not ending at last payload (trailing byte inside section size)
      {
        Vec<u8> e = valid_extn;
        e.push_back(0u);
        if (!expect_bad_ext(e, "trailing byte inside section size -> BadExtensions"))
          return false;
      }

      // 11. truncated entry table
      {
        Vec<u8> e;
        append_u32(e, 2u);
        append_u32(e, 0u);
        append_u32(e, read_u32_le(valid_extn.data() + 8u));
        append_u32(e, 0u);
        append_u64(e, 0u);
        if (!expect_bad_ext(e, "truncated entry table -> BadExtensions"))
          return false;
      }

      return true;
    }

    auto bad_groups_checked_before_bad_extensions() -> bool
    {
      auto p = make_project_with_function();
      Graph *mg = p->graph(MAIN_GRAPH);
      const NodeId n0 = mg->instantiate(p->library(), p->library().find("Integer Value"), 0.0f, 0.0f).unwrap();
      const NodeId m[] = {n0};
      (void)mg->add_group(Span<const NodeId>(m, 1u), "G").unwrap();
      const u8 pa[] = {1u};
      (void)p->set_extension("aaa", Span<const u8>(pa, sizeof(pa)));

      Vec<u8> bytes;
      p->save(bytes);

      // Corrupt GRUP (set collapsed = 2) AND corrupt EXTN (set header reserved = 1).
      const LbpSection grup_sec = read_section(Span<const u8>(bytes.data(), bytes.size()), 5u);
      const LbpSection extn_sec = read_section(Span<const u8>(bytes.data(), bytes.size()), 6u);
      // GRUP: u32 graph_count, u32 group_count, {u32 title, u32 collapsed, ...}
      write_u32_le(bytes.data() + grup_sec.offset + 12u, 2u);
      write_u32_le(bytes.data() + extn_sec.offset + 4u, 1u);
      recompute_section_and_dir_hash(bytes, 5u);
      recompute_section_and_dir_hash(bytes, 6u);

      auto r = Project::load(Span<const u8>(bytes.data(), bytes.size()));
      return check(r.is_err() && r.unwrap_err() == LoadError::BadGroups,
                   "GRUP checked before EXTN -> BadGroups");
    }
  };

  const test::AutoRegister<ExtensionBlock> _registered;
} // namespace
