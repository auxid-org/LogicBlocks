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

#include <algorithm>
#include <cmath>
#include <cstdint>

export module logicblocks.types;

export import auxid;
export import iavis.spatial;
export import iavis.text;
export import iavis.scene2d;
export import iavis.canvas2d;

export namespace lb
{
  using au::f32;
  using au::f64;
  using au::i32;
  using au::u16;
  using au::u32;
  using au::u64;
  using au::u8;
  using au::usize;

  using iavis::Aabb2D;
  using iavis::Camera2D;
  using iavis::compute_bezier_aabb;
  using iavis::distance_to_bezier;
  using iavis::LodLevel;
  using iavis::pack_rgba8;
  using iavis::parse_hex_color;
  using iavis::parse_hex_digit;
  using iavis::SdfAtlasInfo;
  using iavis::Cluster2D;
  using iavis::GlyphQuad;
  using iavis::Card2D;
  using iavis::Marker2D;
  using iavis::Bezier2D;
  using iavis::TextRunCache;
  using iavis::Scene2D;
  using iavis::Canvas2D;

  using au::String;
  using au::StringView;
  using au::Span;
  using au::Vec;

  // A graph's ids index its Scene2D records directly: NodeId = card, PinId = marker, EdgeId = connector.
  using NodeId = u32;
  using PinId = u32;
  using EdgeId = u32;
  using PinTypeId = u16;
  using TemplateId = u32;

  inline constexpr u32 INVALID_INDEX = iavis::INVALID_INDEX;
  inline constexpr PinTypeId INVALID_PIN_TYPE = 0xFFFFu;
  inline constexpr TemplateId INVALID_TEMPLATE = iavis::INVALID_INDEX;

  // Project-level ids: a graph's index in its project, and a function symbol's index.
  using GroupId = u32; // a group's index in its graph
  inline constexpr GroupId INVALID_GROUP = 0xFFFFFFFFu;
  using GraphId = u32;
  using SymbolId = u32;
  inline constexpr GraphId INVALID_GRAPH = 0xFFFFFFFFu;
  inline constexpr SymbolId INVALID_SYMBOL = 0xFFFFFFFFu;

  enum class NodeKind : u8
  {
    Builtin, // made from a NodeLibrary template, or a plain NodeDesc
    Call,    // calls a function symbol
    Entry,   // a function graph's entry: the function's parameters as outputs
    Return,  // a function graph's return: the function's results as inputs
    Group,   // the proxy card of a collapsed group (never saved)
  };

  // How a node's card looks: its outline and how it shows its header colour. Each style is one
  // iavis::CardShape2D (same value). Auto picks one from the node itself (see Graph::add_node).
  // A style is not saved: on load it comes from the node's template, or Auto.
  enum class NodeStyle : u8
  {
    Action = 0,  // does something in the control flow: Panel (accent spine on the left)
    Pure = 1,    // computes outputs from inputs, no control flow: Soft (tinted, round corners)
    Control = 2, // branches or loops: Chamfer (cut corners, accent rule on top)
    Value = 3,   // a literal: Tag (points toward its output)
    Call = 4,    // calls a function: Subroutine (rules inside both side edges)
    Entry = 5,   // a function's entry: RoundLeft
    Return = 6,  // a function's return: RoundRight
    Group = 7,   // a collapsed group's proxy: Folder
    Note = 8,    // text with no logic of its own: Note (folded corner)
    Auto = 255,
  };

  // Node layout (world units). A node is NODE_WIDTH wide; its height is computed by compute_node_height.
  inline constexpr f32 NODE_WIDTH = 180.0f;
  inline constexpr f32 NODE_HEADER_HEIGHT = 30.0f;
  inline constexpr f32 PIN_ROW_HEIGHT = 24.0f;
  inline constexpr f32 NODE_BOTTOM_PAD = 10.0f;
  inline constexpr f32 VALUE_ROW_HEIGHT = 30.0f;
  inline constexpr f32 PIN_MARGIN_X = 15.0f;

  // A node has at most this many pins on each side.
  inline constexpr u32 MAX_PINS_PER_SIDE = 64u;
  inline constexpr u32 MAX_GLYPHS = 262144u;

  enum class PinDirection : u8
  {
    Input = 0,
    Output = 1,
  };

  enum class ValueType : u8
  {
    None = 0, // the node has no editable value
    Boolean,
    Integer,
    Float,
    String,
  };

  // Whether `text` is a valid value of `type`:
  //   None, String: always.
  //   Boolean:      exactly "true" or "false".
  //   Integer:      optional '-', then one or more ASCII digits.
  //   Float:        optional '-', then digits with at most one '.', at least one digit overall and
  //                 at least one digit after a '.' ("1", "-0.5", ".5", "-.5" are valid; "", "-", ".", "1.", "1.2.3" are not).
  [[nodiscard]] auto validate_value_text(ValueType type, StringView text) noexcept -> bool;

  // Height of a node with `inputs` input rows and `outputs` output rows:
  //   NODE_HEADER_HEIGHT + max(inputs, outputs, 1) * PIN_ROW_HEIGHT + NODE_BOTTOM_PAD
  //   (+ VALUE_ROW_HEIGHT if has_value).
  [[nodiscard]] constexpr auto compute_node_height(u32 inputs, u32 outputs, bool has_value) noexcept -> f32
  {
    const u32 rows = std::max({inputs, outputs, 1u});
    return NODE_HEADER_HEIGHT + static_cast<f32>(rows) * PIN_ROW_HEIGHT + NODE_BOTTOM_PAD +
           (has_value ? VALUE_ROW_HEIGHT : 0.0f);
  }
} // namespace lb