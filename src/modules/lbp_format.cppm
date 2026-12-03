// LogicBlocks: The Visual Logic Engine
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
// Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
//
// This source code is licensed under the Apache License, Version 2.0.
// A copy of this license is included in the LICENSE file at the root of this project,
// and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.

export module logicblocks.lbp_format;

import logicblocks.types;

// The .lbp file format, version 1. Everything is little-endian. Offsets are from the start of the
// file. The writer pads every section to a multiple of 8 bytes with zeros; readers check bounds,
// not alignment.
//
//   LbpHeader          64 bytes
//   LbpSection[n]      section directory, n = header.section_count
//   sections           in directory order, each hashed with lbp_hash (FNV-1a 64) over its bytes
//
// Sections (each exactly once, in this order):
//   "STRS" strings: u32 count, u32 ends[count] (exclusive end offset of string i within the
//          data), then the UTF-8 data. String 0 is always "". Strings are referenced by index.
//   "TYPE" pin types: u32 count, then per type {u32 name, u32 rgba}. Type ids are positions.
//          Type 0 must be named "exec" and type 1 "any" (the TypeRegistry's fixed ids).
//   "FUNC" functions: u32 count, then per function, in SymbolId order:
//          {u32 name, u32 graph, u32 entry, u32 ret, u32 input_count, u32 output_count,
//           u32 call_site_count}, then input_count + output_count params {u32 name, u32 type},
//          then call_site_count call sites {u32 graph, u32 node}.
//   "GRPH" graph directory: u32 count, then per graph, in GraphId order:
//          {u32 name, u32 kind (0 Main, 1 Function), u32 symbol, u32 node_count, u32 pin_count,
//           u32 edge_count, u64 block_offset, u64 block_size, u64 block_hash}
//          block_offset is relative to the start of the GBLK section's data.
//   A node's template_name that the project's NodeLibrary does not have loads as no template
//   (INVALID_TEMPLATE): files from other builds may have other libraries.
//   "GBLK" graph blocks, one per graph, each:
//          node_count LbpNode, then pin_count LbpPin (each node's pins contiguous, in node order
//          and pin order), then edge_count LbpEdge.
//   "GRUP" groups (optional; present only if some graph has a group to save, and then last):
//          u32 graph_count (= the GRPH count), then per graph, in GraphId order:
//          u32 group_count, then per group {u32 title, u32 collapsed (0 / 1), u32 member_count,
//          u32 members[member_count]} (saved node ids). GroupIds are dense per graph on load.
//          header.section_count is 5 without GRUP and 6 with it.
//
// Groups: dissolved groups are not saved; members are listed by saved node id in member order,
// Removed members dropped, and a group left with no member is not saved. Members of a collapsed
// group and the edges it hides are saved as live records (with their real positions); proxy
// nodes and proxy edges are never saved, and a node of kind Group (4) in GBLK is BadGraphs. On
// load, saved groups are re-added in order and the collapsed ones collapsed (new proxies).
//
// Only live records are written: removed nodes and edges are dropped and the rest renumbered in
// their original order (so a saved and reloaded graph has dense ids). Call sites in FUNC refer to
// the renumbered nodes; removed call nodes are dropped from them. Selection, camera views and
// undo histories are not saved.
export namespace lb
{
  inline constexpr char LBP_MAGIC[4] = {'L', 'B', 'P', '1'};
  inline constexpr u16 LBP_VERSION_MAJOR = 1u;
  inline constexpr u16 LBP_VERSION_MINOR = 0u;
  inline constexpr u32 LBP_SECTION_COUNT = 5u;           // without GRUP
  inline constexpr u32 LBP_SECTION_COUNT_WITH_GROUPS = 6u;

  struct LbpHeader
  {
    char magic[4];         // "LBP1"
    u16 version_major;     // readers reject a different major version
    u16 version_minor;     // readers accept any minor version
    u32 section_count;     // LBP_SECTION_COUNT or LBP_SECTION_COUNT_WITH_GROUPS
    u32 flags;             // 0
    u64 file_size;         // total bytes, must equal the buffer size
    u64 directory_hash;    // lbp_hash of the section directory bytes
    u64 reserved[4];       // 0
  };
  static_assert(sizeof(LbpHeader) == 64);

  struct LbpSection
  {
    char fourcc[4];
    u32 reserved; // 0
    u64 offset;
    u64 size;     // bytes of section data, excluding padding
    u64 hash;     // lbp_hash of the section data
  };
  static_assert(sizeof(LbpSection) == 32);

  struct LbpNode
  {
    f32 x;
    f32 y;
    u32 title;        // string index
    u32 template_name; // string index of the template's name; 0 ("") for none
    u32 value;        // string index
    u32 header_rgba;
    u32 symbol;       // INVALID_SYMBOL if none
    u16 pin_count;
    u8 kind;          // NodeKind
    u8 value_type;    // ValueType
  };
  static_assert(sizeof(LbpNode) == 32);

  struct LbpPin
  {
    u32 name;  // string index
    u16 type;  // PinTypeId
    u8 direction; // PinDirection
    u8 reserved;  // 0
  };
  static_assert(sizeof(LbpPin) == 8);

  struct LbpEdge
  {
    u32 source; // output pin, graph-local pin index
    u32 target; // input pin
  };
  static_assert(sizeof(LbpEdge) == 8);

  // FNV-1a 64 over the bytes.
  [[nodiscard]] constexpr auto lbp_hash(Span<const u8> bytes) noexcept -> u64
  {
    u64 h = 14695981039346656037ull;
    for (const u8 b : bytes)
    {
      h ^= b;
      h *= 1099511628211ull;
    }
    return h;
  }
} // namespace lb
