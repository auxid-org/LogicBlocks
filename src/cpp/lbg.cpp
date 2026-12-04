// LogicBlocks: The Visual Logic Engine
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
// Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
//
// This source code is licensed under the Apache License, Version 2.0.
// A copy of this license is included in the LICENSE file at the root of this project,
// and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.

module;

#include <auxid/macros.hpp>

#include <cstring>
#include <utility>

module logicblocks.project;

namespace lb
{
  namespace
  {
    inline constexpr char LBG_MAGIC[4] = {'L', 'B', 'G', '1'};
    inline constexpr u16 LBG_VERSION_MAJOR = 1u;
    inline constexpr u32 LBG_CODEC_NONE = 0u;
    inline constexpr u32 LBG_CODEC_LZ4 = 1u;
    inline constexpr u64 LBG_MAX_RAW_CHUNK_BYTES = 1024ull * 1024ull * 1024ull;

    struct LbgHeaderDisk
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
    static_assert(sizeof(LbgHeaderDisk) == 64);

    struct LbgChunkDisk
    {
      char fourcc[4];
      u32 codec;
      u64 file_offset;
      u64 stored_bytes;
      u64 raw_bytes;
    };
    static_assert(sizeof(LbgChunkDisk) == 32);

    struct LbgPinTypeDisk
    {
      u32 name_offset;
      u32 name_length;
      u32 rgba;
      u32 flags;
    };
    static_assert(sizeof(LbgPinTypeDisk) == 16);

    struct LbgStrSliceDisk
    {
      u32 offset;
      u32 length;
    };
    static_assert(sizeof(LbgStrSliceDisk) == 8);

    [[nodiscard]] auto fourcc_eq(const char a[4], const char b[4]) noexcept -> bool
    {
      return a[0] == b[0] && a[1] == b[1] && a[2] == b[2] && a[3] == b[3];
    }

    [[nodiscard]] constexpr auto align4_usize(usize v) noexcept -> usize
    {
      return (v + 3u) & ~usize(3u);
    }

    [[nodiscard]] constexpr auto align4_u64(u64 v) noexcept -> u64
    {
      return (v + 3u) & ~u64(3u);
    }

    [[nodiscard]] auto read_u16_le(const u8 *p) noexcept -> u16
    {
      u16 v = 0u;
      AU_UNSAFE std::memcpy(&v, p, sizeof(v));
      return v;
    }

    [[nodiscard]] auto read_u64_le(const u8 *p) noexcept -> u64
    {
      u64 v = 0u;
      AU_UNSAFE std::memcpy(&v, p, sizeof(v));
      return v;
    }

    // Payload hash from the LBG1 specification.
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

    [[nodiscard]] auto lz4_decompress_block(Span<const u8> src, u8 *dst, usize expected_raw_bytes) -> bool
    {
      if (expected_raw_bytes == 0u)
        return src.empty();
      if (!dst || src.empty())
        return false;

      const u8 *ip = src.data();
      const u8 *const iend = ip + src.size();
      u8 *op = dst;
      u8 *const oend = dst + expected_raw_bytes;

      while (ip < iend)
      {
        const u8 token = *ip++;
        usize lit_len = static_cast<usize>(token >> 4u);
        if (lit_len == 15u)
        {
          u8 s = 255u;
          while (s == 255u)
          {
            if (ip >= iend)
              return false;
            s = *ip++;
            lit_len += s;
          }
        }

        if (lit_len > static_cast<usize>(iend - ip) || lit_len > static_cast<usize>(oend - op))
          return false;
        if (lit_len > 0u)
        {
          AU_UNSAFE std::memcpy(op, ip, lit_len);
          ip += lit_len;
          op += lit_len;
        }

        if (ip >= iend)
          break;

        if (static_cast<usize>(iend - ip) < 2u)
          return false;
        const usize offset = static_cast<usize>(read_u16_le(ip));
        ip += 2u;
        if (offset == 0u || offset > static_cast<usize>(op - dst))
          return false;

        usize match_len = static_cast<usize>(token & 0x0Fu) + 4u;
        if ((token & 0x0Fu) == 15u)
        {
          u8 s = 255u;
          while (s == 255u)
          {
            if (ip >= iend)
              return false;
            s = *ip++;
            match_len += s;
          }
        }

        if (match_len > static_cast<usize>(oend - op))
          return false;

        const u8 *match = op - offset;
        if (offset >= match_len)
        {
          AU_UNSAFE std::memcpy(op, match, match_len);
          op += match_len;
        }
        else
        {
          for (usize k = 0u; k < match_len; ++k)
            op[k] = match[k];
          op += match_len;
        }
      }

      return op == oend;
    }

    [[nodiscard]] auto decode_chunk(const LbgChunkDisk &entry, Span<const u8> file_bytes, Vec<u8> &out_raw)
        -> au::ResultT<Span<const u8>, LbgError>
    {
      const u8 *src_ptr = file_bytes.data() + static_cast<usize>(entry.file_offset);
      if (entry.codec == LBG_CODEC_NONE)
      {
        if (entry.stored_bytes != entry.raw_bytes)
          return au::fail(LbgError::BadChunk);
        return Span<const u8>(src_ptr, static_cast<usize>(entry.raw_bytes));
      }

      if (entry.codec == LBG_CODEC_LZ4)
      {
        if (entry.raw_bytes > LBG_MAX_RAW_CHUNK_BYTES)
          return au::fail(LbgError::BadChunk);
        out_raw.resize(static_cast<usize>(entry.raw_bytes));
        if (!lz4_decompress_block(Span<const u8>(src_ptr, static_cast<usize>(entry.stored_bytes)), out_raw.data(),
                                  static_cast<usize>(entry.raw_bytes)))
        {
          return au::fail(LbgError::BadChunk);
        }
        return Span<const u8>(out_raw.data(), out_raw.size());
      }

      return au::fail(LbgError::BadChunk);
    }

    [[nodiscard]] auto valid_slice(LbgStrSliceDisk sl, usize strp_size) noexcept -> bool
    {
      return sl.length == 0u || (static_cast<u64>(sl.offset) + static_cast<u64>(sl.length) <= strp_size);
    }

    [[nodiscard]] auto slice_view(Span<const u8> strp, LbgStrSliceDisk sl) noexcept -> StringView
    {
      if (sl.length == 0u)
        return {};
      const char *ptr = reinterpret_cast<const char *>(strp.data() + sl.offset);
      return StringView(ptr, sl.length);
    }
  } // namespace

  auto Project::import_lbg(Span<const u8> bytes, StringView graph_name) -> au::ResultT<LbgImport, LbgError>
  {
    if (m_read_only)
      return au::fail(LbgError::ReadOnly);
    if (bytes.size() < sizeof(LbgHeaderDisk))
      return au::fail(LbgError::TooSmall);

    LbgHeaderDisk hdr{};
    AU_UNSAFE std::memcpy(&hdr, bytes.data(), sizeof(hdr));

    if (!fourcc_eq(hdr.magic, LBG_MAGIC))
      return au::fail(LbgError::BadMagic);
    if (hdr.version_major != LBG_VERSION_MAJOR)
      return au::fail(LbgError::UnsupportedVersion);

    if (hdr.chunk_count == 0u || hdr.chunk_count > 64u)
      return au::fail(LbgError::BadDirectory);

    const u64 dir_bytes_u64 = static_cast<u64>(hdr.chunk_count) * sizeof(LbgChunkDisk);
    if (dir_bytes_u64 > bytes.size() - sizeof(LbgHeaderDisk))
      return au::fail(LbgError::BadDirectory);

    Vec<LbgChunkDisk> dir(hdr.chunk_count);
    AU_UNSAFE std::memcpy(dir.data(), bytes.data() + sizeof(LbgHeaderDisk), static_cast<usize>(dir_bytes_u64));
    for (const LbgChunkDisk &ce : dir)
    {
      if (ce.file_offset > bytes.size() || ce.stored_bytes > bytes.size() - ce.file_offset)
        return au::fail(LbgError::BadDirectory);
    }

    const u64 actual_hash = hash64_bytes(bytes.data() + sizeof(LbgHeaderDisk), bytes.size() - sizeof(LbgHeaderDisk));
    if (actual_hash != hdr.payload_hash)
      return au::fail(LbgError::BadHash);

    auto find_chunk = [&](const char fourcc[4]) -> const LbgChunkDisk * {
      for (const LbgChunkDisk &ce : dir)
      {
        if (fourcc_eq(ce.fourcc, fourcc))
          return &ce;
      }
      return nullptr;
    };

    const LbgChunkDisk *c_type = find_chunk("TYPE");
    const LbgChunkDisk *c_strp = find_chunk("STRP");
    const LbgChunkDisk *c_node = find_chunk("NODE");
    const LbgChunkDisk *c_pins = find_chunk("PINS");
    const LbgChunkDisk *c_edge = find_chunk("EDGE");
    if (!c_type || !c_strp || !c_node || !c_pins || !c_edge)
      return au::fail(LbgError::MissingChunk);

    Vec<u8> tmp_type, tmp_strp, tmp_node, tmp_pins, tmp_edge;
    auto r_type = decode_chunk(*c_type, bytes, tmp_type);
    if (r_type.is_err())
      return au::fail(r_type.unwrap_err());
    auto r_strp = decode_chunk(*c_strp, bytes, tmp_strp);
    if (r_strp.is_err())
      return au::fail(r_strp.unwrap_err());
    auto r_node = decode_chunk(*c_node, bytes, tmp_node);
    if (r_node.is_err())
      return au::fail(r_node.unwrap_err());
    auto r_pins = decode_chunk(*c_pins, bytes, tmp_pins);
    if (r_pins.is_err())
      return au::fail(r_pins.unwrap_err());
    auto r_edge = decode_chunk(*c_edge, bytes, tmp_edge);
    if (r_edge.is_err())
      return au::fail(r_edge.unwrap_err());

    const Span<const u8> s_type = r_type.unwrap();
    const Span<const u8> s_strp = r_strp.unwrap();
    const Span<const u8> s_node = r_node.unwrap();
    const Span<const u8> s_pins = r_pins.unwrap();
    const Span<const u8> s_edge = r_edge.unwrap();

    const u32 N = hdr.node_count;
    const u32 P = hdr.pin_count;
    const u32 E = hdr.edge_count;
    const u32 T = hdr.pin_type_count;

    const u64 exp_type_bytes = static_cast<u64>(T) * sizeof(LbgPinTypeDisk);
    const u64 exp_node_bytes = static_cast<u64>(N) * (2ull * sizeof(f32) + 3ull * sizeof(u32)) +
                               align4_u64(static_cast<u64>(N) * sizeof(u16)) +
                               align4_u64(static_cast<u64>(N) * sizeof(u8)) +
                               static_cast<u64>(N) * (3ull * sizeof(LbgStrSliceDisk));
    const u64 exp_pins_bytes = align4_u64(static_cast<u64>(P) * sizeof(u16)) +
                               align4_u64(static_cast<u64>(P) * sizeof(u8)) +
                               static_cast<u64>(P) * (sizeof(u32) + 2ull * sizeof(LbgStrSliceDisk));
    const u64 exp_edge_bytes = static_cast<u64>(E) * (4ull * sizeof(u32));

    if (static_cast<u64>(s_type.size()) != exp_type_bytes || static_cast<u64>(s_node.size()) != exp_node_bytes ||
        static_cast<u64>(s_pins.size()) != exp_pins_bytes || static_cast<u64>(s_edge.size()) != exp_edge_bytes)
    {
      return au::fail(LbgError::BadChunk);
    }

    // Parse & validate TYPE
    Vec<LbgPinTypeDisk> lbg_types(T);
    if (T > 0u)
      AU_UNSAFE std::memcpy(lbg_types.data(), s_type.data(), static_cast<usize>(T) * sizeof(LbgPinTypeDisk));
    for (u32 t = 0u; t < T; ++t)
    {
      const LbgStrSliceDisk sl{lbg_types[t].name_offset, lbg_types[t].name_length};
      if (!valid_slice(sl, s_strp.size()))
        return au::fail(LbgError::BadContent);
    }

    // Parse NODE columns
    Vec<f32> nx(N), ny(N);
    Vec<u32> nhdr(N), nflags(N), npstart(N);
    Vec<u16> npcount(N);
    Vec<u8> nvtype(N);
    Vec<LbgStrSliceDisk> nid_sl(N), nname_sl(N), nval_sl(N);
    {
      const u8 *p = s_node.data();
      auto pull = [&](void *dst, usize nbytes, usize pad_align = 1u) {
        if (nbytes > 0u)
          AU_UNSAFE std::memcpy(dst, p, nbytes);
        p += (pad_align > 1u) ? align4_usize(nbytes) : nbytes;
      };
      pull(nx.data(), static_cast<usize>(N) * sizeof(f32));
      pull(ny.data(), static_cast<usize>(N) * sizeof(f32));
      pull(nhdr.data(), static_cast<usize>(N) * sizeof(u32));
      pull(nflags.data(), static_cast<usize>(N) * sizeof(u32));
      pull(npstart.data(), static_cast<usize>(N) * sizeof(u32));
      pull(npcount.data(), static_cast<usize>(N) * sizeof(u16), 4u);
      pull(nvtype.data(), static_cast<usize>(N) * sizeof(u8), 4u);
      pull(nid_sl.data(), static_cast<usize>(N) * sizeof(LbgStrSliceDisk));
      pull(nname_sl.data(), static_cast<usize>(N) * sizeof(LbgStrSliceDisk));
      pull(nval_sl.data(), static_cast<usize>(N) * sizeof(LbgStrSliceDisk));
    }

    // Parse PINS columns
    Vec<u16> ptype(P);
    Vec<u8> pdir(P);
    Vec<u32> pnode(P);
    Vec<LbgStrSliceDisk> pid_sl(P), pname_sl(P);
    {
      const u8 *p = s_pins.data();
      auto pull = [&](void *dst, usize nbytes, usize pad_align = 1u) {
        if (nbytes > 0u)
          AU_UNSAFE std::memcpy(dst, p, nbytes);
        p += (pad_align > 1u) ? align4_usize(nbytes) : nbytes;
      };
      pull(ptype.data(), static_cast<usize>(P) * sizeof(u16), 4u);
      pull(pdir.data(), static_cast<usize>(P) * sizeof(u8), 4u);
      pull(pnode.data(), static_cast<usize>(P) * sizeof(u32));
      pull(pid_sl.data(), static_cast<usize>(P) * sizeof(LbgStrSliceDisk));
      pull(pname_sl.data(), static_cast<usize>(P) * sizeof(LbgStrSliceDisk));
    }

    // Validate NODE & PINS content
    for (u32 pid = 0u; pid < P; ++pid)
    {
      if (!valid_slice(pid_sl[pid], s_strp.size()) || !valid_slice(pname_sl[pid], s_strp.size()))
        return au::fail(LbgError::BadContent);
      if (ptype[pid] >= T || pnode[pid] >= N)
        return au::fail(LbgError::BadContent);
      if (pdir[pid] > static_cast<u8>(PinDirection::Output))
        return au::fail(LbgError::BadContent);
    }

    for (u32 ni = 0u; ni < N; ++ni)
    {
      if (!valid_slice(nid_sl[ni], s_strp.size()) || !valid_slice(nname_sl[ni], s_strp.size()) ||
          !valid_slice(nval_sl[ni], s_strp.size()))
      {
        return au::fail(LbgError::BadContent);
      }
      if (nvtype[ni] > static_cast<u8>(ValueType::String))
        return au::fail(LbgError::BadContent);

      const u32 p0 = npstart[ni];
      const u32 pc = npcount[ni];
      if (p0 > P || pc > P - p0)
        return au::fail(LbgError::BadContent);

      u32 inputs = 0u;
      u32 outputs = 0u;
      for (u32 k = 0u; k < pc; ++k)
      {
        const u32 pid = p0 + k;
        if (pnode[pid] != ni)
          return au::fail(LbgError::BadContent);
        const u16 lbg_t = ptype[pid];
        if ((lbg_types[lbg_t].flags & 3u) == 0u && lbg_types[lbg_t].name_length == 0u)
          return au::fail(LbgError::BadContent);
        if (pdir[pid] == static_cast<u8>(PinDirection::Input))
          ++inputs;
        else
          ++outputs;
      }
      if (inputs > MAX_PINS_PER_SIDE || outputs > MAX_PINS_PER_SIDE)
        return au::fail(LbgError::BadContent);
    }

    // Parse & validate EDGE columns
    Vec<u32> esn(E), esp(E), edn(E), edp(E);
    if (E > 0u)
    {
      const u8 *p = s_edge.data();
      const usize col_bytes = static_cast<usize>(E) * sizeof(u32);
      AU_UNSAFE std::memcpy(esn.data(), p, col_bytes);
      AU_UNSAFE std::memcpy(esp.data(), p + col_bytes, col_bytes);
      AU_UNSAFE std::memcpy(edn.data(), p + 2u * col_bytes, col_bytes);
      AU_UNSAFE std::memcpy(edp.data(), p + 3u * col_bytes, col_bytes);
      for (u32 ei = 0u; ei < E; ++ei)
      {
        if (esn[ei] >= N || edn[ei] >= N || esp[ei] >= P || edp[ei] >= P)
          return au::fail(LbgError::BadContent);
      }
    }

    // Check DuplicateName before mutating m_types or m_graphs
    if (graph_name.empty() || find_graph(graph_name) != INVALID_GRAPH)
      return au::fail(LbgError::DuplicateName);

    // Ensure new types will not overflow TypeRegistry
    u32 new_type_count = 0u;
    for (u32 t = 0u; t < T; ++t)
    {
      if ((lbg_types[t].flags & 3u) != 0u)
        continue;
      const StringView tname = slice_view(s_strp, LbgStrSliceDisk{lbg_types[t].name_offset, lbg_types[t].name_length});
      if (!tname.empty() && m_types.find(tname) == INVALID_PIN_TYPE)
        ++new_type_count;
    }
    if (static_cast<u64>(m_types.count()) + new_type_count > static_cast<u64>(INVALID_PIN_TYPE))
      return au::fail(LbgError::BadContent);

    // Map/register types
    Vec<PinTypeId> type_map(T, INVALID_PIN_TYPE);
    for (u32 t = 0u; t < T; ++t)
    {
      if ((lbg_types[t].flags & 1u) != 0u)
      {
        type_map[t] = EXEC_TYPE;
      }
      else if ((lbg_types[t].flags & 2u) != 0u)
      {
        type_map[t] = ANY_TYPE;
      }
      else
      {
        const StringView tname =
            slice_view(s_strp, LbgStrSliceDisk{lbg_types[t].name_offset, lbg_types[t].name_length});
        if (tname.empty())
          continue;
        PinTypeId mapped = m_types.find(tname);
        if (mapped == INVALID_PIN_TYPE)
          mapped = m_types.add(tname, lbg_types[t].rgba);
        type_map[t] = mapped;
      }
    }

    // Build Graph
    auto g = au::memory::make_box<Graph>(m_types);
    Vec<PinId> pin_remap(P, INVALID_INDEX);
    Vec<PinSpec> node_pins;

    for (u32 ni = 0u; ni < N; ++ni)
    {
      const u32 p0 = npstart[ni];
      const u32 pc = npcount[ni];
      node_pins.clear();
      node_pins.reserve(pc);
      for (u32 k = 0u; k < pc; ++k)
      {
        const u32 pid = p0 + k;
        node_pins.push_back(PinSpec{
            .name = String(slice_view(s_strp, pname_sl[pid])),
            .type = type_map[ptype[pid]],
            .direction = static_cast<PinDirection>(pdir[pid]),
        });
      }

      NodeDesc desc;
      desc.title = slice_view(s_strp, nname_sl[ni]);
      desc.header_rgba = nhdr[ni];
      desc.pins = Span<const PinSpec>(node_pins.data(), node_pins.size());
      desc.value_type = static_cast<ValueType>(nvtype[ni]);
      desc.value = slice_view(s_strp, nval_sl[ni]);
      desc.x = nx[ni];
      desc.y = ny[ni];
      desc.template_id = INVALID_TEMPLATE;
      desc.kind = NodeKind::Builtin;
      desc.symbol = INVALID_SYMBOL;

      const NodeId new_nid = g->add_node(desc).unwrap();
      for (u32 k = 0u; k < pc; ++k)
        pin_remap[p0 + k] = g->node_pin(new_nid, k);
    }

    u32 connected = 0u;
    u32 dropped = 0u;
    for (u32 ei = 0u; ei < E; ++ei)
    {
      const PinId sp = pin_remap[esp[ei]];
      const PinId dp = pin_remap[edp[ei]];
      if (pnode[esp[ei]] != esn[ei] || pnode[edp[ei]] != edn[ei] || sp == INVALID_INDEX || dp == INVALID_INDEX)
      {
        ++dropped;
        continue;
      }
      if (g->connect(sp, dp).is_ok())
        ++connected;
      else
        ++dropped;
    }

    g->scene().finalize();

    const GraphId new_gid = static_cast<GraphId>(m_graphs.size());
    m_graphs.push_back(GraphEntry{
        .name = String(graph_name),
        .kind = GraphKind::Main,
        .symbol = INVALID_SYMBOL,
        .graph = std::move(g),
        .pending = {},
        .loaded = true,
    });

    return LbgImport{
        .graph = new_gid,
        .nodes = N,
        .edges = connected,
        .edges_dropped = dropped,
    };
  }
} // namespace lb
