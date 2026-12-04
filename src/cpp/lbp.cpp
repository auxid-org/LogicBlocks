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

#include <cstdio>
#include <cstring>
#include <utility>

module logicblocks.project;

import logicblocks.lbp_format;

namespace lb
{
  namespace
  {
    struct LbpTypeDisk
    {
      u32 name;
      u32 rgba;
    };
    static_assert(sizeof(LbpTypeDisk) == 8);

    struct LbpParamDisk
    {
      u32 name;
      u32 type;
    };
    static_assert(sizeof(LbpParamDisk) == 8);

    struct LbpCallSiteDisk
    {
      u32 graph;
      u32 node;
    };
    static_assert(sizeof(LbpCallSiteDisk) == 8);

    struct LbpFuncDisk
    {
      u32 name;
      u32 graph;
      u32 entry;
      u32 ret;
      u32 input_count;
      u32 output_count;
      u32 call_site_count;
    };
    static_assert(sizeof(LbpFuncDisk) == 28);

    struct LbpGraphDisk
    {
      u32 name;
      u32 kind;
      u32 symbol;
      u32 node_count;
      u32 pin_count;
      u32 edge_count;
      u64 block_offset;
      u64 block_size;
      u64 block_hash;
    };
    static_assert(sizeof(LbpGraphDisk) == 48);

    struct LbpExtnHeaderDisk
    {
      u32 count;
      u32 reserved;
    };
    static_assert(sizeof(LbpExtnHeaderDisk) == 8);

    struct LbpExtnEntryDisk
    {
      u32 owner;
      u32 reserved;
      u64 size;
    };
    static_assert(sizeof(LbpExtnEntryDisk) == 16);

    struct PendingHeader
    {
      u32 node_count;
      u32 pin_count;
      u32 edge_count;
    };
    static_assert(sizeof(PendingHeader) == 12);

    [[nodiscard]] auto fourcc_eq(const char a[4], const char b[4]) noexcept -> bool
    {
      return a[0] == b[0] && a[1] == b[1] && a[2] == b[2] && a[3] == b[3];
    }


    [[nodiscard]] auto byte_compare(StringView a, StringView b) noexcept -> int
    {
      const usize n = (a.size() < b.size()) ? a.size() : b.size();
      for (usize i = 0u; i < n; ++i)
      {
        const u8 ca = static_cast<u8>(a[i]);
        const u8 cb = static_cast<u8>(b[i]);
        if (ca != cb)
          return (ca < cb) ? -1 : 1;
      }
      if (a.size() == b.size())
        return 0;
      return (a.size() < b.size()) ? -1 : 1;
    }

    constexpr auto align8(usize v) noexcept -> usize
    {
      return (v + 7u) & ~usize(7u);
    }

    auto append_bytes(Vec<u8> &buf, const void *src, usize n) -> void
    {
      if (n == 0u)
        return;
      const usize old = buf.size();
      buf.resize(old + n);
      AU_UNSAFE std::memcpy(buf.data() + old, src, n);
    }

    auto append_u32(Vec<u8> &buf, u32 v) -> void
    {
      append_bytes(buf, &v, sizeof(v));
    }

    [[nodiscard]] auto read_u32_le(const u8 *p) noexcept -> u32
    {
      u32 v = 0u;
      AU_UNSAFE std::memcpy(&v, p, sizeof(v));
      return v;
    }

    struct StringInterner
    {
      Vec<String> strings;
      au::HashMap<String, u32> map;

      StringInterner()
      {
        strings.push_back(String());
      }

      auto intern(StringView sv) -> u32
      {
        if (sv.empty())
          return 0u;
        if (const u32 *existing = map.find(sv))
          return *existing;
        const u32 idx = static_cast<u32>(strings.size());
        String owned(sv);
        strings.push_back(owned);
        map.insert(std::move(owned), idx);
        return idx;
      }

      auto serialize() const -> Vec<u8>
      {
        const u32 count = static_cast<u32>(strings.size());
        Vec<u32> ends(count, 0u);
        u32 total_data = 0u;
        for (u32 i = 0u; i < count; ++i)
        {
          total_data += static_cast<u32>(strings[i].size());
          ends[i] = total_data;
        }

        Vec<u8> out;
        out.reserve(4u + static_cast<usize>(count) * 4u + total_data);
        append_u32(out, count);
        append_bytes(out, ends.data(), static_cast<usize>(count) * sizeof(u32));
        for (u32 i = 0u; i < count; ++i)
        {
          const StringView sv = strings[i];
          if (!sv.empty())
            append_bytes(out, sv.data(), sv.size());
        }
        return out;
      }
    };

    struct GraphRemap
    {
      Vec<u32> node_remap;
      Vec<u32> pin_remap;
      Vec<NodeId> live_nodes;
      Vec<EdgeId> live_edges;
      u32 live_pin_count = 0u;
    };

    auto build_graph_remap(const Graph &g) -> GraphRemap
    {
      GraphRemap r;
      const u32 nc = g.node_count();
      const u32 pc = g.pin_count();
      const u32 ec = g.edge_count();
      r.node_remap.assign(nc, INVALID_INDEX);
      r.pin_remap.assign(pc, INVALID_INDEX);
      r.live_nodes.reserve(g.live_node_count());
      r.live_edges.reserve(g.live_edge_count());

      for (u32 nid = 0u; nid < nc; ++nid)
      {
        if (g.is_proxy_node(nid) || g.node_state(nid) == RecordState::Removed)
          continue;
        const u32 new_nid = static_cast<u32>(r.live_nodes.size());
        r.node_remap[nid] = new_nid;
        r.live_nodes.push_back(nid);

        const u32 npc = g.node_pin_count(nid);
        for (u32 k = 0u; k < npc; ++k)
        {
          const PinId old_pid = g.node_pin(nid, k);
          if (old_pid < pc)
            r.pin_remap[old_pid] = r.live_pin_count++;
        }
      }

      for (u32 eid = 0u; eid < ec; ++eid)
      {
        if (!g.is_proxy_edge(eid) && g.edge_state(eid) != RecordState::Removed)
          r.live_edges.push_back(eid);
      }
      return r;
    }

    auto append_escaped_string(String &out, StringView sv) -> void
    {
      out.push_back('"');
      for (const char ch : sv)
      {
        const u8 b = static_cast<u8>(ch);
        if (b == '\\')
          out.append("\\\\");
        else if (b == '"')
          out.append("\\\"");
        else if (b == '\n')
          out.append("\\n");
        else if (b < 0x20u)
        {
          char esc[5];
          const int n = std::snprintf(esc, sizeof(esc), "\\x%02X", static_cast<unsigned>(b));
          if (n > 0)
            out.append(StringView(esc, static_cast<usize>(n)));
        }
        else
          out.push_back(ch);
      }
      out.push_back('"');
    }

    auto append_u32_dec(String &out, u32 v) -> void
    {
      char buf[16];
      const int n = std::snprintf(buf, sizeof(buf), "%u", static_cast<unsigned>(v));
      if (n > 0)
        out.append(StringView(buf, static_cast<usize>(n)));
    }

    auto append_u64_dec(String &out, u64 v) -> void
    {
      char buf[32];
      const int n = std::snprintf(buf, sizeof(buf), "%llu", static_cast<unsigned long long>(v));
      if (n > 0)
        out.append(StringView(buf, static_cast<usize>(n)));
    }

    auto append_hex32(String &out, u32 v) -> void
    {
      char buf[16];
      const int n = std::snprintf(buf, sizeof(buf), "%08X", static_cast<unsigned>(v));
      if (n > 0)
        out.append(StringView(buf, static_cast<usize>(n)));
    }

    auto append_hex64(String &out, u64 v) -> void
    {
      char buf[24];
      const int n = std::snprintf(buf, sizeof(buf), "%016llX", static_cast<unsigned long long>(v));
      if (n > 0)
        out.append(StringView(buf, static_cast<usize>(n)));
    }

    auto append_float(String &out, f32 v) -> void
    {
      char buf[32];
      const int n = std::snprintf(buf, sizeof(buf), "%g", static_cast<double>(v));
      if (n > 0)
        out.append(StringView(buf, static_cast<usize>(n)));
    }

    [[nodiscard]] auto node_kind_label(NodeKind kind) noexcept -> StringView
    {
      switch (kind)
      {
      case NodeKind::Builtin:
        return "builtin";
      case NodeKind::Call:
        return "call";
      case NodeKind::Entry:
        return "entry";
      case NodeKind::Return:
        return "return";
      case NodeKind::Group:
        return "group";
      }
      return "builtin";
    }

    [[nodiscard]] auto value_type_label(ValueType vt) noexcept -> StringView
    {
      switch (vt)
      {
      case ValueType::None:
        return "";
      case ValueType::Boolean:
        return "boolean";
      case ValueType::Integer:
        return "integer";
      case ValueType::Float:
        return "float";
      case ValueType::String:
        return "string";
      }
      return "";
    }

    struct ParsedType
    {
      String name;
      u32 rgba = 0u;
    };

    struct ParsedGraphBlock
    {
      Vec<LbpNode> nodes;
      Vec<LbpPin> pins;
      Vec<LbpEdge> edges;
    };

    struct ParsedGraphMeta
    {
      String name;
      GraphKind kind = GraphKind::Main;
      SymbolId symbol = INVALID_SYMBOL;
      u32 node_count = 0u;
      u32 pin_count = 0u;
      u32 edge_count = 0u;
      u64 block_offset = 0u;
      u64 block_size = 0u;
      u64 block_hash = 0u;
      ParsedGraphBlock block;
      String key;
      String folder;
      usize grup_start = 0u;
      usize grup_end = 0u;
      usize keys_start = 0u;
      usize keys_end = 0u;
    };

    struct ParsedFunction
    {
      String name;
      Signature sig;
      GraphId graph = INVALID_GRAPH;
      NodeId entry = INVALID_INDEX;
      NodeId ret = INVALID_INDEX;
      Vec<CallSite> call_sites;
    };

    [[nodiscard]] auto is_types_compatible(PinTypeId a, PinTypeId b, u32 type_count) noexcept -> bool
    {
      if (a >= type_count || b >= type_count)
        return false;
      if (a == EXEC_TYPE || b == EXEC_TYPE)
        return a == EXEC_TYPE && b == EXEC_TYPE;
      return a == b || a == ANY_TYPE || b == ANY_TYPE;
    }

    [[nodiscard]] auto check_signature_params(Span<const Param> params, u32 type_count) -> bool
    {
      for (usize i = 0u; i < params.size(); ++i)
      {
        if (params[i].type >= type_count || params[i].type == EXEC_TYPE)
          return false;
        const StringView ni = params[i].name;
        for (usize j = i + 1u; j < params.size(); ++j)
        {
          const StringView nj = params[j].name;
          if (ni == nj)
            return false;
        }
      }
      return true;
    }

    [[nodiscard]] auto pin_matches(const LbpPin &lp, Span<const String> strings, PinDirection dir, StringView name,
                                   PinTypeId type) noexcept -> bool
    {
      if (lp.direction != static_cast<u8>(dir) || lp.type != type)
        return false;
      const StringView actual = strings[lp.name];
      return actual == name;
    }

    [[nodiscard]] auto node_pins_slice(const ParsedGraphBlock &blk, NodeId nid, u32 &out_start, u16 &out_count) noexcept
        -> bool
    {
      if (nid >= blk.nodes.size())
        return false;
      u32 start = 0u;
      for (u32 i = 0u; i < nid; ++i)
        start += blk.nodes[i].pin_count;
      out_start = start;
      out_count = blk.nodes[nid].pin_count;
      return true;
    }

    auto decode_block_into_graph(Graph &g, const NodeLibrary &library, Span<const String> strings,
                                 u32 node_count, u32 pin_count, u32 edge_count, Span<const u8> block,
                                 Span<const u8> grup_entry, Span<const u8> keys_entry) -> void
    {
      const u8 *nodes_ptr = block.data();
      const u8 *pins_ptr = nodes_ptr + static_cast<usize>(node_count) * sizeof(LbpNode);
      const u8 *edges_ptr = pins_ptr + static_cast<usize>(pin_count) * sizeof(LbpPin);

      u32 pin_cursor = 0u;
      Vec<PinSpec> pins;
      for (u32 ni = 0u; ni < node_count; ++ni)
      {
        LbpNode ln{};
        AU_UNSAFE std::memcpy(&ln, nodes_ptr + static_cast<usize>(ni) * sizeof(LbpNode), sizeof(ln));

        pins.clear();
        pins.reserve(ln.pin_count);
        for (u32 k = 0u; k < ln.pin_count; ++k)
        {
          LbpPin lp{};
          AU_UNSAFE std::memcpy(&lp, pins_ptr + static_cast<usize>(pin_cursor + k) * sizeof(LbpPin), sizeof(lp));
          pins.push_back(PinSpec{
              .name = String(strings[lp.name]),
              .type = lp.type,
              .direction = static_cast<PinDirection>(lp.direction),
          });
        }
        pin_cursor += ln.pin_count;

        TemplateId tid = INVALID_TEMPLATE;
        if (ln.template_name != 0u)
        {
          const StringView tname = strings[ln.template_name];
          tid = library.find(tname);
        }

        NodeDesc desc;
        desc.title = strings[ln.title];
        desc.header_rgba = ln.header_rgba;
        desc.pins = Span<const PinSpec>(pins.data(), pins.size());
        desc.value_type = static_cast<ValueType>(ln.value_type);
        desc.value = strings[ln.value];
        desc.x = ln.x;
        desc.y = ln.y;
        desc.template_id = tid;
        if (const NodeTemplate *tmpl = library.get(tid))
          desc.style = tmpl->style;
        desc.kind = static_cast<NodeKind>(ln.kind);
        desc.symbol = ln.symbol;

        const NodeId nid = g.add_node(desc).unwrap();
        if (desc.value_type != ValueType::None)
          (void)g.set_value(nid, desc.value);
      }

      if (!keys_entry.empty())
      {
        const u32 node_key_count = read_u32_le(keys_entry.data());
        for (u32 ni = 0u; ni < node_key_count; ++ni)
        {
          const u32 key_idx = read_u32_le(keys_entry.data() + 4u + static_cast<usize>(ni) * 4u);
          if (key_idx != 0u)
            (void)g.set_node_key(ni, strings[key_idx]);
        }
      }

      for (u32 ei = 0u; ei < edge_count; ++ei)
      {
        LbpEdge le{};
        AU_UNSAFE std::memcpy(&le, edges_ptr + static_cast<usize>(ei) * sizeof(LbpEdge), sizeof(le));
        (void)g.connect(le.source, le.target);
      }

      if (!grup_entry.empty())
      {
        const u32 group_count = read_u32_le(grup_entry.data());
        usize pos = 4u;
        Vec<NodeId> members;
        for (u32 gi = 0u; gi < group_count; ++gi)
        {
          const u32 title_idx = read_u32_le(grup_entry.data() + pos);
          const u32 collapsed = read_u32_le(grup_entry.data() + pos + 4u);
          const u32 member_count = read_u32_le(grup_entry.data() + pos + 8u);
          pos += 12u;
          members.resize(member_count);
          for (u32 mi = 0u; mi < member_count; ++mi)
          {
            members[mi] = read_u32_le(grup_entry.data() + pos);
            pos += 4u;
          }
          const GroupId gid =
              g.add_group(Span<const NodeId>(members.data(), members.size()), strings[title_idx]).unwrap();
          if (collapsed != 0u)
            (void)g.collapse(gid);
        }
      }

      g.scene().finalize();
    }
  } // namespace

  auto Project::save(Vec<u8> &out) -> void
  {
    out.clear();

    const u32 gcount = static_cast<u32>(m_graphs.size());
    for (u32 gid = 0u; gid < gcount; ++gid)
      ensure_loaded(gid);

    Vec<GraphRemap> remaps(gcount);
    for (u32 gid = 0u; gid < gcount; ++gid)
      remaps[gid] = build_graph_remap(*m_graphs[gid].graph);

    StringInterner interner;

    // 1. TYPE section
    Vec<u8> type_sec;
    const u32 tcount = m_types.count();
    type_sec.reserve(4u + static_cast<usize>(tcount) * sizeof(LbpTypeDisk));
    append_u32(type_sec, tcount);
    for (u32 tid = 0u; tid < tcount; ++tid)
    {
      const PinTypeId id = static_cast<PinTypeId>(tid);
      const LbpTypeDisk rec{
          .name = interner.intern(m_types.name(id)),
          .rgba = m_types.color(id),
      };
      append_bytes(type_sec, &rec, sizeof(rec));
    }

    // 2. FUNC section
    Vec<u8> func_sec;
    const u32 fcount = static_cast<u32>(m_functions.size());
    append_u32(func_sec, fcount);
    for (u32 sym = 0u; sym < fcount; ++sym)
    {
      const FunctionEntry &fn = m_functions[sym];
      const GraphRemap &fg_remap = remaps[fn.graph];

      Vec<LbpCallSiteDisk> live_calls;
      live_calls.reserve(fn.call_sites.size());
      for (const CallSite &site : fn.call_sites)
      {
        const Graph &cg = *m_graphs[site.graph].graph;
        if (!cg.is_proxy_node(site.node) && cg.node_state(site.node) != RecordState::Removed)
        {
          live_calls.push_back(LbpCallSiteDisk{
              .graph = site.graph,
              .node = remaps[site.graph].node_remap[site.node],
          });
        }
      }

      const StringView fn_name = fn.name;
      const LbpFuncDisk frec{
          .name = interner.intern(fn_name),
          .graph = fn.graph,
          .entry = fg_remap.node_remap[fn.entry],
          .ret = fg_remap.node_remap[fn.ret],
          .input_count = static_cast<u32>(fn.signature.inputs.size()),
          .output_count = static_cast<u32>(fn.signature.outputs.size()),
          .call_site_count = static_cast<u32>(live_calls.size()),
      };
      append_bytes(func_sec, &frec, sizeof(frec));

      for (const Param &p : fn.signature.inputs)
      {
        const StringView pname = p.name;
        const LbpParamDisk prec{.name = interner.intern(pname), .type = p.type};
        append_bytes(func_sec, &prec, sizeof(prec));
      }
      for (const Param &p : fn.signature.outputs)
      {
        const StringView pname = p.name;
        const LbpParamDisk prec{.name = interner.intern(pname), .type = p.type};
        append_bytes(func_sec, &prec, sizeof(prec));
      }
      if (!live_calls.empty())
        append_bytes(func_sec, live_calls.data(), live_calls.size() * sizeof(LbpCallSiteDisk));
    }

    // 3. GRPH & GBLK sections
    Vec<u8> grph_sec;
    Vec<u8> gblk_sec;
    grph_sec.reserve(4u + static_cast<usize>(gcount) * sizeof(LbpGraphDisk));
    append_u32(grph_sec, gcount);

    for (u32 gid = 0u; gid < gcount; ++gid)
    {
      const GraphEntry &ge = m_graphs[gid];
      const Graph &g = *ge.graph;
      const GraphRemap &rm = remaps[gid];

      const u32 ncount = static_cast<u32>(rm.live_nodes.size());
      const u32 pcount = rm.live_pin_count;
      const u32 ecount = static_cast<u32>(rm.live_edges.size());
      const usize block_bytes = static_cast<usize>(ncount) * sizeof(LbpNode) +
                                static_cast<usize>(pcount) * sizeof(LbpPin) +
                                static_cast<usize>(ecount) * sizeof(LbpEdge);

      Vec<u8> block;
      block.reserve(block_bytes);

      for (const NodeId old_nid : rm.live_nodes)
      {
        u32 tmpl_str = 0u;
        const TemplateId tid = g.node_template(old_nid);
        if (tid != INVALID_TEMPLATE)
        {
          if (const NodeTemplate *tmpl = m_library.get(tid))
          {
            const StringView tname = tmpl->name;
            tmpl_str = interner.intern(tname);
          }
        }

        const LbpNode ln{
            .x = g.node_rect(old_nid).min_x,
            .y = g.node_rect(old_nid).min_y,
            .title = interner.intern(g.node_title(old_nid)),
            .template_name = tmpl_str,
            .value = interner.intern(g.node_value(old_nid)),
            .header_rgba = g.scene().cards[old_nid].header_rgba,
            .symbol = g.node_symbol(old_nid),
            .pin_count = static_cast<u16>(g.node_pin_count(old_nid)),
            .kind = static_cast<u8>(g.node_kind(old_nid)),
            .value_type = static_cast<u8>(g.node_value_type(old_nid)),
        };
        append_bytes(block, &ln, sizeof(ln));
      }

      for (const NodeId old_nid : rm.live_nodes)
      {
        const u32 npc = g.node_pin_count(old_nid);
        for (u32 k = 0u; k < npc; ++k)
        {
          const PinId old_pid = g.node_pin(old_nid, k);
          const LbpPin lp{
              .name = interner.intern(g.pin_name(old_pid)),
              .type = g.pin_type(old_pid),
              .direction = static_cast<u8>(g.pin_direction(old_pid)),
              .reserved = 0u,
          };
          append_bytes(block, &lp, sizeof(lp));
        }
      }

      for (const EdgeId old_eid : rm.live_edges)
      {
        const LbpEdge le{
            .source = rm.pin_remap[g.edge_source(old_eid)],
            .target = rm.pin_remap[g.edge_target(old_eid)],
        };
        append_bytes(block, &le, sizeof(le));
      }

      const u64 block_offset = static_cast<u64>(gblk_sec.size());
      const u64 block_size = static_cast<u64>(block.size());
      const u64 block_hash = lbp_hash(Span<const u8>(block.data(), block.size()));
      if (!block.empty())
        append_bytes(gblk_sec, block.data(), block.size());

      const StringView gname = ge.name;
      const LbpGraphDisk grec{
          .name = interner.intern(gname),
          .kind = static_cast<u32>(ge.kind),
          .symbol = ge.symbol,
          .node_count = ncount,
          .pin_count = pcount,
          .edge_count = ecount,
          .block_offset = block_offset,
          .block_size = block_size,
          .block_hash = block_hash,
      };
      append_bytes(grph_sec, &grec, sizeof(grec));
    }

    // 4. Optional GRUP section (before STRS so saved group titles are interned)
    bool has_groups_to_save = false;
    for (u32 gid = 0u; gid < gcount && !has_groups_to_save; ++gid)
    {
      const Graph &g = *m_graphs[gid].graph;
      const GraphRemap &rm = remaps[gid];
      const u32 gc = g.group_count();
      for (u32 grp = 0u; grp < gc; ++grp)
      {
        if (g.is_group_dissolved(grp))
          continue;
        for (NodeId m : g.group_members(grp))
        {
          if (m < rm.node_remap.size() && rm.node_remap[m] != INVALID_INDEX)
          {
            has_groups_to_save = true;
            break;
          }
        }
        if (has_groups_to_save)
          break;
      }
    }

    Vec<u8> grup_sec;
    if (has_groups_to_save)
    {
      append_u32(grup_sec, gcount);
      Vec<u32> members;
      for (u32 gid = 0u; gid < gcount; ++gid)
      {
        const Graph &g = *m_graphs[gid].graph;
        const GraphRemap &rm = remaps[gid];
        const u32 gc = g.group_count();
        const usize count_pos = grup_sec.size();
        append_u32(grup_sec, 0u);
        u32 saved_count = 0u;
        for (u32 grp = 0u; grp < gc; ++grp)
        {
          if (g.is_group_dissolved(grp))
            continue;
          members.clear();
          for (NodeId m : g.group_members(grp))
          {
            if (m < rm.node_remap.size() && rm.node_remap[m] != INVALID_INDEX)
              members.push_back(rm.node_remap[m]);
          }
          if (members.empty())
            continue;
          ++saved_count;
          append_u32(grup_sec, interner.intern(g.group_title(grp)));
          append_u32(grup_sec, g.is_group_collapsed(grp) ? 1u : 0u);
          append_u32(grup_sec, static_cast<u32>(members.size()));
          append_bytes(grup_sec, members.data(), members.size() * sizeof(u32));
        }
        AU_UNSAFE std::memcpy(grup_sec.data() + count_pos, &saved_count, sizeof(saved_count));
      }
    }

    // 5. Optional EXTN section (before STRS so extension owners are interned)
    Vec<u8> extn_sec;
    if (!m_extensions.empty())
    {
      const LbpExtnHeaderDisk ehdr{
          .count = static_cast<u32>(m_extensions.size()),
          .reserved = 0u,
      };
      append_bytes(extn_sec, &ehdr, sizeof(ehdr));

      for (const ExtensionEntry &ext : m_extensions)
      {
        const StringView owner_sv = ext.owner;
        const LbpExtnEntryDisk rec{
            .owner = interner.intern(owner_sv),
            .reserved = 0u,
            .size = static_cast<u64>(ext.bytes.size()),
        };
        append_bytes(extn_sec, &rec, sizeof(rec));
      }

      for (usize i = 0u; i < m_extensions.size(); ++i)
      {
        if (i > 0u)
        {
          const usize padded = align8(extn_sec.size());
          if (padded > extn_sec.size())
            extn_sec.resize(padded, 0u);
        }
        const Vec<u8> &payload = m_extensions[i].bytes;
        if (!payload.empty())
          append_bytes(extn_sec, payload.data(), payload.size());
      }
    }

    // 6. Optional KEYS section (before STRS so host keys are interned)
    bool has_keys_to_save = false;
    Vec<u8> graph_has_node_keys(gcount, 0u);
    for (u32 gid = 0u; gid < gcount; ++gid)
    {
      if (!m_graphs[gid].key.empty())
        has_keys_to_save = true;
      const Graph &g = *m_graphs[gid].graph;
      for (const NodeId old_nid : remaps[gid].live_nodes)
      {
        if (!g.node_key(old_nid).empty())
        {
          graph_has_node_keys[gid] = 1u;
          has_keys_to_save = true;
          break;
        }
      }
    }

    Vec<u8> keys_sec;
    if (has_keys_to_save)
    {
      append_u32(keys_sec, gcount);
      for (u32 gid = 0u; gid < gcount; ++gid)
      {
        const GraphEntry &ge = m_graphs[gid];
        const Graph &g = *ge.graph;
        const GraphRemap &rm = remaps[gid];

        const StringView gkey = ge.key;
        append_u32(keys_sec, interner.intern(gkey));

        if (graph_has_node_keys[gid] != 0u)
        {
          const u32 ncount = static_cast<u32>(rm.live_nodes.size());
          append_u32(keys_sec, ncount);
          for (const NodeId old_nid : rm.live_nodes)
            append_u32(keys_sec, interner.intern(g.node_key(old_nid)));
        }
        else
        {
          append_u32(keys_sec, 0u);
        }
      }
    }

    // 7. Optional FLDR section (before STRS so graph folders are interned)
    bool has_folders_to_save = false;
    for (u32 gid = 0u; gid < gcount; ++gid)
    {
      if (!m_graphs[gid].folder.empty())
      {
        has_folders_to_save = true;
        break;
      }
    }

    Vec<u8> fldr_sec;
    if (has_folders_to_save)
    {
      fldr_sec.reserve(4u + static_cast<usize>(gcount) * 4u);
      append_u32(fldr_sec, gcount);
      for (u32 gid = 0u; gid < gcount; ++gid)
      {
        const StringView gfolder = m_graphs[gid].folder;
        append_u32(fldr_sec, interner.intern(gfolder));
      }
    }

    // 8. STRS section (now all strings have been interned)
    Vec<u8> strs_sec = interner.serialize();

    struct OutSection
    {
      char fourcc[4];
      const Vec<u8> *data;
    };
    Vec<OutSection> out_sections;
    out_sections.reserve(LBP_MAX_SECTION_COUNT);
    out_sections.push_back({{'S', 'T', 'R', 'S'}, &strs_sec});
    out_sections.push_back({{'T', 'Y', 'P', 'E'}, &type_sec});
    out_sections.push_back({{'F', 'U', 'N', 'C'}, &func_sec});
    out_sections.push_back({{'G', 'R', 'P', 'H'}, &grph_sec});
    out_sections.push_back({{'G', 'B', 'L', 'K'}, &gblk_sec});
    if (has_groups_to_save)
      out_sections.push_back({{'G', 'R', 'U', 'P'}, &grup_sec});
    if (!m_extensions.empty())
      out_sections.push_back({{'E', 'X', 'T', 'N'}, &extn_sec});
    if (has_keys_to_save)
      out_sections.push_back({{'K', 'E', 'Y', 'S'}, &keys_sec});
    if (has_folders_to_save)
      out_sections.push_back({{'F', 'L', 'D', 'R'}, &fldr_sec});

    const u32 sec_count = static_cast<u32>(out_sections.size());
    const usize dir_offset = sizeof(LbpHeader);
    const usize dir_bytes = static_cast<usize>(sec_count) * sizeof(LbpSection);
    usize cursor = align8(dir_offset + dir_bytes);

    LbpSection dir[LBP_MAX_SECTION_COUNT]{};
    for (u32 i = 0u; i < sec_count; ++i)
    {
      const Vec<u8> &sec = *out_sections[i].data;
      dir[i] = LbpSection{
          .fourcc = {out_sections[i].fourcc[0], out_sections[i].fourcc[1], out_sections[i].fourcc[2],
                     out_sections[i].fourcc[3]},
          .reserved = 0u,
          .offset = static_cast<u64>(cursor),
          .size = static_cast<u64>(sec.size()),
          .hash = lbp_hash(Span<const u8>(sec.data(), sec.size())),
      };
      cursor = align8(cursor + sec.size());
    }

    out.assign(cursor, 0u);
    for (u32 i = 0u; i < sec_count; ++i)
    {
      const Vec<u8> &sec = *out_sections[i].data;
      if (!sec.empty())
        AU_UNSAFE std::memcpy(out.data() + dir[i].offset, sec.data(), sec.size());
    }
    AU_UNSAFE std::memcpy(out.data() + dir_offset, dir, dir_bytes);

    const u64 dir_hash = lbp_hash(Span<const u8>(out.data() + dir_offset, dir_bytes));
    const LbpHeader hdr{
        .magic = {'L', 'B', 'P', '1'},
        .version_major = LBP_VERSION_MAJOR,
        .version_minor = LBP_VERSION_MINOR,
        .section_count = sec_count,
        .flags = 0u,
        .file_size = static_cast<u64>(out.size()),
        .directory_hash = dir_hash,
        .reserved = {0u, 0u, 0u, 0u},
    };
    AU_UNSAFE std::memcpy(out.data(), &hdr, sizeof(hdr));
  }

  auto Project::load(Span<const u8> bytes, bool lazy, Span<const NodeTemplate> host_templates)
      -> au::ResultT<au::memory::Box<Project>, LoadError>
  {
    // 1. Header checks
    if (bytes.size() < sizeof(LbpHeader))
      return au::fail(LoadError::TooSmall);

    LbpHeader hdr{};
    AU_UNSAFE std::memcpy(&hdr, bytes.data(), sizeof(hdr));

    if (!fourcc_eq(hdr.magic, LBP_MAGIC))
      return au::fail(LoadError::BadMagic);
    if (hdr.version_major != LBP_VERSION_MAJOR)
      return au::fail(LoadError::UnsupportedVersion);
    if (hdr.file_size != static_cast<u64>(bytes.size()))
      return au::fail(LoadError::SizeMismatch);

    // 2. Directory checks
    if (hdr.section_count < LBP_REQUIRED_SECTION_COUNT || hdr.section_count > LBP_MAX_SECTION_COUNT)
      return au::fail(LoadError::BadDirectory);

    const u32 sec_count = hdr.section_count;
    const usize dir_offset = sizeof(LbpHeader);
    const u64 dir_bytes_u64 = static_cast<u64>(sec_count) * sizeof(LbpSection);
    if (dir_bytes_u64 > bytes.size() - dir_offset)
      return au::fail(LoadError::BadDirectory);

    const usize dir_bytes = static_cast<usize>(dir_bytes_u64);
    if (lbp_hash(Span<const u8>(bytes.data() + dir_offset, dir_bytes)) != hdr.directory_hash)
      return au::fail(LoadError::BadDirectory);

    LbpSection dir[LBP_MAX_SECTION_COUNT]{};
    AU_UNSAFE std::memcpy(dir, bytes.data() + dir_offset, dir_bytes);

    const char required_fourccs[LBP_REQUIRED_SECTION_COUNT][4] = {
        {'S', 'T', 'R', 'S'},
        {'T', 'Y', 'P', 'E'},
        {'F', 'U', 'N', 'C'},
        {'G', 'R', 'P', 'H'},
        {'G', 'B', 'L', 'K'},
    };
    const char known_optional_fourccs[4][4] = {
        {'G', 'R', 'U', 'P'},
        {'E', 'X', 'T', 'N'},
        {'K', 'E', 'Y', 'S'},
        {'F', 'L', 'D', 'R'},
    };
    constexpr u32 OPT_NONE = ~0u;
    u32 opt_indices[4] = {OPT_NONE, OPT_NONE, OPT_NONE, OPT_NONE};
    u32 next_known_opt = 0u;

    for (u32 i = 0u; i < sec_count; ++i)
    {
      if (i < LBP_REQUIRED_SECTION_COUNT)
      {
        if (!fourcc_eq(dir[i].fourcc, required_fourccs[i]))
          return au::fail(LoadError::BadDirectory);
      }
      else
      {
        for (u32 r = 0u; r < LBP_REQUIRED_SECTION_COUNT; ++r)
        {
          if (fourcc_eq(dir[i].fourcc, required_fourccs[r]))
            return au::fail(LoadError::BadDirectory);
        }
        for (u32 k = 0u; k < 4u; ++k)
        {
          if (fourcc_eq(dir[i].fourcc, known_optional_fourccs[k]))
          {
            if (k < next_known_opt)
              return au::fail(LoadError::BadDirectory);
            opt_indices[k] = i;
            next_known_opt = k + 1u;
            break;
          }
        }
      }
      if (dir[i].offset > bytes.size() || dir[i].size > bytes.size() - dir[i].offset)
        return au::fail(LoadError::BadDirectory);
    }

    const bool has_grup = (opt_indices[0] != OPT_NONE);
    const bool has_extn = (opt_indices[1] != OPT_NONE);
    const bool has_keys = (opt_indices[2] != OPT_NONE);
    const bool has_fldr = (opt_indices[3] != OPT_NONE);

    // 3. Section hashes
    Span<const u8> sec_spans[LBP_MAX_SECTION_COUNT];
    for (u32 i = 0u; i < sec_count; ++i)
    {
      sec_spans[i] = Span<const u8>(bytes.data() + static_cast<usize>(dir[i].offset), static_cast<usize>(dir[i].size));
      if (lbp_hash(sec_spans[i]) != dir[i].hash)
        return au::fail(LoadError::BadHash);
    }

    // 4. STRS validation & decode
    const Span<const u8> strs_span = sec_spans[0];
    if (strs_span.size() < 4u)
      return au::fail(LoadError::BadStrings);
    const u32 str_count = read_u32_le(strs_span.data());
    if (str_count == 0u)
      return au::fail(LoadError::BadStrings);
    const u64 ends_bytes_u64 = 4ull + static_cast<u64>(str_count) * 4ull;
    if (ends_bytes_u64 > strs_span.size())
      return au::fail(LoadError::BadStrings);

    const usize data_off = static_cast<usize>(ends_bytes_u64);
    const usize data_size = strs_span.size() - data_off;
    Vec<String> strings;
    strings.reserve(str_count);
    u32 prev_end = 0u;
    for (u32 i = 0u; i < str_count; ++i)
    {
      const u32 end = read_u32_le(strs_span.data() + 4u + static_cast<usize>(i) * 4u);
      if (i == 0u && end != 0u)
        return au::fail(LoadError::BadStrings);
      if (end < prev_end)
        return au::fail(LoadError::BadStrings);
      if (static_cast<usize>(end) > data_size)
        return au::fail(LoadError::BadStrings);
      const char *str_ptr = reinterpret_cast<const char *>(strs_span.data() + data_off + prev_end);
      strings.push_back(String(str_ptr, static_cast<usize>(end - prev_end)));
      prev_end = end;
    }
    if (prev_end != data_size)
      return au::fail(LoadError::BadStrings);

    const Span<const String> str_view(strings.data(), strings.size());

    // 5. TYPE validation & decode
    const Span<const u8> type_span = sec_spans[1];
    if (type_span.size() < 4u)
      return au::fail(LoadError::BadTypes);
    const u32 type_count = read_u32_le(type_span.data());
    if (type_count < 2u || type_count >= static_cast<u32>(INVALID_PIN_TYPE))
      return au::fail(LoadError::BadTypes);
    if (4ull + static_cast<u64>(type_count) * sizeof(LbpTypeDisk) != type_span.size())
      return au::fail(LoadError::BadTypes);

    Vec<ParsedType> parsed_types;
    parsed_types.reserve(type_count);
    au::HashMap<String, u32> seen_type_names;
    for (u32 i = 0u; i < type_count; ++i)
    {
      LbpTypeDisk rec{};
      AU_UNSAFE std::memcpy(&rec, type_span.data() + 4u + static_cast<usize>(i) * sizeof(LbpTypeDisk), sizeof(rec));
      if (rec.name >= str_count)
        return au::fail(LoadError::BadTypes);
      const StringView tname = strings[rec.name];
      if (tname.empty())
        return au::fail(LoadError::BadTypes);
      if (i == 0u && tname != "exec")
        return au::fail(LoadError::BadTypes);
      if (i == 1u && tname != "any")
        return au::fail(LoadError::BadTypes);
      if (seen_type_names.contains(tname))
        return au::fail(LoadError::BadTypes);
      seen_type_names.insert(String(tname), i);
      parsed_types.push_back(ParsedType{.name = String(tname), .rgba = rec.rgba});
    }

    // 6. GRPH & GBLK validation & decode
    const Span<const u8> grph_span = sec_spans[3];
    const Span<const u8> gblk_span = sec_spans[4];
    if (grph_span.size() < 4u)
      return au::fail(LoadError::BadGraphs);
    const u32 graph_count = read_u32_le(grph_span.data());
    if (graph_count == 0u)
      return au::fail(LoadError::BadGraphs);
    if (4ull + static_cast<u64>(graph_count) * sizeof(LbpGraphDisk) != grph_span.size())
      return au::fail(LoadError::BadGraphs);

    Vec<ParsedGraphMeta> parsed_graphs;
    parsed_graphs.resize(graph_count);

    // First check block bounds and block hashes across all graphs.
    for (u32 gid = 0u; gid < graph_count; ++gid)
    {
      LbpGraphDisk grec{};
      AU_UNSAFE std::memcpy(&grec, grph_span.data() + 4u + static_cast<usize>(gid) * sizeof(LbpGraphDisk), sizeof(grec));
      if (grec.block_offset > gblk_span.size() || grec.block_size > gblk_span.size() - grec.block_offset)
        return au::fail(LoadError::BadGraphs);

      const Span<const u8> blk(gblk_span.data() + static_cast<usize>(grec.block_offset),
                               static_cast<usize>(grec.block_size));
      if (lbp_hash(blk) != grec.block_hash)
        return au::fail(LoadError::BadHash);

      if (grec.name >= str_count)
        return au::fail(LoadError::BadGraphs);
      const StringView gname = strings[grec.name];
      if (gname.empty())
        return au::fail(LoadError::BadGraphs);
      if (grec.kind > static_cast<u32>(GraphKind::Function))
        return au::fail(LoadError::BadGraphs);

      const GraphKind kind = static_cast<GraphKind>(grec.kind);
      if (gid == MAIN_GRAPH && kind != GraphKind::Main)
        return au::fail(LoadError::BadGraphs);
      if (kind == GraphKind::Main && grec.symbol != INVALID_SYMBOL)
        return au::fail(LoadError::BadGraphs);
      if (kind == GraphKind::Function && grec.symbol == INVALID_SYMBOL)
        return au::fail(LoadError::BadGraphs);

      parsed_graphs[gid].name = String(gname);
      parsed_graphs[gid].kind = kind;
      parsed_graphs[gid].symbol = grec.symbol;
      parsed_graphs[gid].node_count = grec.node_count;
      parsed_graphs[gid].pin_count = grec.pin_count;
      parsed_graphs[gid].edge_count = grec.edge_count;
      parsed_graphs[gid].block_offset = grec.block_offset;
      parsed_graphs[gid].block_size = grec.block_size;
      parsed_graphs[gid].block_hash = grec.block_hash;
    }

    // Check duplicate graph names.
    au::HashMap<String, u32> seen_graph_names;
    for (u32 gid = 0u; gid < graph_count; ++gid)
    {
      const StringView gname = parsed_graphs[gid].name;
      if (seen_graph_names.contains(gname))
        return au::fail(LoadError::BadGraphs);
      seen_graph_names.insert(String(gname), gid);
    }

    // Validate each graph's block content and connectability.
    for (u32 gid = 0u; gid < graph_count; ++gid)
    {
      ParsedGraphMeta &gm = parsed_graphs[gid];
      const u64 expected_size = static_cast<u64>(gm.node_count) * sizeof(LbpNode) +
                                static_cast<u64>(gm.pin_count) * sizeof(LbpPin) +
                                static_cast<u64>(gm.edge_count) * sizeof(LbpEdge);
      if (gm.block_size != expected_size)
        return au::fail(LoadError::BadGraphs);

      const u8 *base = gblk_span.data() + static_cast<usize>(gm.block_offset);
      const u8 *pins_base = base + static_cast<usize>(gm.node_count) * sizeof(LbpNode);
      const u8 *edges_base = pins_base + static_cast<usize>(gm.pin_count) * sizeof(LbpPin);

      gm.block.nodes.resize(gm.node_count);
      if (gm.node_count > 0u)
        AU_UNSAFE std::memcpy(gm.block.nodes.data(), base, static_cast<usize>(gm.node_count) * sizeof(LbpNode));
      gm.block.pins.resize(gm.pin_count);
      if (gm.pin_count > 0u)
        AU_UNSAFE std::memcpy(gm.block.pins.data(), pins_base, static_cast<usize>(gm.pin_count) * sizeof(LbpPin));
      gm.block.edges.resize(gm.edge_count);
      if (gm.edge_count > 0u)
        AU_UNSAFE std::memcpy(gm.block.edges.data(), edges_base, static_cast<usize>(gm.edge_count) * sizeof(LbpEdge));

      u64 pin_sum = 0u;
      for (u32 ni = 0u; ni < gm.node_count; ++ni)
      {
        const LbpNode &ln = gm.block.nodes[ni];
        if (ln.title >= str_count || ln.template_name >= str_count || ln.value >= str_count)
          return au::fail(LoadError::BadGraphs);
        if (ln.kind > static_cast<u8>(NodeKind::Return))
          return au::fail(LoadError::BadGraphs);
        if (ln.value_type > static_cast<u8>(ValueType::String))
          return au::fail(LoadError::BadGraphs);
        const NodeKind nkind = static_cast<NodeKind>(ln.kind);
        if (nkind == NodeKind::Builtin && ln.symbol != INVALID_SYMBOL)
          return au::fail(LoadError::BadGraphs);
        if (nkind != NodeKind::Builtin && ln.symbol == INVALID_SYMBOL)
          return au::fail(LoadError::BadGraphs);
        pin_sum += ln.pin_count;
      }
      if (pin_sum != gm.pin_count)
        return au::fail(LoadError::BadGraphs);

      Vec<NodeId> pin_owner(gm.pin_count, INVALID_INDEX);
      u32 pin_cursor = 0u;
      for (u32 ni = 0u; ni < gm.node_count; ++ni)
      {
        const u16 npc = gm.block.nodes[ni].pin_count;
        u32 inputs = 0u;
        u32 outputs = 0u;
        for (u16 k = 0u; k < npc; ++k)
        {
          const u32 pid = pin_cursor + k;
          const LbpPin &lp = gm.block.pins[pid];
          if (lp.name >= str_count || lp.type >= type_count)
            return au::fail(LoadError::BadGraphs);
          if (lp.direction > static_cast<u8>(PinDirection::Output))
            return au::fail(LoadError::BadGraphs);
          if (lp.direction == static_cast<u8>(PinDirection::Input))
            ++inputs;
          else
            ++outputs;
          pin_owner[pid] = ni;
        }
        if (inputs > MAX_PINS_PER_SIDE || outputs > MAX_PINS_PER_SIDE)
          return au::fail(LoadError::BadGraphs);
        pin_cursor += npc;
      }

      // Simulate Graph::connect rules on all edges.
      Vec<u32> pin_links(gm.pin_count, 0u);
      Vec<Vec<u32>> pin_targets(gm.pin_count);
      for (u32 ei = 0u; ei < gm.edge_count; ++ei)
      {
        const LbpEdge &le = gm.block.edges[ei];
        if (le.source >= gm.pin_count || le.target >= gm.pin_count)
          return au::fail(LoadError::BadGraphs);
        if (pin_owner[le.source] == pin_owner[le.target])
          return au::fail(LoadError::BadGraphs);
        const LbpPin &sp = gm.block.pins[le.source];
        const LbpPin &dp = gm.block.pins[le.target];
        if (sp.direction != static_cast<u8>(PinDirection::Output) ||
            dp.direction != static_cast<u8>(PinDirection::Input))
          return au::fail(LoadError::BadGraphs);
        if (!is_types_compatible(sp.type, dp.type, type_count))
          return au::fail(LoadError::BadGraphs);
        for (const u32 existing_dst : pin_targets[le.source])
        {
          if (existing_dst == le.target)
            return au::fail(LoadError::BadGraphs);
        }
        if (dp.type != EXEC_TYPE && pin_links[le.target] > 0u)
          return au::fail(LoadError::BadGraphs);
        if (sp.type == EXEC_TYPE && pin_links[le.source] > 0u)
          return au::fail(LoadError::BadGraphs);
        pin_targets[le.source].push_back(le.target);
        ++pin_links[le.source];
        ++pin_links[le.target];
      }
    }

    // 7. FUNC validation & decode
    const Span<const u8> func_span = sec_spans[2];
    if (func_span.size() < 4u)
      return au::fail(LoadError::BadFunctions);
    const u32 func_count = read_u32_le(func_span.data());
    Vec<ParsedFunction> parsed_funcs;
    parsed_funcs.reserve(func_count);

    usize fpos = 4u;
    for (u32 sym = 0u; sym < func_count; ++sym)
    {
      if (sizeof(LbpFuncDisk) > func_span.size() - fpos)
        return au::fail(LoadError::BadFunctions);
      LbpFuncDisk frec{};
      AU_UNSAFE std::memcpy(&frec, func_span.data() + fpos, sizeof(frec));
      fpos += sizeof(frec);

      const u64 extra_items =
          static_cast<u64>(frec.input_count) + static_cast<u64>(frec.output_count) + static_cast<u64>(frec.call_site_count);
      const u64 extra_bytes = extra_items * sizeof(LbpParamDisk);
      if (extra_bytes > func_span.size() - fpos)
        return au::fail(LoadError::BadFunctions);

      if (frec.name >= str_count)
        return au::fail(LoadError::BadFunctions);
      const StringView fn_name = strings[frec.name];
      if (fn_name.empty())
        return au::fail(LoadError::BadFunctions);
      if (static_cast<u64>(frec.input_count) + 1ull > MAX_PINS_PER_SIDE ||
          static_cast<u64>(frec.output_count) + 1ull > MAX_PINS_PER_SIDE)
        return au::fail(LoadError::BadFunctions);

      ParsedFunction pf;
      pf.name = String(fn_name);
      pf.graph = frec.graph;
      pf.entry = frec.entry;
      pf.ret = frec.ret;
      pf.sig.inputs.reserve(frec.input_count);
      pf.sig.outputs.reserve(frec.output_count);
      pf.call_sites.reserve(frec.call_site_count);

      for (u32 i = 0u; i < frec.input_count; ++i)
      {
        LbpParamDisk p{};
        AU_UNSAFE std::memcpy(&p, func_span.data() + fpos, sizeof(p));
        fpos += sizeof(p);
        if (p.name >= str_count || p.type >= type_count)
          return au::fail(LoadError::BadFunctions);
        pf.sig.inputs.push_back(Param{.name = String(strings[p.name]), .type = static_cast<PinTypeId>(p.type)});
      }
      for (u32 i = 0u; i < frec.output_count; ++i)
      {
        LbpParamDisk p{};
        AU_UNSAFE std::memcpy(&p, func_span.data() + fpos, sizeof(p));
        fpos += sizeof(p);
        if (p.name >= str_count || p.type >= type_count)
          return au::fail(LoadError::BadFunctions);
        pf.sig.outputs.push_back(Param{.name = String(strings[p.name]), .type = static_cast<PinTypeId>(p.type)});
      }
      for (u32 i = 0u; i < frec.call_site_count; ++i)
      {
        LbpCallSiteDisk cs{};
        AU_UNSAFE std::memcpy(&cs, func_span.data() + fpos, sizeof(cs));
        fpos += sizeof(cs);
        pf.call_sites.push_back(CallSite{.graph = cs.graph, .node = cs.node});
      }

      const Span<const Param> in_span(pf.sig.inputs.data(), pf.sig.inputs.size());
      const Span<const Param> out_span(pf.sig.outputs.data(), pf.sig.outputs.size());
      if (!check_signature_params(in_span, type_count) || !check_signature_params(out_span, type_count))
        return au::fail(LoadError::BadFunctions);

      // Verify function graph.
      if (pf.graph >= graph_count)
        return au::fail(LoadError::BadFunctions);
      const ParsedGraphMeta &fg = parsed_graphs[pf.graph];
      if (fg.kind != GraphKind::Function || fg.symbol != sym)
        return au::fail(LoadError::BadFunctions);
      const StringView fg_name = fg.name;
      if (fg_name != fn_name)
        return au::fail(LoadError::BadFunctions);

      // Verify Entry and Return nodes.
      if (pf.entry >= fg.node_count || pf.ret >= fg.node_count || pf.entry == pf.ret)
        return au::fail(LoadError::BadFunctions);

      {
        const LbpNode &en = fg.block.nodes[pf.entry];
        if (en.kind != static_cast<u8>(NodeKind::Entry) || en.symbol != sym)
          return au::fail(LoadError::BadFunctions);
        u32 pstart = 0u;
        u16 pcnt = 0u;
        (void)node_pins_slice(fg.block, pf.entry, pstart, pcnt);
        if (pcnt != 1u + frec.input_count)
          return au::fail(LoadError::BadFunctions);
        if (!pin_matches(fg.block.pins[pstart], str_view, PinDirection::Output, "", EXEC_TYPE))
          return au::fail(LoadError::BadFunctions);
        for (u32 i = 0u; i < frec.input_count; ++i)
        {
          const StringView pname = pf.sig.inputs[i].name;
          if (!pin_matches(fg.block.pins[pstart + 1u + i], str_view, PinDirection::Output, pname, pf.sig.inputs[i].type))
            return au::fail(LoadError::BadFunctions);
        }
      }

      {
        const LbpNode &rn = fg.block.nodes[pf.ret];
        if (rn.kind != static_cast<u8>(NodeKind::Return) || rn.symbol != sym)
          return au::fail(LoadError::BadFunctions);
        u32 pstart = 0u;
        u16 pcnt = 0u;
        (void)node_pins_slice(fg.block, pf.ret, pstart, pcnt);
        if (pcnt != 1u + frec.output_count)
          return au::fail(LoadError::BadFunctions);
        if (!pin_matches(fg.block.pins[pstart], str_view, PinDirection::Input, "", EXEC_TYPE))
          return au::fail(LoadError::BadFunctions);
        for (u32 i = 0u; i < frec.output_count; ++i)
        {
          const StringView pname = pf.sig.outputs[i].name;
          if (!pin_matches(fg.block.pins[pstart + 1u + i], str_view, PinDirection::Input, pname, pf.sig.outputs[i].type))
            return au::fail(LoadError::BadFunctions);
        }
      }

      // Verify all call sites.
      for (usize i = 0u; i < pf.call_sites.size(); ++i)
      {
        const CallSite &cs = pf.call_sites[i];
        if (cs.graph >= graph_count)
          return au::fail(LoadError::BadFunctions);
        const ParsedGraphMeta &cg = parsed_graphs[cs.graph];
        if (cs.node >= cg.node_count)
          return au::fail(LoadError::BadFunctions);
        for (usize j = i + 1u; j < pf.call_sites.size(); ++j)
        {
          if (pf.call_sites[j].graph == cs.graph && pf.call_sites[j].node == cs.node)
            return au::fail(LoadError::BadFunctions);
        }

        const LbpNode &cn = cg.block.nodes[cs.node];
        if (cn.kind != static_cast<u8>(NodeKind::Call) || cn.symbol != sym)
          return au::fail(LoadError::BadFunctions);
        u32 pstart = 0u;
        u16 pcnt = 0u;
        (void)node_pins_slice(cg.block, cs.node, pstart, pcnt);
        if (pcnt != 2u + frec.input_count + frec.output_count)
          return au::fail(LoadError::BadFunctions);
        if (!pin_matches(cg.block.pins[pstart], str_view, PinDirection::Input, "", EXEC_TYPE))
          return au::fail(LoadError::BadFunctions);
        for (u32 k = 0u; k < frec.input_count; ++k)
        {
          const StringView pname = pf.sig.inputs[k].name;
          if (!pin_matches(cg.block.pins[pstart + 1u + k], str_view, PinDirection::Input, pname, pf.sig.inputs[k].type))
            return au::fail(LoadError::BadFunctions);
        }
        const u32 out_base = pstart + 1u + frec.input_count;
        if (!pin_matches(cg.block.pins[out_base], str_view, PinDirection::Output, "", EXEC_TYPE))
          return au::fail(LoadError::BadFunctions);
        for (u32 k = 0u; k < frec.output_count; ++k)
        {
          const StringView pname = pf.sig.outputs[k].name;
          if (!pin_matches(cg.block.pins[out_base + 1u + k], str_view, PinDirection::Output, pname,
                           pf.sig.outputs[k].type))
            return au::fail(LoadError::BadFunctions);
        }
      }

      parsed_funcs.push_back(std::move(pf));
    }
    if (fpos != func_span.size())
      return au::fail(LoadError::BadFunctions);

    // Ensure every Function-kind graph and every non-Builtin node corresponds to a valid function.
    for (u32 gid = 0u; gid < graph_count; ++gid)
    {
      const ParsedGraphMeta &gm = parsed_graphs[gid];
      if (gm.kind == GraphKind::Function)
      {
        if (gm.symbol >= func_count || parsed_funcs[gm.symbol].graph != gid)
          return au::fail(LoadError::BadFunctions);
      }
      for (u32 ni = 0u; ni < gm.node_count; ++ni)
      {
        const LbpNode &ln = gm.block.nodes[ni];
        const NodeKind nk = static_cast<NodeKind>(ln.kind);
        if (nk == NodeKind::Builtin)
          continue;
        if (ln.symbol >= func_count)
          return au::fail(LoadError::BadFunctions);
        const ParsedFunction &pf = parsed_funcs[ln.symbol];
        if (nk == NodeKind::Entry && (gid != pf.graph || ni != pf.entry))
          return au::fail(LoadError::BadFunctions);
        if (nk == NodeKind::Return && (gid != pf.graph || ni != pf.ret))
          return au::fail(LoadError::BadFunctions);
        if (nk == NodeKind::Call)
        {
          bool found = false;
          for (const CallSite &cs : pf.call_sites)
          {
            if (cs.graph == gid && cs.node == ni)
            {
              found = true;
              break;
            }
          }
          if (!found)
            return au::fail(LoadError::BadFunctions);
        }
      }
    }

    // 8. GRUP validation
    Span<const u8> grup_span;
    if (has_grup)
    {
      grup_span = sec_spans[opt_indices[0]];
      if (grup_span.size() < 4u)
        return au::fail(LoadError::BadGroups);
      const u32 grup_graph_count = read_u32_le(grup_span.data());
      if (grup_graph_count != graph_count)
        return au::fail(LoadError::BadGroups);

      usize gpos = 4u;
      for (u32 gid = 0u; gid < graph_count; ++gid)
      {
        if (4u > grup_span.size() - gpos)
          return au::fail(LoadError::BadGroups);
        const usize entry_start = gpos;
        const u32 group_count = read_u32_le(grup_span.data() + gpos);
        gpos += 4u;
        if (static_cast<u64>(group_count) * 12ull > grup_span.size() - gpos)
          return au::fail(LoadError::BadGroups);

        const u32 nc = parsed_graphs[gid].node_count;
        Vec<u8> node_seen(nc, 0u);
        for (u32 gi = 0u; gi < group_count; ++gi)
        {
          if (12u > grup_span.size() - gpos)
            return au::fail(LoadError::BadGroups);
          const u32 title_idx = read_u32_le(grup_span.data() + gpos);
          const u32 collapsed = read_u32_le(grup_span.data() + gpos + 4u);
          const u32 member_count = read_u32_le(grup_span.data() + gpos + 8u);
          gpos += 12u;

          if (title_idx >= str_count)
            return au::fail(LoadError::BadGroups);
          if (collapsed != 0u && collapsed != 1u)
            return au::fail(LoadError::BadGroups);
          if (member_count == 0u)
            return au::fail(LoadError::BadGroups);
          if (static_cast<u64>(member_count) * 4ull > grup_span.size() - gpos)
            return au::fail(LoadError::BadGroups);

          for (u32 mi = 0u; mi < member_count; ++mi)
          {
            const u32 member_id = read_u32_le(grup_span.data() + gpos);
            gpos += 4u;
            if (member_id >= nc || node_seen[member_id] != 0u)
              return au::fail(LoadError::BadGroups);
            node_seen[member_id] = 1u;
          }
        }
        parsed_graphs[gid].grup_start = entry_start;
        parsed_graphs[gid].grup_end = gpos;
      }
      if (gpos != grup_span.size())
        return au::fail(LoadError::BadGroups);
    }

    // 9. EXTN validation & decode (checked last, after GRUP)
    Vec<ExtensionEntry> parsed_extensions;
    if (has_extn)
    {
      const Span<const u8> extn_span = sec_spans[opt_indices[1]];
      if (extn_span.size() < sizeof(LbpExtnHeaderDisk))
        return au::fail(LoadError::BadExtensions);

      LbpExtnHeaderDisk ehdr{};
      AU_UNSAFE std::memcpy(&ehdr, extn_span.data(), sizeof(ehdr));
      if (ehdr.reserved != 0u)
        return au::fail(LoadError::BadExtensions);

      const u64 table_end_u64 = sizeof(LbpExtnHeaderDisk) + static_cast<u64>(ehdr.count) * sizeof(LbpExtnEntryDisk);
      if (table_end_u64 > extn_span.size())
        return au::fail(LoadError::BadExtensions);

      parsed_extensions.reserve(ehdr.count);
      usize pos = static_cast<usize>(table_end_u64);
      StringView prev_owner;
      for (u32 i = 0u; i < ehdr.count; ++i)
      {
        LbpExtnEntryDisk rec{};
        AU_UNSAFE std::memcpy(
            &rec, extn_span.data() + sizeof(LbpExtnHeaderDisk) + static_cast<usize>(i) * sizeof(LbpExtnEntryDisk),
            sizeof(rec));
        if (rec.reserved != 0u)
          return au::fail(LoadError::BadExtensions);
        if (rec.owner == 0u || rec.owner >= str_count)
          return au::fail(LoadError::BadExtensions);
        const StringView owner = strings[rec.owner];
        if (owner.empty())
          return au::fail(LoadError::BadExtensions);
        if (i > 0u && byte_compare(prev_owner, owner) >= 0)
          return au::fail(LoadError::BadExtensions);
        prev_owner = owner;

        if (i > 0u)
        {
          const usize next_pos = align8(pos);
          if (next_pos > extn_span.size())
            return au::fail(LoadError::BadExtensions);
          for (usize p = pos; p < next_pos; ++p)
          {
            if (extn_span[p] != 0u)
              return au::fail(LoadError::BadExtensions);
          }
          pos = next_pos;
        }

        if (rec.size > static_cast<u64>(extn_span.size() - pos))
          return au::fail(LoadError::BadExtensions);

        Vec<u8> payload;
        const usize payload_size = static_cast<usize>(rec.size);
        payload.resize(payload_size);
        if (payload_size > 0u)
          AU_UNSAFE std::memcpy(payload.data(), extn_span.data() + pos, payload_size);
        pos += payload_size;

        parsed_extensions.push_back(ExtensionEntry{
            .owner = String(owner),
            .bytes = std::move(payload),
        });
      }
      if (pos != extn_span.size())
        return au::fail(LoadError::BadExtensions);
    }

    // 10. KEYS validation (after EXTN)
    Span<const u8> keys_span;
    if (has_keys)
    {
      keys_span = sec_spans[opt_indices[2]];
      if (keys_span.size() < 4u)
        return au::fail(LoadError::BadKeys);
      const u32 keys_graph_count = read_u32_le(keys_span.data());
      if (keys_graph_count != graph_count)
        return au::fail(LoadError::BadKeys);

      usize kpos = 4u;
      for (u32 gid = 0u; gid < graph_count; ++gid)
      {
        if (8u > keys_span.size() - kpos)
          return au::fail(LoadError::BadKeys);
        const u32 gkey_idx = read_u32_le(keys_span.data() + kpos);
        const usize entry_start = kpos + 4u;
        const u32 node_key_count = read_u32_le(keys_span.data() + entry_start);
        kpos += 8u;

        if (gkey_idx >= str_count)
          return au::fail(LoadError::BadKeys);
        const u32 nc = parsed_graphs[gid].node_count;
        if (node_key_count != 0u && node_key_count != nc)
          return au::fail(LoadError::BadKeys);
        if (static_cast<u64>(node_key_count) * 4ull > keys_span.size() - kpos)
          return au::fail(LoadError::BadKeys);

        for (u32 ni = 0u; ni < node_key_count; ++ni)
        {
          const u32 nkey_idx = read_u32_le(keys_span.data() + kpos);
          kpos += 4u;
          if (nkey_idx >= str_count)
            return au::fail(LoadError::BadKeys);
        }

        parsed_graphs[gid].key = String(strings[gkey_idx]);
        parsed_graphs[gid].keys_start = entry_start;
        parsed_graphs[gid].keys_end = kpos;
      }
      if (kpos != keys_span.size())
        return au::fail(LoadError::BadKeys);
    }

    // 11. FLDR validation (checked last, after KEYS)
    if (has_fldr)
    {
      const Span<const u8> fldr_span = sec_spans[opt_indices[3]];
      if (fldr_span.size() < 4u)
        return au::fail(LoadError::BadFolders);
      const u32 fldr_graph_count = read_u32_le(fldr_span.data());
      if (fldr_graph_count != graph_count)
        return au::fail(LoadError::BadFolders);
      if (4ull + static_cast<u64>(fldr_graph_count) * 4ull != fldr_span.size())
        return au::fail(LoadError::BadFolders);

      for (u32 gid = 0u; gid < graph_count; ++gid)
      {
        const u32 folder_idx = read_u32_le(fldr_span.data() + 4u + static_cast<usize>(gid) * 4u);
        if (folder_idx >= str_count)
          return au::fail(LoadError::BadFolders);
        const StringView folder_sv = strings[folder_idx];
        if (!Project::is_valid_folder(folder_sv))
          return au::fail(LoadError::BadFolders);
        parsed_graphs[gid].folder = String(folder_sv);
      }
    }

    // 12. Build the Project (validation passed completely).
    auto proj = au::memory::make_box<Project>();
    proj->m_types = TypeRegistry{};
    for (u32 i = 2u; i < type_count; ++i)
    {
      const StringView tname = parsed_types[i].name;
      (void)proj->m_types.add(tname, parsed_types[i].rgba);
    }

    for (const NodeTemplate &tmpl : host_templates)
    {
      if (proj->m_library.add(tmpl, proj->m_types).is_err())
        return au::fail(LoadError::BadTemplates);
    }

    proj->m_graphs.clear();
    proj->m_graphs.reserve(graph_count);
    proj->m_load_strings = std::move(strings);
    const Span<const String> proj_strings(proj->m_load_strings.data(), proj->m_load_strings.size());

    for (u32 gid = 0u; gid < graph_count; ++gid)
    {
      const ParsedGraphMeta &gm = parsed_graphs[gid];
      const bool decode_now = (!lazy || gid == MAIN_GRAPH);
      const Span<const u8> grup_entry =
          has_grup ? Span<const u8>(grup_span.data() + gm.grup_start, gm.grup_end - gm.grup_start) : Span<const u8>{};
      const Span<const u8> keys_entry =
          has_keys ? Span<const u8>(keys_span.data() + gm.keys_start, gm.keys_end - gm.keys_start) : Span<const u8>{};

      if (decode_now)
      {
        auto g = au::memory::make_box<Graph>(proj->m_types);
        const Span<const u8> blk(gblk_span.data() + static_cast<usize>(gm.block_offset),
                                 static_cast<usize>(gm.block_size));
        decode_block_into_graph(*g, proj->m_library, proj_strings, gm.node_count, gm.pin_count, gm.edge_count, blk,
                                grup_entry, keys_entry);
        proj->m_graphs.push_back(GraphEntry{
            .name = gm.name,
            .key = gm.key,
            .folder = gm.folder,
            .kind = gm.kind,
            .symbol = gm.symbol,
            .graph = std::move(g),
            .pending = {},
            .pending_groups = {},
            .pending_keys = {},
            .loaded = true,
        });
      }
      else
      {
        const PendingHeader ph{
            .node_count = gm.node_count,
            .pin_count = gm.pin_count,
            .edge_count = gm.edge_count,
        };
        Vec<u8> pending;
        pending.reserve(sizeof(PendingHeader) + static_cast<usize>(gm.block_size));
        append_bytes(pending, &ph, sizeof(ph));
        if (gm.block_size > 0u)
          append_bytes(pending, gblk_span.data() + static_cast<usize>(gm.block_offset),
                       static_cast<usize>(gm.block_size));

        Vec<u8> pending_groups;
        if (!grup_entry.empty())
          append_bytes(pending_groups, grup_entry.data(), grup_entry.size());

        Vec<u8> pending_keys;
        if (!keys_entry.empty())
          append_bytes(pending_keys, keys_entry.data(), keys_entry.size());

        proj->m_graphs.push_back(GraphEntry{
            .name = gm.name,
            .key = gm.key,
            .folder = gm.folder,
            .kind = gm.kind,
            .symbol = gm.symbol,
            .graph = {},
            .pending = std::move(pending),
            .pending_groups = std::move(pending_groups),
            .pending_keys = std::move(pending_keys),
            .loaded = false,
        });
      }
    }

    if (!lazy)
      proj->m_load_strings.clear();

    proj->m_functions.reserve(func_count);
    for (u32 sym = 0u; sym < func_count; ++sym)
    {
      ParsedFunction &pf = parsed_funcs[sym];
      proj->m_functions.push_back(FunctionEntry{
          .name = std::move(pf.name),
          .signature = std::move(pf.sig),
          .graph = pf.graph,
          .entry = pf.entry,
          .ret = pf.ret,
          .call_sites = std::move(pf.call_sites),
      });
    }

    proj->m_extensions = std::move(parsed_extensions);

    return proj;
  }

  auto Project::is_graph_loaded(GraphId id) const noexcept -> bool
  {
    if (id >= m_graphs.size())
      return false;
    return m_graphs[id].loaded;
  }

  auto Project::ensure_loaded(GraphId id) -> void
  {
    if (id >= m_graphs.size() || m_graphs[id].loaded)
      return;

    GraphEntry &ge = m_graphs[id];
    PendingHeader ph{};
    AU_UNSAFE std::memcpy(&ph, ge.pending.data(), sizeof(ph));
    const Span<const u8> blk(ge.pending.data() + sizeof(ph), ge.pending.size() - sizeof(ph));
    const Span<const u8> grup_entry(ge.pending_groups.data(), ge.pending_groups.size());
    const Span<const u8> keys_entry(ge.pending_keys.data(), ge.pending_keys.size());
    const Span<const String> strings(m_load_strings.data(), m_load_strings.size());

    auto g = au::memory::make_box<Graph>(m_types);
    decode_block_into_graph(*g, m_library, strings, ph.node_count, ph.pin_count, ph.edge_count, blk, grup_entry,
                            keys_entry);
    g->set_read_only(m_read_only);
    ge.graph = std::move(g);
    ge.pending = Vec<u8>{};
    ge.pending_groups = Vec<u8>{};
    ge.pending_keys = Vec<u8>{};
    ge.loaded = true;
  }

  auto Project::to_text() -> String
  {
    const u32 gcount = static_cast<u32>(m_graphs.size());
    for (u32 gid = 0u; gid < gcount; ++gid)
      ensure_loaded(gid);

    Vec<GraphRemap> remaps(gcount);
    for (u32 gid = 0u; gid < gcount; ++gid)
      remaps[gid] = build_graph_remap(*m_graphs[gid].graph);

    String out;

    // Types
    const u32 tcount = m_types.count();
    out.append("types ");
    append_u32_dec(out, tcount);
    out.push_back('\n');
    for (u32 tid = 0u; tid < tcount; ++tid)
    {
      const PinTypeId id = static_cast<PinTypeId>(tid);
      out.append("  ");
      append_u32_dec(out, tid);
      out.push_back(' ');
      append_escaped_string(out, m_types.name(id));
      out.push_back(' ');
      append_hex32(out, m_types.color(id));
      out.push_back('\n');
    }

    // Functions
    const u32 fcount = static_cast<u32>(m_functions.size());
    out.append("functions ");
    append_u32_dec(out, fcount);
    out.push_back('\n');
    for (u32 sym = 0u; sym < fcount; ++sym)
    {
      const FunctionEntry &fn = m_functions[sym];
      const StringView fn_name = fn.name;
      out.append("  ");
      append_u32_dec(out, sym);
      out.push_back(' ');
      append_escaped_string(out, fn_name);
      out.append(" graph ");
      append_u32_dec(out, fn.graph);
      out.append(" entry ");
      append_u32_dec(out, remaps[fn.graph].node_remap[fn.entry]);
      out.append(" return ");
      append_u32_dec(out, remaps[fn.graph].node_remap[fn.ret]);
      out.push_back('\n');

      for (const Param &p : fn.signature.inputs)
      {
        const StringView pname = p.name;
        out.append("    in ");
        append_escaped_string(out, pname);
        out.push_back(' ');
        append_u32_dec(out, p.type);
        out.push_back('\n');
      }
      for (const Param &p : fn.signature.outputs)
      {
        const StringView pname = p.name;
        out.append("    out ");
        append_escaped_string(out, pname);
        out.push_back(' ');
        append_u32_dec(out, p.type);
        out.push_back('\n');
      }
      for (const CallSite &site : fn.call_sites)
      {
        const Graph &cg = *m_graphs[site.graph].graph;
        if (!cg.is_proxy_node(site.node) && cg.node_state(site.node) != RecordState::Removed)
        {
          out.append("    call ");
          append_u32_dec(out, site.graph);
          out.push_back(' ');
          append_u32_dec(out, remaps[site.graph].node_remap[site.node]);
          out.push_back('\n');
        }
      }
    }

    // Graphs
    out.append("graphs ");
    append_u32_dec(out, gcount);
    out.push_back('\n');
    for (u32 gid = 0u; gid < gcount; ++gid)
    {
      const GraphEntry &ge = m_graphs[gid];
      const Graph &g = *ge.graph;
      const GraphRemap &rm = remaps[gid];
      const StringView gname = ge.name;

      out.append("  ");
      append_u32_dec(out, gid);
      out.push_back(' ');
      append_escaped_string(out, gname);
      if (ge.kind == GraphKind::Main)
        out.append(" main\n");
      else
      {
        out.append(" function ");
        append_u32_dec(out, ge.symbol);
        out.push_back('\n');
      }

      if (!ge.folder.empty())
      {
        const StringView gfolder = ge.folder;
        out.append("    folder ");
        append_escaped_string(out, gfolder);
        out.push_back('\n');
      }

      if (!ge.key.empty())
      {
        const StringView gkey = ge.key;
        out.append("    key ");
        append_escaped_string(out, gkey);
        out.push_back('\n');
      }

      u32 new_pin_id = 0u;
      for (u32 new_nid = 0u; new_nid < static_cast<u32>(rm.live_nodes.size()); ++new_nid)
      {
        const NodeId old_nid = rm.live_nodes[new_nid];
        const Aabb2D rect = g.node_rect(old_nid);

        out.append("    node ");
        append_u32_dec(out, new_nid);
        out.push_back(' ');
        out.append(node_kind_label(g.node_kind(old_nid)));
        out.push_back(' ');
        append_escaped_string(out, g.node_title(old_nid));
        out.push_back(' ');
        append_float(out, rect.min_x);
        out.push_back(' ');
        append_float(out, rect.min_y);
        out.push_back(' ');
        append_hex32(out, g.scene().cards[old_nid].header_rgba);
        out.push_back('\n');

        const TemplateId tid = g.node_template(old_nid);
        if (tid != INVALID_TEMPLATE)
        {
          if (const NodeTemplate *tmpl = m_library.get(tid))
          {
            const StringView tname = tmpl->name;
            out.append("      template ");
            append_escaped_string(out, tname);
            out.push_back('\n');
          }
        }

        const SymbolId sym = g.node_symbol(old_nid);
        if (sym != INVALID_SYMBOL)
        {
          out.append("      symbol ");
          append_u32_dec(out, sym);
          out.push_back('\n');
        }

        const StringView nkey = g.node_key(old_nid);
        if (!nkey.empty())
        {
          out.append("      key ");
          append_escaped_string(out, nkey);
          out.push_back('\n');
        }

        const ValueType vt = g.node_value_type(old_nid);
        if (vt != ValueType::None)
        {
          out.append("      value ");
          out.append(value_type_label(vt));
          out.push_back(' ');
          append_escaped_string(out, g.node_value(old_nid));
          if (g.node_has_error(old_nid))
            out.append(" error");
          out.push_back('\n');
        }

        const u32 npc = g.node_pin_count(old_nid);
        for (u32 k = 0u; k < npc; ++k)
        {
          const PinId old_pid = g.node_pin(old_nid, k);
          out.append("      pin ");
          append_u32_dec(out, new_pin_id++);
          out.append(g.pin_direction(old_pid) == PinDirection::Input ? " in " : " out ");
          append_escaped_string(out, g.pin_name(old_pid));
          out.push_back(' ');
          append_u32_dec(out, g.pin_type(old_pid));
          out.push_back('\n');
        }
      }

      for (u32 new_eid = 0u; new_eid < static_cast<u32>(rm.live_edges.size()); ++new_eid)
      {
        const EdgeId old_eid = rm.live_edges[new_eid];
        out.append("    edge ");
        append_u32_dec(out, new_eid);
        out.push_back(' ');
        append_u32_dec(out, rm.pin_remap[g.edge_source(old_eid)]);
        out.push_back(' ');
        append_u32_dec(out, rm.pin_remap[g.edge_target(old_eid)]);
        out.push_back('\n');
      }

      u32 new_group_id = 0u;
      const u32 grpc = g.group_count();
      Vec<u32> members;
      for (u32 grp = 0u; grp < grpc; ++grp)
      {
        if (g.is_group_dissolved(grp))
          continue;
        members.clear();
        for (NodeId m : g.group_members(grp))
        {
          if (m < rm.node_remap.size() && rm.node_remap[m] != INVALID_INDEX)
            members.push_back(rm.node_remap[m]);
        }
        if (members.empty())
          continue;

        out.append("    group ");
        append_u32_dec(out, new_group_id++);
        out.push_back(' ');
        append_escaped_string(out, g.group_title(grp));
        out.append(g.is_group_collapsed(grp) ? " collapsed" : " expanded");
        for (u32 m_dense : members)
        {
          out.push_back(' ');
          append_u32_dec(out, m_dense);
        }
        out.push_back('\n');
      }
    }

    if (!m_extensions.empty())
    {
      out.append("extensions ");
      append_u32_dec(out, static_cast<u32>(m_extensions.size()));
      out.push_back('\n');
      for (const ExtensionEntry &ext : m_extensions)
      {
        out.append("  ");
        append_escaped_string(out, ext.owner);
        out.push_back(' ');
        append_u64_dec(out, static_cast<u64>(ext.bytes.size()));
        out.push_back(' ');
        append_hex64(out, lbp_hash(Span<const u8>(ext.bytes.data(), ext.bytes.size())));
        out.push_back('\n');
      }
    }

    return out;
  }
} // namespace lb
