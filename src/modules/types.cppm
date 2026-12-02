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

  using NodeId = u32;
  using PinId = u32;
  using EdgeId = u32;
  using PinTypeId = u16;

  inline constexpr u32 INVALID_INDEX = iavis::INVALID_INDEX;
  inline constexpr PinTypeId INVALID_PIN_TYPE = 0xFFFFu;
  inline constexpr f32 CARD_W = 180.0f;
  inline constexpr f32 CARD_H = 96.0f;
  inline constexpr f32 GAP_X = 120.0f;
  inline constexpr f32 GAP_Y = 70.0f;
  inline constexpr f32 PORT_Y = 58.0f;
  inline constexpr u32 MAX_GLYPHS = 65536u;

  enum class PinDirection : u8
  {
    Input = 0,
    Output = 1,
  };
}