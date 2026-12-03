// LogicBlocks: The Visual Logic Engine
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
// Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
//
// This source code is licensed under the Apache License, Version 2.0.
// A copy of this license is included in the LICENSE file at the root of this project,
// and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.

module logicblocks.editor;

namespace lb
{
  Editor::Editor(Graph &graph, History &history, const NodeLibrary &library)
      : m_graph(&graph), m_history(&history), m_library(&library)
  {
  }

  auto Editor::bind(Graph &graph, History &history) -> void
  {
    (void)graph;
    (void)history;
  }

  auto Editor::set_zoom(f32 zoom) -> void
  {
    (void)zoom;
  }

  auto Editor::pick(f32 wx, f32 wy) const -> Pick
  {
    (void)wx;
    (void)wy;
    return Pick{};
  }

  auto Editor::pointer_down(f32 wx, f32 wy, bool shift) -> PointerTarget
  {
    (void)wx;
    (void)wy;
    (void)shift;
    return PointerTarget::Empty;
  }

  auto Editor::pointer_move(f32 wx, f32 wy) -> void
  {
    (void)wx;
    (void)wy;
  }

  auto Editor::pointer_up(f32 wx, f32 wy) -> void
  {
    (void)wx;
    (void)wy;
  }

  auto Editor::cancel() -> void
  {
  }

  auto Editor::add_node(TemplateId id, f32 x, f32 y, NodeId wire_from) -> NodeId
  {
    (void)id;
    (void)x;
    (void)y;
    (void)wire_from;
    return INVALID_INDEX;
  }

  auto Editor::connect(PinId a, PinId b) -> au::ResultT<EdgeId, GraphError>
  {
    (void)a;
    (void)b;
    return au::fail(GraphError::InvalidPin);
  }

  auto Editor::delete_selection() -> bool
  {
    return false;
  }

  auto Editor::set_value(NodeId node, StringView text) -> bool
  {
    (void)node;
    (void)text;
    return false;
  }

  auto Editor::undo() -> bool
  {
    return false;
  }

  auto Editor::redo() -> bool
  {
    return false;
  }
} // namespace lb
