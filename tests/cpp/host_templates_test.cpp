// LogicBlocks: The Visual Logic Engine
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
// Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
//
// This source code is licensed under the Apache License, Version 2.0.
// A copy of this license is included in the LICENSE file at the root of this project,
// and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.

#include <auxid/macros.hpp>

#include <utility>

import auxid;
import auxid.test;
import logicblocks;

using namespace au;
using namespace lb;

namespace
{
  auto shape_of(const Graph &g, NodeId node) -> iavis::CardShape2D
  {
    return iavis::card_shape(g.scene().cards[node].flags);
  }

  auto make_host_note_action(PinTypeId t_int) -> NodeTemplate
  {
    NodeTemplate tmpl;
    tmpl.name = "HostLog";
    tmpl.header_rgba = pack_rgba8(0x33u, 0x88u, 0xCCu, 0xFFu);
    // Explicit Note style overrides Auto (which would be Action because of exec pins).
    tmpl.style = NodeStyle::Note;
    tmpl.pins.push_back({"", EXEC_TYPE, PinDirection::Input});
    tmpl.pins.push_back({"Code", t_int, PinDirection::Input});
    tmpl.pins.push_back({"", EXEC_TYPE, PinDirection::Output});
    return tmpl;
  }

  auto make_host_control_pure(PinTypeId t_int, PinTypeId t_str) -> NodeTemplate
  {
    NodeTemplate tmpl;
    tmpl.name = "HostFormat";
    tmpl.header_rgba = pack_rgba8(0xAAu, 0x55u, 0x22u, 0xFFu);
    // Explicit Control style overrides Auto (which would be Pure because there are no exec pins).
    tmpl.style = NodeStyle::Control;
    tmpl.value_type = ValueType::Integer;
    tmpl.default_value = "42";
    tmpl.pins.push_back({"In", t_int, PinDirection::Input});
    tmpl.pins.push_back({"Out", t_str, PinDirection::Output});
    return tmpl;
  }

  auto make_host_value(PinTypeId t_custom) -> NodeTemplate
  {
    NodeTemplate tmpl;
    tmpl.name = "HostTag";
    tmpl.header_rgba = pack_rgba8(0x22u, 0x99u, 0x55u, 0xFFu);
    tmpl.style = NodeStyle::Auto; // Value + no input pins -> Tag
    tmpl.value_type = ValueType::String;
    tmpl.default_value = "default_tag";
    tmpl.pins.push_back({"Tag", t_custom, PinDirection::Output});
    return tmpl;
  }

  struct HostTemplatesBlock final : test::Block
  {
    [[nodiscard]] auto get_name() const -> const char * override
    {
      return "lb::host_templates";
    }

    auto declare_tests() -> void override
    {
      add_test("add_template_and_instantiate", [this] { return add_template_and_instantiate(); });
      add_test("add_template_does_not_change_existing_nodes",
               [this] { return add_template_does_not_change_existing_nodes(); });
      add_test("add_template_errors", [this] { return add_template_errors(); });
      add_test("save_and_load_with_host_templates", [this] { return save_and_load_with_host_templates(); });
      add_test("save_and_load_reordered_host_templates",
               [this] { return save_and_load_reordered_host_templates(); });
      add_test("load_without_host_templates", [this] { return load_without_host_templates(); });
      add_test("load_duplicate_builtin_bad_templates", [this] { return load_duplicate_builtin_bad_templates(); });
      add_test("load_bad_templates_other_errors", [this] { return load_bad_templates_other_errors(); });
      add_test("lazy_load_decodes_after_load", [this] { return lazy_load_decodes_after_load(); });
    }

    auto check_bytes_eq(Span<const u8> actual, Span<const u8> expected, const char *label) -> bool
    {
      if (!check_eq(static_cast<u32>(actual.size()), static_cast<u32>(expected.size()), label))
        return false;
      for (usize i = 0u; i < expected.size(); ++i)
      {
        if (actual[i] != expected[i])
          return check_eq(actual[i], expected[i], label);
      }
      return true;
    }

    auto add_template_and_instantiate() -> bool
    {
      Project p;
      const PinTypeId t_int = p.types().find("integer");
      const PinTypeId t_str = p.types().find("string");
      const PinTypeId t_custom = p.types().add("tag_id");

      const NodeTemplate t_log = make_host_note_action(t_int);
      const NodeTemplate t_fmt = make_host_control_pure(t_int, t_str);
      const NodeTemplate t_val = make_host_value(t_custom);

      auto r0 = p.add_template(t_log);
      auto r1 = p.add_template(t_fmt);
      auto r2 = p.add_template(t_val);
      if (!check(r0.is_ok() && r1.is_ok() && r2.is_ok(), "add_template succeeds"))
        return false;

      const TemplateId id0 = r0.unwrap();
      const TemplateId id1 = r1.unwrap();
      const TemplateId id2 = r2.unwrap();
      if (!check_eq(id0, BUILTIN_TEMPLATE_COUNT, "first host template id follows built-ins") ||
          !check_eq(id1, BUILTIN_TEMPLATE_COUNT + 1u, "second host template id") ||
          !check_eq(id2, BUILTIN_TEMPLATE_COUNT + 2u, "third host template id") ||
          !check_eq(p.library().count(), BUILTIN_TEMPLATE_COUNT + 3u, "library count updated") ||
          !check_eq(p.library().find("HostLog"), id0, "find HostLog") ||
          !check_eq(p.library().find("HostFormat"), id1, "find HostFormat") ||
          !check_eq(p.library().find("HostTag"), id2, "find HostTag"))
        return false;

      Graph *mg = p.graph(MAIN_GRAPH);
      auto rn0 = mg->instantiate(p.library(), id0, 10.0f, 20.0f);
      auto rn1 = mg->instantiate(p.library(), id1, 250.0f, 20.0f);
      auto rn2 = mg->instantiate(p.library(), id2, 500.0f, 20.0f);
      if (!check(rn0.is_ok() && rn1.is_ok() && rn2.is_ok(), "instantiate host templates"))
        return false;

      const NodeId n0 = rn0.unwrap();
      const NodeId n1 = rn1.unwrap();
      const NodeId n2 = rn2.unwrap();
      return check_eq(mg->node_template(n0), id0, "n0 node_template()") &&
             check_eq(mg->node_template(n1), id1, "n1 node_template()") &&
             check_eq(mg->node_template(n2), id2, "n2 node_template()") &&
             check(shape_of(*mg, n0) == iavis::CardShape2D::Note, "n0 card shape is Note") &&
             check(shape_of(*mg, n1) == iavis::CardShape2D::Chamfer, "n1 card shape is Chamfer (Control)") &&
             check(shape_of(*mg, n2) == iavis::CardShape2D::Tag, "n2 card shape is Tag (Value)") &&
             check(mg->node_value_type(n0) == ValueType::None, "n0 has no value") &&
             check(mg->node_value_type(n1) == ValueType::Integer, "n1 value_type Integer") &&
             check_eq(mg->node_value(n1), "42", "n1 default value applied") &&
             check_not(mg->node_has_error(n1), "n1 default value valid") &&
             check((mg->scene().cards[n1].flags & iavis::CARD_FLAG_RECESSED_SLOT) != 0u,
                   "n1 has recessed value slot") &&
             check(mg->node_value_type(n2) == ValueType::String, "n2 value_type String") &&
             check_eq(mg->node_value(n2), "default_tag", "n2 default value applied") &&
             check_eq(mg->node_title(n0), "HostLog", "n0 title") &&
             check_eq(mg->node_pin_count(n0), 3u, "n0 pin count") &&
             check_eq(mg->node_pin_count(n1), 2u, "n1 pin count") &&
             check_eq(mg->node_pin_count(n2), 1u, "n2 pin count");
    }

    auto add_template_does_not_change_existing_nodes() -> bool
    {
      Project orig;
      const PinTypeId t_int = orig.types().find("integer");
      const TemplateId tid = orig.add_template(make_host_note_action(t_int)).unwrap();
      const NodeId orig_n = orig.graph(MAIN_GRAPH)->instantiate(orig.library(), tid, 0.0f, 0.0f).unwrap();
      if (!check_eq(orig.graph(MAIN_GRAPH)->node_template(orig_n), tid, "orig node has tid"))
        return false;

      Vec<u8> bytes;
      orig.save(bytes);

      // Load without host templates -> node has INVALID_TEMPLATE and Auto (Panel) shape.
      auto r_loaded = Project::load(Span<const u8>(bytes.data(), bytes.size()), false);
      if (!check(r_loaded.is_ok(), "load without host templates"))
        return false;
      au::memory::Box<Project> loaded = std::move(r_loaded).unwrap();
      const Graph *lg = loaded->graph(MAIN_GRAPH);
      if (!check_eq(lg->node_template(0u), INVALID_TEMPLATE, "loaded node starts with INVALID_TEMPLATE") ||
          !check(shape_of(*lg, 0u) == iavis::CardShape2D::Panel, "loaded node starts with Panel shape"))
        return false;

      // Adding the template afterwards must not alter existing nodes.
      auto r_add = loaded->add_template(make_host_note_action(loaded->types().find("integer")));
      return check(r_add.is_ok(), "add_template after load succeeds") &&
             check_eq(lg->node_template(0u), INVALID_TEMPLATE, "existing node still INVALID_TEMPLATE") &&
             check(shape_of(*lg, 0u) == iavis::CardShape2D::Panel, "existing node keeps Panel shape");
    }

    auto add_template_errors() -> bool
    {
      Project p;
      const PinTypeId t_int = p.types().find("integer");

      // Empty name
      {
        NodeTemplate empty_name;
        empty_name.name = "";
        auto r = p.add_template(empty_name);
        if (!check(r.is_err() && r.unwrap_err() == LibraryError::EmptyName, "empty name -> LibraryError::EmptyName"))
          return false;
      }

      // Duplicate of a built-in
      {
        NodeTemplate dup_builtin;
        dup_builtin.name = "If-Else";
        auto r = p.add_template(dup_builtin);
        if (!check(r.is_err() && r.unwrap_err() == LibraryError::DuplicateName,
                   "duplicate built-in -> LibraryError::DuplicateName"))
          return false;
      }

      // Duplicate of an existing host template
      {
        if (!check(p.add_template(make_host_note_action(t_int)).is_ok(), "add HostLog"))
          return false;
        auto r = p.add_template(make_host_note_action(t_int));
        if (!check(r.is_err() && r.unwrap_err() == LibraryError::DuplicateName,
                   "duplicate host template -> LibraryError::DuplicateName"))
          return false;
      }

      // Invalid pin type
      {
        NodeTemplate bad_pin;
        bad_pin.name = "BadPin";
        bad_pin.pins.push_back({"X", 999u, PinDirection::Input});
        auto r = p.add_template(bad_pin);
        if (!check(r.is_err() && r.unwrap_err() == LibraryError::InvalidPinType,
                   "invalid pin type -> LibraryError::InvalidPinType"))
          return false;
      }

      // Too many pins
      {
        NodeTemplate too_many;
        too_many.name = "TooMany";
        for (u32 i = 0u; i < MAX_PINS_PER_SIDE + 1u; ++i)
          too_many.pins.push_back({"In", t_int, PinDirection::Input});
        auto r = p.add_template(too_many);
        if (!check(r.is_err() && r.unwrap_err() == LibraryError::TooManyPins,
                   "too many pins -> LibraryError::TooManyPins"))
          return false;
      }

      // Invalid default value
      {
        NodeTemplate bad_def;
        bad_def.name = "BadDefault";
        bad_def.value_type = ValueType::Integer;
        bad_def.default_value = "abc";
        auto r = p.add_template(bad_def);
        if (!check(r.is_err() && r.unwrap_err() == LibraryError::InvalidDefaultValue,
                   "invalid default -> LibraryError::InvalidDefaultValue"))
          return false;
      }

      const u32 count_before_ro = p.library().count();

      // Read-only project -> LibraryError::ReadOnly (checked before EmptyName etc.)
      p.set_read_only(true);
      {
        NodeTemplate empty_ro;
        empty_ro.name = "";
        auto r_empty = p.add_template(empty_ro);
        auto r_valid = p.add_template(make_host_control_pure(t_int, p.types().find("string")));
        if (!check(r_empty.is_err() && r_empty.unwrap_err() == LibraryError::ReadOnly,
                   "read-only + empty name -> LibraryError::ReadOnly") ||
            !check(r_valid.is_err() && r_valid.unwrap_err() == LibraryError::ReadOnly,
                   "read-only + valid template -> LibraryError::ReadOnly") ||
            !check_eq(p.library().count(), count_before_ro, "library count unchanged while read-only"))
          return false;
      }

      // Writable again -> succeeds
      p.set_read_only(false);
      return check(p.add_template(make_host_control_pure(t_int, p.types().find("string"))).is_ok(),
                   "add_template succeeds after set_read_only(false)");
    }

    auto save_and_load_with_host_templates() -> bool
    {
      Project orig;
      const PinTypeId t_int = orig.types().find("integer");
      const PinTypeId t_str = orig.types().find("string");
      const PinTypeId t_custom = orig.types().add("tag_id", pack_rgba8(0x11u, 0xBBu, 0x99u, 0xFFu));

      const NodeTemplate host_list[3] = {
          make_host_note_action(t_int),
          make_host_control_pure(t_int, t_str),
          make_host_value(t_custom),
      };

      const TemplateId tid0 = orig.add_template(host_list[0]).unwrap();
      const TemplateId tid1 = orig.add_template(host_list[1]).unwrap();
      const TemplateId tid2 = orig.add_template(host_list[2]).unwrap();

      Graph *mg = orig.graph(MAIN_GRAPH);
      const NodeId n_builtin = mg->instantiate(orig.library(), orig.library().find("If-Else"), 0.0f, 0.0f).unwrap();
      const NodeId n0 = mg->instantiate(orig.library(), tid0, 220.0f, 0.0f).unwrap();
      const NodeId n1 = mg->instantiate(orig.library(), tid1, 440.0f, 0.0f).unwrap();
      const NodeId n2 = mg->instantiate(orig.library(), tid2, 660.0f, 0.0f).unwrap();
      (void)mg->set_value(n1, "77");
      (void)mg->connect(mg->node_output(n_builtin, 0u), mg->node_input(n0, 0u));

      // Also put a host node in a second graph so both eager and lazy loads cover it.
      const GraphId sub_gid = orig.add_graph("Sub").unwrap();
      Graph *sg = orig.graph(sub_gid);
      const NodeId sub_n = sg->instantiate(orig.library(), tid0, 50.0f, 60.0f).unwrap();

      Vec<u8> bytes_orig;
      orig.save(bytes_orig);
      const String text_orig = orig.to_text();

      const Span<const NodeTemplate> host_span(host_list, 3u);
      for (int pass = 0; pass < 2; ++pass)
      {
        const bool lazy = (pass == 0);
        auto r = Project::load(Span<const u8>(bytes_orig.data(), bytes_orig.size()), lazy, host_span);
        if (!check(r.is_ok(), lazy ? "lazy load with host templates" : "eager load with host templates"))
          return false;
        au::memory::Box<Project> loaded = std::move(r).unwrap();

        const TemplateId l_tid0 = loaded->library().find("HostLog");
        const TemplateId l_tid1 = loaded->library().find("HostFormat");
        const TemplateId l_tid2 = loaded->library().find("HostTag");
        if (!check_eq(l_tid0, tid0, "loaded HostLog id") ||
            !check_eq(l_tid1, tid1, "loaded HostFormat id") ||
            !check_eq(l_tid2, tid2, "loaded HostTag id"))
          return false;

        const Graph *lmg = loaded->graph(MAIN_GRAPH);
        if (!check_eq(lmg->node_template(n_builtin), loaded->library().find("If-Else"), "builtin node template") ||
            !check_eq(lmg->node_template(n0), l_tid0, "n0 template resolved") ||
            !check_eq(lmg->node_template(n1), l_tid1, "n1 template resolved") ||
            !check_eq(lmg->node_template(n2), l_tid2, "n2 template resolved") ||
            !check(shape_of(*lmg, n_builtin) == iavis::CardShape2D::Chamfer, "If-Else card shape") ||
            !check(shape_of(*lmg, n0) == iavis::CardShape2D::Note, "n0 card shape is Note") ||
            !check(shape_of(*lmg, n1) == iavis::CardShape2D::Chamfer, "n1 card shape is Chamfer") ||
            !check(shape_of(*lmg, n2) == iavis::CardShape2D::Tag, "n2 card shape is Tag") ||
            !check_eq(lmg->node_value(n1), "77", "n1 edited value kept") ||
            !check_eq(lmg->node_value(n2), "default_tag", "n2 default value kept"))
          return false;

        const Graph *lsg = loaded->graph(sub_gid);
        if (!check_eq(lsg->node_template(sub_n), l_tid0, "sub graph host node template resolved") ||
            !check(shape_of(*lsg, sub_n) == iavis::CardShape2D::Note, "sub graph host node card shape is Note"))
          return false;

        if (!check_eq(loaded->to_text(), text_orig, "to_text matches original"))
          return false;

        Vec<u8> bytes_resaved;
        loaded->save(bytes_resaved);
        if (!check_bytes_eq(Span<const u8>(bytes_resaved.data(), bytes_resaved.size()),
                            Span<const u8>(bytes_orig.data(), bytes_orig.size()), "re-save is byte-identical"))
          return false;
      }
      return true;
    }

    auto save_and_load_reordered_host_templates() -> bool
    {
      Project orig;
      const PinTypeId t_int = orig.types().find("integer");
      const PinTypeId t_str = orig.types().find("string");
      const NodeTemplate tmpl_a = make_host_note_action(t_int);
      const NodeTemplate tmpl_b = make_host_control_pure(t_int, t_str);

      const TemplateId orig_a = orig.add_template(tmpl_a).unwrap();
      const TemplateId orig_b = orig.add_template(tmpl_b).unwrap();

      Graph *mg = orig.graph(MAIN_GRAPH);
      const NodeId na = mg->instantiate(orig.library(), orig_a, 0.0f, 0.0f).unwrap();
      const NodeId nb = mg->instantiate(orig.library(), orig_b, 250.0f, 0.0f).unwrap();

      Vec<u8> bytes_orig;
      orig.save(bytes_orig);
      const String text_orig = orig.to_text();

      // Pass templates in reverse order on load; resolution is by name, not id.
      const NodeTemplate reversed[2] = {tmpl_b, tmpl_a};
      auto r = Project::load(Span<const u8>(bytes_orig.data(), bytes_orig.size()), false,
                             Span<const NodeTemplate>(reversed, 2u));
      if (!check(r.is_ok(), "load with reordered host templates"))
        return false;
      au::memory::Box<Project> loaded = std::move(r).unwrap();

      const TemplateId new_b = loaded->library().find("HostFormat");
      const TemplateId new_a = loaded->library().find("HostLog");
      const Graph *lmg = loaded->graph(MAIN_GRAPH);

      Vec<u8> bytes_resaved;
      loaded->save(bytes_resaved);

      return check_eq(new_b, BUILTIN_TEMPLATE_COUNT, "HostFormat gets first host id") &&
             check_eq(new_a, BUILTIN_TEMPLATE_COUNT + 1u, "HostLog gets second host id") &&
             check_eq(lmg->node_template(na), new_a, "na resolves by name to new_a") &&
             check_eq(lmg->node_template(nb), new_b, "nb resolves by name to new_b") &&
             check(shape_of(*lmg, na) == iavis::CardShape2D::Note, "na keeps Note shape") &&
             check(shape_of(*lmg, nb) == iavis::CardShape2D::Chamfer, "nb keeps Chamfer shape") &&
             check_eq(loaded->to_text(), text_orig, "to_text still matches original") &&
             check_bytes_eq(Span<const u8>(bytes_resaved.data(), bytes_resaved.size()),
                            Span<const u8>(bytes_orig.data(), bytes_orig.size()),
                            "re-save still byte-identical");
    }

    auto load_without_host_templates() -> bool
    {
      Project orig;
      const PinTypeId t_int = orig.types().find("integer");
      const PinTypeId t_str = orig.types().find("string");
      const TemplateId tid_log = orig.add_template(make_host_note_action(t_int)).unwrap();
      const TemplateId tid_fmt = orig.add_template(make_host_control_pure(t_int, t_str)).unwrap();

      Graph *mg = orig.graph(MAIN_GRAPH);
      const NodeId n_builtin = mg->instantiate(orig.library(), orig.library().find("If-Else"), 0.0f, 0.0f).unwrap();
      const NodeId n_log = mg->instantiate(orig.library(), tid_log, 220.0f, 0.0f).unwrap();
      const NodeId n_fmt = mg->instantiate(orig.library(), tid_fmt, 440.0f, 0.0f).unwrap();

      Vec<u8> bytes;
      orig.save(bytes);

      // Default two-argument call without host templates.
      auto r_eager = Project::load(Span<const u8>(bytes.data(), bytes.size()), false);
      if (!check(r_eager.is_ok(), "load without host templates succeeds"))
        return false;
      au::memory::Box<Project> p = std::move(r_eager).unwrap();
      const Graph *lmg = p->graph(MAIN_GRAPH);

      return check_eq(p->library().count(), BUILTIN_TEMPLATE_COUNT, "only built-in templates in library") &&
             check_eq(lmg->node_template(n_builtin), p->library().find("If-Else"), "built-in still resolves") &&
             check_eq(lmg->node_template(n_log), INVALID_TEMPLATE, "host node n_log has INVALID_TEMPLATE") &&
             check_eq(lmg->node_template(n_fmt), INVALID_TEMPLATE, "host node n_fmt has INVALID_TEMPLATE") &&
             check(shape_of(*lmg, n_log) == iavis::CardShape2D::Panel, "n_log falls back to Auto (Action/Panel)") &&
             check(shape_of(*lmg, n_fmt) == iavis::CardShape2D::Soft, "n_fmt falls back to Auto (Pure/Soft)");
    }

    auto load_duplicate_builtin_bad_templates() -> bool
    {
      Project orig;
      Vec<u8> bytes;
      orig.save(bytes);

      NodeTemplate dup;
      dup.name = "If-Else";
      const Span<const NodeTemplate> host_span(&dup, 1u);

      auto r_lazy = Project::load(Span<const u8>(bytes.data(), bytes.size()), true, host_span);
      auto r_eager = Project::load(Span<const u8>(bytes.data(), bytes.size()), false, host_span);
      return check(r_lazy.is_err() && r_lazy.unwrap_err() == LoadError::BadTemplates,
                   "lazy load duplicate built-in -> LoadError::BadTemplates") &&
             check(r_eager.is_err() && r_eager.unwrap_err() == LoadError::BadTemplates,
                   "eager load duplicate built-in -> LoadError::BadTemplates");
    }

    auto load_bad_templates_other_errors() -> bool
    {
      Project orig;
      const PinTypeId t_int = orig.types().find("integer");
      Vec<u8> bytes;
      orig.save(bytes);
      const Span<const u8> byte_span(bytes.data(), bytes.size());

      // Empty name
      {
        NodeTemplate bad;
        bad.name = "";
        auto r = Project::load(byte_span, true, Span<const NodeTemplate>(&bad, 1u));
        if (!check(r.is_err() && r.unwrap_err() == LoadError::BadTemplates, "empty name -> BadTemplates"))
          return false;
      }

      // Duplicate within host_templates
      {
        const NodeTemplate dups[2] = {make_host_note_action(t_int), make_host_note_action(t_int)};
        auto r = Project::load(byte_span, true, Span<const NodeTemplate>(dups, 2u));
        if (!check(r.is_err() && r.unwrap_err() == LoadError::BadTemplates, "duplicate host -> BadTemplates"))
          return false;
      }

      // Invalid pin type
      {
        NodeTemplate bad;
        bad.name = "BadPin";
        bad.pins.push_back({"X", 999u, PinDirection::Input});
        auto r = Project::load(byte_span, true, Span<const NodeTemplate>(&bad, 1u));
        if (!check(r.is_err() && r.unwrap_err() == LoadError::BadTemplates, "invalid pin type -> BadTemplates"))
          return false;
      }

      // Invalid default value
      {
        NodeTemplate bad;
        bad.name = "BadDefault";
        bad.value_type = ValueType::Integer;
        bad.default_value = "not_an_int";
        auto r = Project::load(byte_span, true, Span<const NodeTemplate>(&bad, 1u));
        if (!check(r.is_err() && r.unwrap_err() == LoadError::BadTemplates, "invalid default -> BadTemplates"))
          return false;
      }

      // File error takes precedence over BadTemplates
      {
        Vec<u8> bad_bytes = bytes;
        bad_bytes[0] = 'X';
        NodeTemplate dup;
        dup.name = "If-Else";
        auto r = Project::load(Span<const u8>(bad_bytes.data(), bad_bytes.size()), true,
                               Span<const NodeTemplate>(&dup, 1u));
        if (!check(r.is_err() && r.unwrap_err() == LoadError::BadMagic,
                   "file error BadMagic beats BadTemplates"))
          return false;
      }

      return true;
    }

    auto lazy_load_decodes_after_load() -> bool
    {
      Project orig;
      const PinTypeId t_int = orig.types().find("integer");
      const PinTypeId t_str = orig.types().find("string");
      const NodeTemplate host_list[2] = {
          make_host_note_action(t_int),
          make_host_control_pure(t_int, t_str),
      };
      const TemplateId tid0 = orig.add_template(host_list[0]).unwrap();
      const TemplateId tid1 = orig.add_template(host_list[1]).unwrap();

      const GraphId g1_id = orig.add_graph("Worker").unwrap();
      Graph *g1 = orig.graph(g1_id);
      const NodeId g1_n0 = g1->instantiate(orig.library(), tid0, 10.0f, 20.0f).unwrap();
      const NodeId g1_n1 = g1->instantiate(orig.library(), tid1, 250.0f, 20.0f).unwrap();

      Signature sig;
      sig.inputs.push_back({"x", t_int});
      const SymbolId fn = orig.add_function("Helper", sig).unwrap();
      const GraphId fn_gid = orig.function_graph(fn);
      Graph *fg = orig.graph(fn_gid);
      const NodeId fn_n = fg->instantiate(orig.library(), tid0, 150.0f, 120.0f).unwrap();

      Vec<u8> bytes_orig;
      orig.save(bytes_orig);
      const String text_orig = orig.to_text();

      const Span<const NodeTemplate> host_span(host_list, 2u);
      auto r = Project::load(Span<const u8>(bytes_orig.data(), bytes_orig.size()), true, host_span);
      if (!check(r.is_ok(), "lazy load succeeds"))
        return false;
      au::memory::Box<Project> loaded = std::move(r).unwrap();

      // Secondary graphs start pending, while host templates are already in the library.
      if (!check(loaded->is_graph_loaded(MAIN_GRAPH), "Main loaded") ||
          !check_not(loaded->is_graph_loaded(g1_id), "Worker graph starts pending") ||
          !check_not(loaded->is_graph_loaded(fn_gid), "Helper function graph starts pending") ||
          !check_eq(loaded->library().find("HostLog"), tid0, "HostLog already in library") ||
          !check_eq(loaded->library().find("HostFormat"), tid1, "HostFormat already in library"))
        return false;

      // Mark read-only before decoding Worker to confirm pending decode still resolves templates.
      loaded->set_read_only(true);
      if (!check_not(loaded->is_graph_loaded(g1_id), "set_read_only does not decode Worker"))
        return false;

      const Graph *lg1 = loaded->graph(g1_id);
      if (!check(lg1 != nullptr && loaded->is_graph_loaded(g1_id), "Worker decoded on access") ||
          !check(lg1->is_read_only(), "Worker is read-only") ||
          !check_eq(lg1->node_template(g1_n0), tid0, "Worker g1_n0 resolves HostLog") ||
          !check_eq(lg1->node_template(g1_n1), tid1, "Worker g1_n1 resolves HostFormat") ||
          !check(shape_of(*lg1, g1_n0) == iavis::CardShape2D::Note, "Worker g1_n0 shape is Note") ||
          !check(shape_of(*lg1, g1_n1) == iavis::CardShape2D::Chamfer, "Worker g1_n1 shape is Chamfer"))
        return false;

      // Decode Helper function graph afterwards as well.
      const Graph *lfg = loaded->graph(fn_gid);
      if (!check(lfg != nullptr && loaded->is_graph_loaded(fn_gid), "Helper decoded on access") ||
          !check_eq(lfg->node_template(fn_n), tid0, "Helper fn_n resolves HostLog") ||
          !check(shape_of(*lfg, fn_n) == iavis::CardShape2D::Note, "Helper fn_n shape is Note"))
        return false;

      Vec<u8> bytes_resaved;
      loaded->save(bytes_resaved);
      return check_eq(loaded->to_text(), text_orig, "to_text matches original") &&
             check_bytes_eq(Span<const u8>(bytes_resaved.data(), bytes_resaved.size()),
                            Span<const u8>(bytes_orig.data(), bytes_orig.size()), "resaved bytes match original");
    }
  };

  const test::AutoRegister<HostTemplatesBlock> _registered;
} // namespace
