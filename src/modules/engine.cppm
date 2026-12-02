export module logicblocks.engine;

import logicblocks.types;

using namespace au;

namespace lb
{
  class Engine
  {
public:
    static auto create(const String& canvas_selector) -> Result<Box<Engine>>;

    auto on_frame() -> void;

    ~Engine() = default;
    Engine(const Engine&) = delete;
    Engine& operator=(const Engine&) = delete;

private:
    Engine() = default;

private:
    Canvas2D m_canvas;
    Camera2D m_camera;
    Scene2D m_scene;
    TextRunCache m_trc;

    Vec<GlyphQuad> m_glyphs;
    Vec<Cluster2D> m_clusters;
    Vec<u32> m_visible;

    bool m_dragging = false;
    bool m_panning = false;

    f32 m_last_x = 0.0f;
    f32 m_last_y = 0.0f;    
    f64 m_start_ms = 0.0;

    u64 m_generation = 1;
    u32 m_hovered = INVALID_INDEX;
    u32 m_last_clicked = INVALID_INDEX;

private:
    auto add_card(f32 x, f32 y, u32 header, u32 flags) -> u32;
    auto build_scene() -> void;
    auto card_at(f32 sx, f32 sy) -> u32;
    auto emit_labels(u32 idx) -> void;

  };
} // namespace lb