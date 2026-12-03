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

import auxid;
import auxid.test;
import logicblocks;

using namespace au;
using namespace lb;

namespace
{
  struct alignas(16) DiskLbgHeader
  {
    char magic[4];
    u16 version_major;
    u16 version_minor;
    u32 flags;
    u32 chunk_count;
    u32 node_count;
    u32 pin_count;
    u32 edge_count;
    u32 pin_type_count;
    u64 string_pool_bytes;
    u64 payload_hash;
    u64 reserved[2];
  };
  static_assert(sizeof(DiskLbgHeader) == 64);

  struct alignas(16) DiskLbgChunkEntry
  {
    char fourcc[4];
    u32 codec;
    u64 file_offset;
    u64 stored_bytes;
    u64 raw_bytes;
  };
  static_assert(sizeof(DiskLbgChunkEntry) == 32);

  struct DiskLbgPinType
  {
    u32 name_offset;
    u32 name_length;
    u32 rgba;
    u32 flags;
  };
  static_assert(sizeof(DiskLbgPinType) == 16);

  struct DiskStrSlice
  {
    u32 offset = 0u;
    u32 length = 0u;
  };
  static_assert(sizeof(DiskStrSlice) == 8);

  [[nodiscard]] auto read_u64_le(const u8 *p) noexcept -> u64
  {
    u64 v = 0u;
    AU_UNSAFE std::memcpy(&v, p, sizeof(u64));
    return v;
  }

  // Exact payload hash from the LBG1 format specification.
  [[nodiscard]] auto hash64_bytes(const u8 *data, usize len) noexcept -> u64
  {
    constexpr u64 P1 = 0x9E3779B185EBCA87ULL;
    constexpr u64 P2 = 0xC2B2AE3D27D4EB4FULL;
    constexpr u64 P3 = 0x165667B19E3779F9ULL;

    u64 h = 0xCBF29CE484222325ULL ^ (static_cast<u64>(len) * P1);
    usize i = 0u;
    while (i + 8u <= len)
    {
      u64 k = read_u64_le(data + i);
      k *= P2;
      k = (k << 31u) | (k >> 33u);
      k *= P1;
      h ^= k;
      h = ((h << 27u) | (h >> 37u)) * P1 + P3;
      i += 8u;
    }
    while (i < len)
    {
      h ^= static_cast<u64>(data[i]) * P3;
      h = ((h << 11u) | (h >> 53u)) * P1;
      ++i;
    }
    h ^= h >> 33u;
    h *= P2;
    h ^= h >> 29u;
    h *= P3;
    h ^= h >> 32u;
    return h;
  }

  constexpr auto align4(usize v) noexcept -> usize
  {
    return (v + 3u) & ~usize(3u);
  }

  constexpr auto align16(usize v) noexcept -> usize
  {
    return (v + 15u) & ~usize(15u);
  }

  auto append_bytes(Vec<u8> &buf, const void *src, usize n) -> void
  {
    if (n == 0u)
      return;
    const usize old = buf.size();
    buf.resize(old + n);
    AU_UNSAFE std::memcpy(buf.data() + old, src, n);
  }

  auto append_zero_pad(Vec<u8> &buf, usize alignment) -> void
  {
    const usize rem = buf.size() % alignment;
    if (rem != 0u)
      buf.resize(buf.size() + (alignment - rem), 0u);
  }

  struct LbgWriter
  {
    struct TypeRec
    {
      String name;
      u32 rgba = 0u;
      u32 flags = 0u;
    };

    struct NodeRec
    {
      f32 x = 0.0f;
      f32 y = 0.0f;
      u32 header_rgba = 0xFF555555u;
      u32 flags = 0u;
      ValueType value_type = ValueType::None;
      String title;
      String value;
      u16 pin_count = 0u;
      u32 pin_start = 0u;
      DiskStrSlice title_override{};
      bool use_title_override = false;
    };

    struct PinRec
    {
      u16 type = 0u;
      PinDirection dir = PinDirection::Input;
      u32 node = 0u;
      String name;
    };

    struct EdgeRec
    {
      u32 src_node = 0u;
      u32 src_pin = 0u;
      u32 dst_node = 0u;
      u32 dst_pin = 0u;
    };

    Vec<TypeRec> types;
    Vec<NodeRec> nodes;
    Vec<PinRec> pins;
    Vec<EdgeRec> edges;

    auto add_type(StringView name, u32 rgba, u32 flags) -> u16
    {
      const u16 id = static_cast<u16>(types.size());
      types.push_back(TypeRec{.name = String(name), .rgba = rgba, .flags = flags});
      return id;
    }

    auto add_node(StringView title, f32 x, f32 y, u32 header_rgba, ValueType vt, StringView value) -> u32
    {
      const u32 nid = static_cast<u32>(nodes.size());
      nodes.push_back(NodeRec{
          .x = x,
          .y = y,
          .header_rgba = header_rgba,
          .flags = 0u,
          .value_type = vt,
          .title = String(title),
          .value = String(value),
          .pin_count = 0u,
          .pin_start = static_cast<u32>(pins.size()),
      });
      return nid;
    }

    auto add_pin(u32 node, StringView name, u16 type, PinDirection dir) -> u32
    {
      const u32 pid = static_cast<u32>(pins.size());
      pins.push_back(PinRec{.type = type, .dir = dir, .node = node, .name = String(name)});
      ++nodes[node].pin_count;
      return pid;
    }

    auto add_edge(u32 src_node, u32 src_pin, u32 dst_node, u32 dst_pin) -> void
    {
      edges.push_back(EdgeRec{.src_node = src_node, .src_pin = src_pin, .dst_node = dst_node, .dst_pin = dst_pin});
    }

    auto build_node_raw() const -> Vec<u8>
    {
      Vec<u8> strp;
      for (const TypeRec &tr : types)
      {
        const StringView sv = tr.name;
        if (!sv.empty())
          append_bytes(strp, sv.data(), sv.size());
      }
      return build_node_raw_with_strp(strp);
    }

    auto build_node_raw_with_strp(Vec<u8> &strp) const -> Vec<u8>
    {
      auto intern = [&](StringView sv) -> DiskStrSlice {
        if (sv.empty())
          return DiskStrSlice{0u, 0u};
        const DiskStrSlice sl{static_cast<u32>(strp.size()), static_cast<u32>(sv.size())};
        append_bytes(strp, sv.data(), sv.size());
        return sl;
      };

      const usize n = nodes.size();
      Vec<f32> nx(n), ny(n);
      Vec<u32> nhdr(n), nflags(n), npstart(n);
      Vec<u16> npcount(n);
      Vec<u8> nvtype(n);
      Vec<DiskStrSlice> nid_sl(n), nname_sl(n), nval_sl(n);

      for (usize i = 0u; i < n; ++i)
      {
        nx[i] = nodes[i].x;
        ny[i] = nodes[i].y;
        nhdr[i] = nodes[i].header_rgba;
        nflags[i] = nodes[i].flags;
        npstart[i] = nodes[i].pin_start;
        npcount[i] = nodes[i].pin_count;
        nvtype[i] = static_cast<u8>(nodes[i].value_type);
        nid_sl[i] = DiskStrSlice{0u, 0u};
        if (nodes[i].use_title_override)
          nname_sl[i] = nodes[i].title_override;
        else
          nname_sl[i] = intern(nodes[i].title);
        nval_sl[i] = intern(nodes[i].value);
      }

      Vec<u8> raw;
      append_bytes(raw, nx.data(), nx.size() * sizeof(f32));
      append_bytes(raw, ny.data(), ny.size() * sizeof(f32));
      append_bytes(raw, nhdr.data(), nhdr.size() * sizeof(u32));
      append_bytes(raw, nflags.data(), nflags.size() * sizeof(u32));
      append_bytes(raw, npstart.data(), npstart.size() * sizeof(u32));
      append_bytes(raw, npcount.data(), npcount.size() * sizeof(u16));
      append_zero_pad(raw, 4u);
      append_bytes(raw, nvtype.data(), nvtype.size() * sizeof(u8));
      append_zero_pad(raw, 4u);
      append_bytes(raw, nid_sl.data(), nid_sl.size() * sizeof(DiskStrSlice));
      append_bytes(raw, nname_sl.data(), nname_sl.size() * sizeof(DiskStrSlice));
      append_bytes(raw, nval_sl.data(), nval_sl.size() * sizeof(DiskStrSlice));
      return raw;
    }

    struct BuildOptions
    {
      bool omit_edge = false;
      bool custom_node_chunk = false;
      u32 node_codec = 0u;
      Vec<u8> node_stored;
      u64 node_raw_bytes = 0u;
    };

    auto build(const BuildOptions &opts) const -> Vec<u8>
    {
      Vec<u8> strp;
      auto intern = [&](StringView sv) -> DiskStrSlice {
        if (sv.empty())
          return DiskStrSlice{0u, 0u};
        const DiskStrSlice sl{static_cast<u32>(strp.size()), static_cast<u32>(sv.size())};
        append_bytes(strp, sv.data(), sv.size());
        return sl;
      };

      Vec<u8> type_raw;
      for (const TypeRec &tr : types)
      {
        const StringView sv = tr.name;
        const DiskStrSlice sl = intern(sv);
        const DiskLbgPinType rec{
            .name_offset = sl.offset,
            .name_length = sl.length,
            .rgba = tr.rgba,
            .flags = tr.flags,
        };
        append_bytes(type_raw, &rec, sizeof(rec));
      }

      const Vec<u8> node_raw = build_node_raw_with_strp(strp);

      const usize p = pins.size();
      Vec<u16> ptype(p);
      Vec<u8> pdir(p);
      Vec<u32> pnode(p);
      Vec<DiskStrSlice> pid_sl(p), pname_sl(p);
      for (usize i = 0u; i < p; ++i)
      {
        ptype[i] = pins[i].type;
        pdir[i] = static_cast<u8>(pins[i].dir);
        pnode[i] = pins[i].node;
        pid_sl[i] = DiskStrSlice{0u, 0u};
        pname_sl[i] = intern(pins[i].name);
      }

      Vec<u8> pins_raw;
      append_bytes(pins_raw, ptype.data(), ptype.size() * sizeof(u16));
      append_zero_pad(pins_raw, 4u);
      append_bytes(pins_raw, pdir.data(), pdir.size() * sizeof(u8));
      append_zero_pad(pins_raw, 4u);
      append_bytes(pins_raw, pnode.data(), pnode.size() * sizeof(u32));
      append_bytes(pins_raw, pid_sl.data(), pid_sl.size() * sizeof(DiskStrSlice));
      append_bytes(pins_raw, pname_sl.data(), pname_sl.size() * sizeof(DiskStrSlice));

      const usize e = edges.size();
      Vec<u32> esn(e), esp(e), edn(e), edp(e);
      for (usize i = 0u; i < e; ++i)
      {
        esn[i] = edges[i].src_node;
        esp[i] = edges[i].src_pin;
        edn[i] = edges[i].dst_node;
        edp[i] = edges[i].dst_pin;
      }

      Vec<u8> edge_raw;
      append_bytes(edge_raw, esn.data(), esn.size() * sizeof(u32));
      append_bytes(edge_raw, esp.data(), esp.size() * sizeof(u32));
      append_bytes(edge_raw, edn.data(), edn.size() * sizeof(u32));
      append_bytes(edge_raw, edp.data(), edp.size() * sizeof(u32));

      struct ChunkItem
      {
        char fourcc[4];
        u32 codec;
        Vec<u8> data;
        u64 raw_bytes;
      };

      Vec<ChunkItem> chunks;
      chunks.push_back(ChunkItem{{'T', 'Y', 'P', 'E'}, 0u, std::move(type_raw), 0u});
      chunks.back().raw_bytes = chunks.back().data.size();

      const u64 strp_bytes_total = static_cast<u64>(strp.size());
      chunks.push_back(ChunkItem{{'S', 'T', 'R', 'P'}, 0u, std::move(strp), 0u});
      chunks.back().raw_bytes = chunks.back().data.size();

      if (opts.custom_node_chunk)
        chunks.push_back(ChunkItem{{'N', 'O', 'D', 'E'}, opts.node_codec, opts.node_stored, opts.node_raw_bytes});
      else
      {
        const u64 node_sz = static_cast<u64>(node_raw.size());
        chunks.push_back(ChunkItem{{'N', 'O', 'D', 'E'}, 0u, node_raw, node_sz});
      }

      chunks.push_back(ChunkItem{{'P', 'I', 'N', 'S'}, 0u, std::move(pins_raw), 0u});
      chunks.back().raw_bytes = chunks.back().data.size();

      if (!opts.omit_edge)
      {
        chunks.push_back(ChunkItem{{'E', 'D', 'G', 'E'}, 0u, std::move(edge_raw), 0u});
        chunks.back().raw_bytes = chunks.back().data.size();
      }

      const u32 chunk_count = static_cast<u32>(chunks.size());
      const usize dir_offset = sizeof(DiskLbgHeader);
      const usize dir_bytes = static_cast<usize>(chunk_count) * sizeof(DiskLbgChunkEntry);
      usize cursor = align16(dir_offset + dir_bytes);

      Vec<DiskLbgChunkEntry> dir(chunk_count);
      for (u32 i = 0u; i < chunk_count; ++i)
      {
        dir[i] = DiskLbgChunkEntry{
            .fourcc = {chunks[i].fourcc[0], chunks[i].fourcc[1], chunks[i].fourcc[2], chunks[i].fourcc[3]},
            .codec = chunks[i].codec,
            .file_offset = static_cast<u64>(cursor),
            .stored_bytes = static_cast<u64>(chunks[i].data.size()),
            .raw_bytes = chunks[i].raw_bytes,
        };
        cursor = align16(cursor + chunks[i].data.size());
      }

      Vec<u8> out(cursor, 0u);
      AU_UNSAFE std::memcpy(out.data() + dir_offset, dir.data(), dir_bytes);
      for (u32 i = 0u; i < chunk_count; ++i)
      {
        if (!chunks[i].data.empty())
          AU_UNSAFE std::memcpy(out.data() + dir[i].file_offset, chunks[i].data.data(), chunks[i].data.size());
      }

      const u64 hash = hash64_bytes(out.data() + sizeof(DiskLbgHeader), out.size() - sizeof(DiskLbgHeader));
      const DiskLbgHeader hdr{
          .magic = {'L', 'B', 'G', '1'},
          .version_major = 1u,
          .version_minor = 0u,
          .flags = 2u,
          .chunk_count = chunk_count,
          .node_count = static_cast<u32>(nodes.size()),
          .pin_count = static_cast<u32>(pins.size()),
          .edge_count = opts.omit_edge ? 0u : static_cast<u32>(edges.size()),
          .pin_type_count = static_cast<u32>(types.size()),
          .string_pool_bytes = strp_bytes_total,
          .payload_hash = hash,
          .reserved = {0u, 0u},
      };
      AU_UNSAFE std::memcpy(out.data(), &hdr, sizeof(hdr));
      return out;
    }

    auto build() const -> Vec<u8>
    {
      return build(BuildOptions{});
    }
  };

  auto rehash_lbg_payload(Vec<u8> &bytes) -> void
  {
    DiskLbgHeader hdr{};
    AU_UNSAFE std::memcpy(&hdr, bytes.data(), sizeof(hdr));
    hdr.payload_hash = hash64_bytes(bytes.data() + sizeof(DiskLbgHeader), bytes.size() - sizeof(DiskLbgHeader));
    AU_UNSAFE std::memcpy(bytes.data(), &hdr, sizeof(hdr));
  }

  auto make_three_node_writer() -> LbgWriter
  {
    LbgWriter w;
    const u16 t_exec = w.add_type("exec", 0xFFFFFFFFu, 1u);
    const u16 t_any = w.add_type("any", 0xFF0000FFu, 2u);
    const u16 t_int = w.add_type("integer", 0xFF112233u, 0u);
    const u16 t_vec3 = w.add_type("vec3", 0xFF00FF00u, 0u);

    const u32 n0 = w.add_node("IntVal", 10.0f, 20.0f, 0xFFAA1122u, ValueType::Integer, "42");
    const u32 p0 = w.add_pin(n0, "", t_int, PinDirection::Output);

    const u32 n1 = w.add_node("VecVal", 10.0f, 140.0f, 0xFFBB3344u, ValueType::String, "1,2,3");
    const u32 p1 = w.add_pin(n1, "", t_vec3, PinDirection::Output);

    const u32 n2 = w.add_node("Receiver", 300.0f, 50.0f, 0xFFCC5566u, ValueType::None, "");
    (void)w.add_pin(n2, "Run", t_exec, PinDirection::Input);
    const u32 p3 = w.add_pin(n2, "Count", t_int, PinDirection::Input);
    const u32 p4 = w.add_pin(n2, "Payload", t_any, PinDirection::Input);
    (void)w.add_pin(n2, "Done", t_exec, PinDirection::Output);

    w.add_edge(n0, p0, n2, p3);
    w.add_edge(n1, p1, n2, p4);
    return w;
  }

  auto make_lz4_node_block(Span<const u8> raw) -> Vec<u8>
  {
    // Compresses the 144-byte 3-node NODE chunk:
    //   [0..39]   40 literal bytes (ends with flags[0] == 0x00000000)
    //   [40..47]  8-byte match at offset 4 (flags[1] and flags[2] == 0x00000000)
    //   [48..143] 96 final literal bytes
    Vec<u8> out;
    out.push_back(0xF4u); // lit_len >= 15, match_len = 4 + 4 = 8
    out.push_back(25u);   // 15 + 25 = 40 literals
    append_bytes(out, raw.data(), 40u);
    out.push_back(4u);    // offset = 4 (LE u16)
    out.push_back(0u);
    out.push_back(0xF0u); // final literals >= 15
    out.push_back(static_cast<u8>(raw.size() - 48u - 15u));
    append_bytes(out, raw.data() + 48u, raw.size() - 48u);
    return out;
  }

  struct LbgBlock final : test::Block
  {
    [[nodiscard]] auto get_name() const -> const char * override
    {
      return "lb::lbg";
    }

    auto declare_tests() -> void override
    {
      add_test("import_three_node_graph", [this] { return import_three_node_graph(); });
      add_test("import_dropped_edge", [this] { return import_dropped_edge(); });
      add_test("import_invalid_value_flagged", [this] { return import_invalid_value_flagged(); });
      add_test("import_lz4_node_chunk", [this] { return import_lz4_node_chunk(); });
      add_test("import_lz4_corrupt_chunk", [this] { return import_lz4_corrupt_chunk(); });
      add_test("error_too_small", [this] { return error_too_small(); });
      add_test("error_bad_magic", [this] { return error_bad_magic(); });
      add_test("error_unsupported_version", [this] { return error_unsupported_version(); });
      add_test("error_bad_directory", [this] { return error_bad_directory(); });
      add_test("error_bad_hash", [this] { return error_bad_hash(); });
      add_test("error_missing_chunk", [this] { return error_missing_chunk(); });
      add_test("error_bad_chunk", [this] { return error_bad_chunk(); });
      add_test("error_bad_content", [this] { return error_bad_content(); });
      add_test("error_duplicate_name", [this] { return error_duplicate_name(); });
    }

    auto check_project_unchanged(const Project &p, u32 orig_graphs, u32 orig_types, const char *label) -> bool
    {
      return check_eq(p.graph_count(), orig_graphs, label) && check_eq(p.types().count(), orig_types, label);
    }

    auto verify_three_node_import(const Project &p, const LbgImport &rep, u32 orig_int_color, u32 orig_types) -> bool
    {
      const PinTypeId t_int = p.types().find("integer");
      const PinTypeId t_vec3 = p.types().find("vec3");
      if (!check_eq(rep.graph, 1u, "imported GraphId == 1") ||
          !check_eq(rep.nodes, 3u, "3 nodes imported") ||
          !check_eq(rep.edges, 2u, "2 edges imported") ||
          !check_eq(rep.edges_dropped, 0u, "0 edges dropped") ||
          !check_eq(p.graph_count(), 2u, "graph_count == 2") ||
          !check_eq(p.graph_name(rep.graph), "Imported", "graph name matches requested") ||
          !check(p.graph_kind(rep.graph) == GraphKind::Main, "graph kind Main") ||
          !check_eq(p.graph_symbol(rep.graph), INVALID_SYMBOL, "graph symbol INVALID_SYMBOL") ||
          !check_neq(t_vec3, INVALID_PIN_TYPE, "vec3 added to TypeRegistry") ||
          !check_eq(p.types().color(t_vec3), 0xFF00FF00u, "vec3 has file color") ||
          !check_eq(p.types().color(t_int), orig_int_color, "existing integer type keeps registry color") ||
          !check_eq(p.types().count(), orig_types + 1u, "only vec3 added (exec/any mapped)"))
        return false;

      const Graph *g = p.graph(rep.graph);
      if (!check(g != nullptr, "imported graph non-null") ||
          !check_eq(g->node_count(), 3u, "node_count == 3") ||
          !check_eq(g->pin_count(), 6u, "pin_count == 6") ||
          !check_eq(g->live_edge_count(), 2u, "live_edge_count == 2"))
        return false;

      if (!check(g->node_kind(0u) == NodeKind::Builtin, "node 0 kind Builtin") ||
          !check_eq(g->node_template(0u), INVALID_TEMPLATE, "node 0 no template") ||
          !check_eq(g->node_title(0u), "IntVal", "node 0 title") ||
          !check_approx(g->node_rect(0u).min_x, 10.0f, "node 0 x") ||
          !check_approx(g->node_rect(0u).min_y, 20.0f, "node 0 y") ||
          !check_eq(g->scene().cards[0u].header_rgba, 0xFFAA1122u, "node 0 header_rgba") ||
          !check(g->node_value_type(0u) == ValueType::Integer, "node 0 value_type Integer") ||
          !check_eq(g->node_value(0u), "42", "node 0 value 42") ||
          !check_not(g->node_has_error(0u), "node 0 no error"))
        return false;

      if (!check_eq(g->node_title(1u), "VecVal", "node 1 title") ||
          !check_approx(g->node_rect(1u).min_x, 10.0f, "node 1 x") ||
          !check_approx(g->node_rect(1u).min_y, 140.0f, "node 1 y") ||
          !check_eq(g->scene().cards[1u].header_rgba, 0xFFBB3344u, "node 1 header_rgba") ||
          !check(g->node_value_type(1u) == ValueType::String, "node 1 value_type String") ||
          !check_eq(g->node_value(1u), "1,2,3", "node 1 value") ||
          !check_not(g->node_has_error(1u), "node 1 no error"))
        return false;

      if (!check_eq(g->node_title(2u), "Receiver", "node 2 title") ||
          !check_approx(g->node_rect(2u).min_x, 300.0f, "node 2 x") ||
          !check_approx(g->node_rect(2u).min_y, 50.0f, "node 2 y") ||
          !check_eq(g->scene().cards[2u].header_rgba, 0xFFCC5566u, "node 2 header_rgba") ||
          !check(g->node_value_type(2u) == ValueType::None, "node 2 value_type None") ||
          !check_eq(g->node_value(2u), "", "node 2 value empty"))
        return false;

      return check_eq(g->pin_name(0u), "", "pin 0 name") &&
             check_eq(g->pin_type(0u), t_int, "pin 0 integer") &&
             check(g->pin_direction(0u) == PinDirection::Output, "pin 0 output") &&
             check_eq(g->pin_name(1u), "", "pin 1 name") &&
             check_eq(g->pin_type(1u), t_vec3, "pin 1 vec3") &&
             check(g->pin_direction(1u) == PinDirection::Output, "pin 1 output") &&
             check_eq(g->pin_name(2u), "Run", "pin 2 Run") &&
             check_eq(g->pin_type(2u), EXEC_TYPE, "pin 2 EXEC_TYPE") &&
             check(g->pin_direction(2u) == PinDirection::Input, "pin 2 input") &&
             check_eq(g->pin_name(3u), "Count", "pin 3 Count") &&
             check_eq(g->pin_type(3u), t_int, "pin 3 integer") &&
             check(g->pin_direction(3u) == PinDirection::Input, "pin 3 input") &&
             check_eq(g->pin_name(4u), "Payload", "pin 4 Payload") &&
             check_eq(g->pin_type(4u), ANY_TYPE, "pin 4 ANY_TYPE") &&
             check(g->pin_direction(4u) == PinDirection::Input, "pin 4 input") &&
             check_eq(g->pin_name(5u), "Done", "pin 5 Done") &&
             check_eq(g->pin_type(5u), EXEC_TYPE, "pin 5 EXEC_TYPE") &&
             check(g->pin_direction(5u) == PinDirection::Output, "pin 5 output") &&
             check_eq(g->edge_source(0u), 0u, "edge 0 source") &&
             check_eq(g->edge_target(0u), 3u, "edge 0 target") &&
             check_eq(g->edge_source(1u), 1u, "edge 1 source") &&
             check_eq(g->edge_target(1u), 4u, "edge 1 target");
    }

    auto import_three_node_graph() -> bool
    {
      Project p;
      const u32 orig_types = p.types().count();
      const u32 orig_int_color = p.types().color(p.types().find("integer"));

      const Vec<u8> bytes = make_three_node_writer().build();
      auto r = p.import_lbg(Span<const u8>(bytes.data(), bytes.size()), "Imported");
      if (!check(r.is_ok(), "import_lbg succeeds"))
        return false;
      return verify_three_node_import(p, r.unwrap(), orig_int_color, orig_types);
    }

    auto import_dropped_edge() -> bool
    {
      LbgWriter w;
      const u16 t_int = w.add_type("integer", 0xFF112233u, 0u);
      const u32 n0 = w.add_node("A", 0.0f, 0.0f, 0xFF555555u, ValueType::Integer, "1");
      const u32 p0 = w.add_pin(n0, "", t_int, PinDirection::Output);
      const u32 n1 = w.add_node("B", 0.0f, 100.0f, 0xFF555555u, ValueType::Integer, "2");
      const u32 p1 = w.add_pin(n1, "", t_int, PinDirection::Output);
      const u32 n2 = w.add_node("Sink", 250.0f, 0.0f, 0xFF555555u, ValueType::None, "");
      const u32 p2 = w.add_pin(n2, "In", t_int, PinDirection::Input);

      w.add_edge(n0, p0, n2, p2);
      w.add_edge(n1, p1, n2, p2); // second edge into occupied data input -> rejected

      Project p;
      const Vec<u8> bytes = w.build();
      auto r = p.import_lbg(Span<const u8>(bytes.data(), bytes.size()), "Occupied");
      if (!check(r.is_ok(), "import_lbg succeeds with dropped edge"))
        return false;
      const LbgImport rep = r.unwrap();
      const Graph *g = p.graph(rep.graph);
      return check(g != nullptr, "graph non-null") &&
             check_eq(rep.nodes, 3u, "3 nodes") &&
             check_eq(rep.edges, 1u, "1 edge connected") &&
             check_eq(rep.edges_dropped, 1u, "1 edge dropped") &&
             check_eq(g->live_edge_count(), 1u, "only 1 live edge in graph") &&
             check_eq(g->edge_source(0u), p0, "first edge kept");
    }

    auto import_invalid_value_flagged() -> bool
    {
      LbgWriter w;
      const u16 t_int = w.add_type("integer", 0xFF112233u, 0u);
      const u32 n0 = w.add_node("BadInt", 0.0f, 0.0f, 0xFF555555u, ValueType::Integer, "not_an_int");
      (void)w.add_pin(n0, "", t_int, PinDirection::Output);

      Project p;
      const Vec<u8> bytes = w.build();
      auto r = p.import_lbg(Span<const u8>(bytes.data(), bytes.size()), "InvalidVal");
      if (!check(r.is_ok(), "import_lbg succeeds"))
        return false;
      const Graph *g = p.graph(r.unwrap().graph);
      return check(g != nullptr, "graph non-null") &&
             check(g->node_has_error(0u), "node_has_error is true") &&
             check((g->scene().cards[0u].flags & iavis::CARD_FLAG_ERROR) != 0u, "CARD_FLAG_ERROR set") &&
             check_eq(g->error_node_count(), 1u, "error_node_count == 1");
    }

    auto import_lz4_node_chunk() -> bool
    {
      Project p;
      const u32 orig_types = p.types().count();
      const u32 orig_int_color = p.types().color(p.types().find("integer"));

      const LbgWriter w = make_three_node_writer();
      const Vec<u8> node_raw = w.build_node_raw();
      if (!check_eq(static_cast<u32>(node_raw.size()), 144u, "3-node raw NODE chunk == 144 bytes"))
        return false;

      LbgWriter::BuildOptions opts;
      opts.custom_node_chunk = true;
      opts.node_codec = 1u;
      opts.node_stored = make_lz4_node_block(Span<const u8>(node_raw.data(), node_raw.size()));
      opts.node_raw_bytes = static_cast<u64>(node_raw.size());

      const Vec<u8> bytes = w.build(opts);
      auto r = p.import_lbg(Span<const u8>(bytes.data(), bytes.size()), "Imported");
      if (!check(r.is_ok(), "LZ4 import_lbg succeeds"))
        return false;
      return verify_three_node_import(p, r.unwrap(), orig_int_color, orig_types);
    }

    auto import_lz4_corrupt_chunk() -> bool
    {
      Project p;
      const u32 orig_graphs = p.graph_count();
      const u32 orig_types = p.types().count();

      const LbgWriter w = make_three_node_writer();
      const Vec<u8> node_raw = w.build_node_raw();
      Vec<u8> lz4_bad = make_lz4_node_block(Span<const u8>(node_raw.data(), node_raw.size()));
      // Offset bytes sit at index 42..43; 0 is an invalid match offset in LZ4.
      lz4_bad[42] = 0u;
      lz4_bad[43] = 0u;

      LbgWriter::BuildOptions opts;
      opts.custom_node_chunk = true;
      opts.node_codec = 1u;
      opts.node_stored = std::move(lz4_bad);
      opts.node_raw_bytes = static_cast<u64>(node_raw.size());

      const Vec<u8> bytes = w.build(opts);
      auto r = p.import_lbg(Span<const u8>(bytes.data(), bytes.size()), "BadLz4");
      return check(r.is_err() && r.unwrap_err() == LbgError::BadChunk, "corrupt LZ4 -> BadChunk") &&
             check_project_unchanged(p, orig_graphs, orig_types, "project unchanged after BadChunk");
    }

    auto error_too_small() -> bool
    {
      Project p;
      const u32 orig_graphs = p.graph_count();
      const u32 orig_types = p.types().count();
      const u8 small[10] = {'L', 'B', 'G', '1', 1, 0, 0, 0, 2, 0};
      auto r = p.import_lbg(Span<const u8>(small, sizeof(small)), "G");
      return check(r.is_err() && r.unwrap_err() == LbgError::TooSmall, "10 bytes -> TooSmall") &&
             check_project_unchanged(p, orig_graphs, orig_types, "project unchanged");
    }

    auto error_bad_magic() -> bool
    {
      Project p;
      const u32 orig_graphs = p.graph_count();
      const u32 orig_types = p.types().count();
      Vec<u8> bytes = make_three_node_writer().build();
      bytes[3] = 'X';
      auto r = p.import_lbg(Span<const u8>(bytes.data(), bytes.size()), "G");
      return check(r.is_err() && r.unwrap_err() == LbgError::BadMagic, "bad magic -> BadMagic") &&
             check_project_unchanged(p, orig_graphs, orig_types, "project unchanged");
    }

    auto error_unsupported_version() -> bool
    {
      Project p;
      const u32 orig_graphs = p.graph_count();
      const u32 orig_types = p.types().count();
      Vec<u8> bytes = make_three_node_writer().build();
      DiskLbgHeader hdr{};
      AU_UNSAFE std::memcpy(&hdr, bytes.data(), sizeof(hdr));
      hdr.version_major = 2u;
      AU_UNSAFE std::memcpy(bytes.data(), &hdr, sizeof(hdr));
      auto r = p.import_lbg(Span<const u8>(bytes.data(), bytes.size()), "G");
      return check(r.is_err() && r.unwrap_err() == LbgError::UnsupportedVersion,
                   "major version 2 -> UnsupportedVersion") &&
             check_project_unchanged(p, orig_graphs, orig_types, "project unchanged");
    }

    auto error_bad_directory() -> bool
    {
      Project p;
      const u32 orig_graphs = p.graph_count();
      const u32 orig_types = p.types().count();
      Vec<u8> bytes = make_three_node_writer().build();
      DiskLbgHeader hdr{};
      AU_UNSAFE std::memcpy(&hdr, bytes.data(), sizeof(hdr));
      hdr.chunk_count = 0u;
      AU_UNSAFE std::memcpy(bytes.data(), &hdr, sizeof(hdr));
      auto r = p.import_lbg(Span<const u8>(bytes.data(), bytes.size()), "G");
      return check(r.is_err() && r.unwrap_err() == LbgError::BadDirectory, "chunk_count 0 -> BadDirectory") &&
             check_project_unchanged(p, orig_graphs, orig_types, "project unchanged");
    }

    auto error_bad_hash() -> bool
    {
      Project p;
      const u32 orig_graphs = p.graph_count();
      const u32 orig_types = p.types().count();
      Vec<u8> bytes = make_three_node_writer().build();
      bytes.back() ^= 0xFFu;
      auto r = p.import_lbg(Span<const u8>(bytes.data(), bytes.size()), "G");
      return check(r.is_err() && r.unwrap_err() == LbgError::BadHash, "payload flip -> BadHash") &&
             check_project_unchanged(p, orig_graphs, orig_types, "project unchanged");
    }

    auto error_missing_chunk() -> bool
    {
      Project p;
      const u32 orig_graphs = p.graph_count();
      const u32 orig_types = p.types().count();
      LbgWriter::BuildOptions opts;
      opts.omit_edge = true;
      const Vec<u8> bytes = make_three_node_writer().build(opts);
      auto r = p.import_lbg(Span<const u8>(bytes.data(), bytes.size()), "G");
      return check(r.is_err() && r.unwrap_err() == LbgError::MissingChunk, "missing EDGE -> MissingChunk") &&
             check_project_unchanged(p, orig_graphs, orig_types, "project unchanged");
    }

    auto error_bad_chunk() -> bool
    {
      Project p;
      const u32 orig_graphs = p.graph_count();
      const u32 orig_types = p.types().count();
      Vec<u8> bytes = make_three_node_writer().build();
      DiskLbgHeader hdr{};
      AU_UNSAFE std::memcpy(&hdr, bytes.data(), sizeof(hdr));
      hdr.node_count = 4u; // does not match 3-node NODE chunk size
      AU_UNSAFE std::memcpy(bytes.data(), &hdr, sizeof(hdr));
      rehash_lbg_payload(bytes);
      auto r = p.import_lbg(Span<const u8>(bytes.data(), bytes.size()), "G");
      return check(r.is_err() && r.unwrap_err() == LbgError::BadChunk, "NODE size mismatch -> BadChunk") &&
             check_project_unchanged(p, orig_graphs, orig_types, "project unchanged");
    }

    auto error_bad_content() -> bool
    {
      Project p;
      const u32 orig_graphs = p.graph_count();
      const u32 orig_types = p.types().count();

      // 1. pin's node index out of range
      {
        LbgWriter w = make_three_node_writer();
        w.pins[0].node = 99u;
        const Vec<u8> bytes = w.build();
        auto r = p.import_lbg(Span<const u8>(bytes.data(), bytes.size()), "G1");
        if (!check(r.is_err() && r.unwrap_err() == LbgError::BadContent, "pin node OOB -> BadContent") ||
            !check_project_unchanged(p, orig_graphs, orig_types, "project unchanged after pin OOB"))
          return false;
      }

      // 2. string slice past STRP
      {
        LbgWriter w = make_three_node_writer();
        w.nodes[0].use_title_override = true;
        w.nodes[0].title_override = DiskStrSlice{1000u, 5u};
        const Vec<u8> bytes = w.build();
        auto r = p.import_lbg(Span<const u8>(bytes.data(), bytes.size()), "G2");
        if (!check(r.is_err() && r.unwrap_err() == LbgError::BadContent, "string slice past STRP -> BadContent") ||
            !check_project_unchanged(p, orig_graphs, orig_types, "project unchanged after bad slice"))
          return false;
      }

      return true;
    }

    auto error_duplicate_name() -> bool
    {
      Project p;
      const u32 orig_graphs = p.graph_count();
      const u32 orig_types = p.types().count();
      const Vec<u8> bytes = make_three_node_writer().build();

      auto r_main = p.import_lbg(Span<const u8>(bytes.data(), bytes.size()), "Main");
      if (!check(r_main.is_err() && r_main.unwrap_err() == LbgError::DuplicateName, "Main -> DuplicateName") ||
          !check_project_unchanged(p, orig_graphs, orig_types, "project unchanged after Main"))
        return false;

      auto r_empty = p.import_lbg(Span<const u8>(bytes.data(), bytes.size()), "");
      return check(r_empty.is_err() && r_empty.unwrap_err() == LbgError::DuplicateName, "empty -> DuplicateName") &&
             check_project_unchanged(p, orig_graphs, orig_types, "project unchanged after empty");
    }
  };

  const test::AutoRegister<LbgBlock> _registered;
} // namespace
