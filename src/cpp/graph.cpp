// LogicBlocks: The Visual Logic Engine
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
// Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
//
// This source code is licensed under the Apache License, Version 2.0.
// A copy of this license is included in the LICENSE file at the root of this project,
// and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.

module logicblocks.graph;

namespace lb
{
  Graph::Graph(const TypeRegistry &types) : m_types(&types)
  {
  }

  auto Graph::add_node(const NodeDesc &) -> au::ResultT<NodeId, GraphError>
  {
    return au::fail(GraphError::InvalidPin);
  }

  auto Graph::instantiate(const NodeLibrary &, TemplateId, f32, f32) -> au::ResultT<NodeId, GraphError>
  {
    return au::fail(GraphError::InvalidPin);
  }

  auto Graph::connect(PinId, PinId) -> au::ResultT<EdgeId, GraphError>
  {
    return au::fail(GraphError::InvalidPin);
  }

  auto Graph::can_connect(PinId, PinId) const -> bool
  {
    return false;
  }

  auto Graph::move_node(NodeId, f32, f32) -> bool
  {
    return false;
  }

  auto Graph::remove_node(NodeId, Vec<EdgeId> *) -> bool
  {
    return false;
  }

  auto Graph::restore_node(NodeId) -> bool
  {
    return false;
  }

  auto Graph::remove_edge(EdgeId) -> bool
  {
    return false;
  }

  auto Graph::restore_edge(EdgeId) -> bool
  {
    return false;
  }

  auto Graph::set_value(NodeId, StringView) -> bool
  {
    return false;
  }

  auto Graph::node_count() const noexcept -> u32
  {
    return 0u;
  }

  auto Graph::pin_count() const noexcept -> u32
  {
    return 0u;
  }

  auto Graph::edge_count() const noexcept -> u32
  {
    return 0u;
  }

  auto Graph::live_node_count() const noexcept -> u32
  {
    return 0u;
  }

  auto Graph::live_edge_count() const noexcept -> u32
  {
    return 0u;
  }

  auto Graph::error_node_count() const noexcept -> u32
  {
    return 0u;
  }

  auto Graph::is_node_live(NodeId) const noexcept -> bool
  {
    return false;
  }

  auto Graph::node_title(NodeId) const noexcept -> StringView
  {
    return {};
  }

  auto Graph::node_template(NodeId) const noexcept -> TemplateId
  {
    return INVALID_TEMPLATE;
  }

  auto Graph::node_value_type(NodeId) const noexcept -> ValueType
  {
    return ValueType::None;
  }

  auto Graph::node_value(NodeId) const noexcept -> StringView
  {
    return {};
  }

  auto Graph::node_has_error(NodeId) const noexcept -> bool
  {
    return false;
  }

  auto Graph::node_rect(NodeId) const noexcept -> Aabb2D
  {
    return {};
  }

  auto Graph::node_pin_count(NodeId) const noexcept -> u32
  {
    return 0u;
  }

  auto Graph::node_pin(NodeId, u32) const noexcept -> PinId
  {
    return INVALID_INDEX;
  }

  auto Graph::node_input(NodeId, u32) const noexcept -> PinId
  {
    return INVALID_INDEX;
  }

  auto Graph::node_output(NodeId, u32) const noexcept -> PinId
  {
    return INVALID_INDEX;
  }

  auto Graph::pin_node(PinId) const noexcept -> NodeId
  {
    return INVALID_INDEX;
  }

  auto Graph::pin_direction(PinId) const noexcept -> PinDirection
  {
    return PinDirection::Input;
  }

  auto Graph::pin_type(PinId) const noexcept -> PinTypeId
  {
    return INVALID_PIN_TYPE;
  }

  auto Graph::pin_name(PinId) const noexcept -> StringView
  {
    return {};
  }

  auto Graph::pin_row(PinId) const noexcept -> u32
  {
    return 0u;
  }

  auto Graph::pin_edge_count(PinId) const noexcept -> u32
  {
    return 0u;
  }

  auto Graph::is_edge_live(EdgeId) const noexcept -> bool
  {
    return false;
  }

  auto Graph::edge_source(EdgeId) const noexcept -> PinId
  {
    return INVALID_INDEX;
  }

  auto Graph::edge_target(EdgeId) const noexcept -> PinId
  {
    return INVALID_INDEX;
  }
} // namespace lb
