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
#include <utility>

import auxid;
import auxid.test;
import logicblocks;

using namespace au;
using namespace lb;

namespace
{
  auto make_host_note(PinTypeId t_int) -> NodeTemplate
  {
    NodeTemplate tmpl;
    tmpl.name = "HostNote";
    tmpl.header_rgba = pack_rgba8(0x33u, 0x88u, 0xCCu, 0xFFu);
    tmpl.style = NodeStyle::Note;
    tmpl.pins.push_back({"", EXEC_TYPE, PinDirection::Input});
    tmpl.pins.push_back({"Code", t_int, PinDirection::Input});
    tmpl.pins.push_back({"", EXEC_TYPE, PinDirection::Output});
    return tmpl;
  }

  auto make_host_val(PinTypeId t_int) -> NodeTemplate
  {
    NodeTemplate tmpl;
    tmpl.name = "HostConst";
    tmpl.header_rgba = pack_rgba8(0x22u, 0x99u, 0x55u, 0xFFu);
    tmpl.style = NodeStyle::Value;
    tmpl.value_type = ValueType::Integer;
    tmpl.default_value = "7";
    tmpl.pins.push_back({"Out", t_int, PinDirection::Output});
    return tmpl;
  }

  struct EngineApiBlock final : test::Block
  {
    [[nodiscard]] auto get_name() const -> const char * override
    {
      return "lb::engine_api";
    }

    auto declare_tests() -> void override
    {
      add_test("read_only_edits_refused_and_navigation_works",
               [this] { return read_only_edits_refused_and_navigation_works(); });
      add_test("folder_listing_matches_project_queries_when_lazy_with_host_templates",
               [this] { return folder_listing_matches_project_queries_when_lazy_with_host_templates(); });
    }

    auto read_only_edits_refused_and_navigation_works() -> bool
    {
      Project orig;
      const PinTypeId t_int = orig.types().find("integer");
      const NodeTemplate host_list[2] = {make_host_note(t_int), make_host_val(t_int)};
      const TemplateId tid_note = orig.add_template(host_list[0]).unwrap();
      const TemplateId tid_val = orig.add_template(host_list[1]).unwrap();

      Signature sig;
      sig.inputs.push_back({"x", t_int});
      sig.outputs.push_back({"y", t_int});
      const SymbolId fn = orig.add_function("Work", sig).unwrap();
      const GraphId fn_gid = orig.function_graph(fn);
      const NodeId call_n = orig.add_call(MAIN_GRAPH, fn, 0.0f, 0.0f).unwrap();

      Graph *mg = orig.graph(MAIN_GRAPH);
      const NodeId n_val = mg->instantiate(orig.library(), tid_val, 300.0f, 0.0f).unwrap();
      const NodeId n_grp = mg->instantiate(orig.library(), tid_note, 600.0f, 0.0f).unwrap();
      const NodeId members[] = {n_grp};
      const GroupId grp = mg->add_group(Span<const NodeId>(members, 1u), "Existing").unwrap();
      (void)grp;

      const GraphId sub_gid = orig.add_graph("Sub").unwrap();
      Graph *sg = orig.graph(sub_gid);
      const NodeId sub_n = sg->instantiate(orig.library(), tid_val, 50.0f, 50.0f).unwrap();
      (void)orig.set_graph_folder(sub_gid, "SubFolder");
      (void)orig.set_graph_key(sub_gid, "key:sub");

      Vec<u8> bytes;
      orig.save(bytes);
      const String text_orig = orig.to_text();

      const Span<const NodeTemplate> host_span(host_list, 2u);
      auto res = Project::load(Span<const u8>(bytes.data(), bytes.size()), true, host_span);
      if (!check(res.is_ok(), "lazy load with host templates succeeds"))
        return false;
      au::memory::Box<Project> loaded = std::move(res).unwrap();

      Workspace ws(*loaded);
      Editor ed(ws.active_graph(), ws.active_history(), loaded->library());

      loaded->set_read_only(true);
      if (!check(loaded->is_read_only(), "project is read-only") ||
          !check_not(loaded->is_graph_loaded(fn_gid), "function graph starts lazy") ||
          !check_not(loaded->is_graph_loaded(sub_gid), "sub graph starts lazy"))
        return false;

      // Select n_val via pointer_down (selection works while read-only, without starting a drag).
      const Aabb2D val_rect = ws.active_graph().node_rect(n_val);
      const PointerTarget hit = ed.pointer_down(val_rect.center_x(), val_rect.center_y(), false);
      ed.pointer_up(val_rect.center_x(), val_rect.center_y());
      if (!check(hit == PointerTarget::Node, "pointer_down hits n_val") ||
          !check(ws.active_graph().scene().is_selected(n_val), "n_val selected while read-only") ||
          !check_not(ed.is_dragging_nodes(), "drag not started while read-only"))
        return false;

      // All edit operations are refused and return their no-op value.
      const TemplateId loaded_val_tmpl = loaded->library().find("HostConst");
      if (!check_eq(ed.add_node(loaded_val_tmpl, 900.0f, 0.0f, n_val), INVALID_INDEX, "add_node refused") ||
          !check_not(ed.set_value(n_val, "99"), "set_value refused") ||
          !check_not(ed.delete_selection(), "delete_selection refused") ||
          !check_eq(ed.group_selection("Blocked"), INVALID_GROUP, "group_selection refused") ||
          !check_not(ed.ungroup(n_grp), "ungroup refused") ||
          !check_not(ed.undo(), "undo refused") ||
          !check_not(ed.redo(), "redo refused"))
        return false;

      // Folding an existing group still works without touching History.
      if (!check(ed.toggle_group(n_grp), "toggle_group collapses while read-only") ||
          !check(ws.active_graph().is_group_collapsed(0u), "group collapsed") ||
          !check(ed.toggle_group(ws.active_graph().group_proxy(0u)), "toggle_group expands while read-only") ||
          !check_not(ws.active_graph().is_group_collapsed(0u), "group expanded"))
        return false;

      // Navigation (enter, usages, back, forward, open) still works, and decodes lazy graphs as read-only.
      if (!check(ws.enter(call_n, 800.0f, 600.0f), "enter Call node works while read-only") ||
          !check_eq(ws.active(), fn_gid, "active graph is fn_gid") ||
          !check(ws.active_graph().is_read_only(), "decoded fn graph is read-only") ||
          !check_eq(static_cast<u32>(ws.usages_of(loaded->function_entry(fn)).size()), 1u, "usages_of works") ||
          !check(ws.back(), "back works") ||
          !check_eq(ws.active(), MAIN_GRAPH, "back to MAIN_GRAPH") ||
          !check(ws.forward(), "forward works") ||
          !check_eq(ws.active(), fn_gid, "forward to fn_gid") ||
          !check(ws.open(sub_gid), "open(sub_gid) works"))
        return false;

      ed.bind(ws.active_graph(), ws.active_history());
      ws.active_graph().scene().select_only(sub_n);
      if (!check(ws.active_graph().is_read_only(), "decoded sub graph is read-only") ||
          !check_eq(ed.add_node(loaded_val_tmpl, 200.0f, 200.0f), INVALID_INDEX, "add_node refused on sub") ||
          !check_not(ed.set_value(sub_n, "123"), "set_value refused on sub") ||
          !check_not(ed.delete_selection(), "delete_selection refused on sub") ||
          !check_eq(ed.group_selection("BlockedSub"), INVALID_GROUP, "group_selection refused on sub"))
        return false;

      return check_eq(loaded->to_text(), text_orig, "to_text() unchanged after refused edits and navigation");
    }

    auto folder_listing_matches_project_queries_when_lazy_with_host_templates() -> bool
    {
      Project orig;
      const PinTypeId t_int = orig.types().find("integer");
      const NodeTemplate host_list[2] = {make_host_note(t_int), make_host_val(t_int)};
      const TemplateId tid_note = orig.add_template(host_list[0]).unwrap();

      const GraphId g1 = orig.add_graph("Algebra1").unwrap();
      const GraphId g2 = orig.add_graph("Topology1").unwrap();
      const GraphId g3 = orig.add_graph("Algebra2").unwrap();
      const GraphId g4 = orig.add_graph("RootExtra").unwrap();
      const GraphId g5 = orig.add_graph("Util").unwrap();

      (void)orig.set_graph_folder(g1, "Math/Algebra");
      (void)orig.set_graph_folder(g2, "Math/Topology");
      (void)orig.set_graph_folder(g3, "Math/Algebra");
      (void)orig.set_graph_folder(g5, "Utils");
      (void)orig.set_graph_key(MAIN_GRAPH, "k:main");
      (void)orig.set_graph_key(g1, "k:alg1");
      (void)orig.set_graph_key(g2, "k:topo1");

      const NodeId g1_node = orig.graph(g1)->instantiate(orig.library(), tid_note, 10.0f, 20.0f).unwrap();

      Vec<u8> bytes;
      orig.save(bytes);

      const Span<const NodeTemplate> host_span(host_list, 2u);
      auto res = Project::load(Span<const u8>(bytes.data(), bytes.size()), true, host_span);
      if (!check(res.is_ok(), "lazy load with host templates succeeds"))
        return false;
      au::memory::Box<Project> loaded = std::move(res).unwrap();

      // Folder & key metadata work without decoding lazy graphs.
      if (!check_eq(loaded->graph_folder(MAIN_GRAPH), "", "main folder is root") ||
          !check_eq(loaded->graph_folder(g1), "Math/Algebra", "g1 folder") ||
          !check_eq(loaded->graph_folder(g4), "", "g4 folder is root") ||
          !check_eq(loaded->graph_folder(999u), "", "oob graph_folder is empty") ||
          !check_eq(loaded->graph_folder(INVALID_GRAPH), "", "INVALID_GRAPH folder is empty") ||
          !check_eq(loaded->graph_key(MAIN_GRAPH), "k:main", "main key") ||
          !check_eq(loaded->graph_key(g1), "k:alg1", "g1 key") ||
          !check_eq(loaded->graph_key(g3), "", "g3 key is empty") ||
          !check_eq(loaded->graph_key(999u), "", "oob graph_key is empty"))
        return false;

      const char *const folders_to_check[] = {"", "Math", "Math/Algebra", "Math/Topology", "Utils", "Missing", "Math/"};
      for (const char *folder : folders_to_check)
      {
        const Vec<String> expected_subs = loaded->subfolders(folder);
        for (u32 i = 0u; i < static_cast<u32>(expected_subs.size()); ++i)
        {
          if (!check_eq(subfolder_at(*loaded, folder, i), expected_subs[i], "subfolder_at matches subfolders"))
            return false;
        }
        if (!check_eq(subfolder_at(*loaded, folder, static_cast<u32>(expected_subs.size())), "",
                      "subfolder_at oob returns empty"))
          return false;

        const Vec<GraphId> expected_graphs = loaded->graphs_in_folder(folder);
        for (u32 i = 0u; i < static_cast<u32>(expected_graphs.size()); ++i)
        {
          if (!check_eq(folder_graph_at(*loaded, folder, i), expected_graphs[i],
                        "folder_graph_at matches graphs_in_folder"))
            return false;
        }
        if (!check_eq(folder_graph_at(*loaded, folder, static_cast<u32>(expected_graphs.size())), INVALID_GRAPH,
                      "folder_graph_at oob returns INVALID_GRAPH"))
          return false;
      }

      // Secondary graphs are still lazy after all folder and key queries.
      if (!check_not(loaded->is_graph_loaded(g1), "g1 still lazy after folder/key queries") ||
          !check_not(loaded->is_graph_loaded(g2), "g2 still lazy") ||
          !check_not(loaded->is_graph_loaded(g3), "g3 still lazy"))
        return false;

      // Decoding g1 later still resolves its host template and style.
      const Graph *lg1 = loaded->graph(g1);
      return check(lg1 != nullptr && loaded->is_graph_loaded(g1), "g1 decoded on demand") &&
             check_eq(lg1->node_template(g1_node), loaded->library().find("HostNote"), "HostNote resolved on g1") &&
             check(iavis::card_shape(lg1->scene().cards[g1_node].flags) == iavis::CardShape2D::Note,
                   "HostNote kept Note shape");
    }
  };

  const test::AutoRegister<EngineApiBlock> _registered;
} // namespace
