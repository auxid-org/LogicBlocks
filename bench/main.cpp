// LogicBlocks: The Visual Logic Engine
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
// Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
//
// This source code is licensed under the Apache License, Version 2.0.
// A copy of this license is included in the LICENSE file at the root of this project,
// and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.

#include <auxid/macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <utility>

import auxid;
import logicblocks;

using namespace au;
using namespace lb;

namespace
{
  [[nodiscard]] auto parse_u32_arg(const char *arg, u32 fallback) noexcept -> u32
  {
    if (!arg || *arg == '\0')
      return fallback;
    char *end = nullptr;
    const unsigned long val = std::strtoul(arg, &end, 10);
    if (!end || *end != '\0')
      return fallback;
    return static_cast<u32>(val);
  }

  [[nodiscard]] auto ns_to_ms(u64 dt_ns) noexcept -> f64
  {
    return static_cast<f64>(dt_ns) / 1e6;
  }

  [[nodiscard]] auto ns_to_us(u64 dt_ns) noexcept -> f64
  {
    return static_cast<f64>(dt_ns) / 1e3;
  }

  [[nodiscard]] auto bytes_to_mb(usize bytes) noexcept -> f64
  {
    return static_cast<f64>(bytes) / (1024.0 * 1024.0);
  }
} // namespace

int main(int argc, char *argv[])
{
  auxid::MainThreadGuard _main_thread_guard;

  StressOptions opts{};
  if (argc > 1)
    opts.graphs = parse_u32_arg(argv[1], opts.graphs);
  if (argc > 2)
    opts.functions = parse_u32_arg(argv[2], opts.functions);
  if (argc > 3)
    opts.tiles_per_graph = parse_u32_arg(argv[3], opts.tiles_per_graph);
  if (argc > 4)
    opts.calls_per_graph = parse_u32_arg(argv[4], opts.calls_per_graph);

  au::memory::Box<Project> gen_proj = au::memory::make_box<Project>();
  const u64 t_gen0 = au::time::monotonic_ns();
  auto r_gen = build_stress_project(*gen_proj, opts);
  const u64 t_gen1 = au::time::monotonic_ns();
  if (r_gen.is_err())
  {
    std::fprintf(stderr, "build_stress_project failed (error %u)\n", static_cast<unsigned>(r_gen.unwrap_err()));
    return 1;
  }
  const StressReport rep = r_gen.unwrap();

  const u32 gcount = gen_proj->graph_count();
  const u64 t_fin0 = au::time::monotonic_ns();
  for (GraphId gid = 0u; gid < gcount; ++gid)
    gen_proj->graph(gid)->scene().finalize();
  const u64 t_fin1 = au::time::monotonic_ns();

  Vec<u8> bytes;
  const u64 t_save0 = au::time::monotonic_ns();
  gen_proj->save(bytes);
  const u64 t_save1 = au::time::monotonic_ns();
  const usize save_bytes = bytes.size();

  // Free generated project before loading so peak memory stays bounded.
  gen_proj.reset();

  const Span<const u8> byte_span(bytes.data(), bytes.size());

  const u64 t_lazy0 = au::time::monotonic_ns();
  auto r_lazy = Project::load(byte_span, true);
  const u64 t_lazy1 = au::time::monotonic_ns();
  if (r_lazy.is_err())
  {
    std::fprintf(stderr, "Project::load(lazy=true) failed (error %u)\n", static_cast<unsigned>(r_lazy.unwrap_err()));
    return 1;
  }
  au::memory::Box<Project> lazy_proj = std::move(r_lazy).unwrap();

  const GraphId mid_gid = gcount / 2u;
  const u64 t_open0 = au::time::monotonic_ns();
  (void)lazy_proj->graph(mid_gid);
  const u64 t_open1 = au::time::monotonic_ns();

  lazy_proj.reset();

  const u64 t_eager0 = au::time::monotonic_ns();
  auto r_eager = Project::load(byte_span, false);
  const u64 t_eager1 = au::time::monotonic_ns();
  if (r_eager.is_err())
  {
    std::fprintf(stderr, "Project::load(lazy=false) failed (error %u)\n", static_cast<unsigned>(r_eager.unwrap_err()));
    return 1;
  }
  au::memory::Box<Project> eager_proj = std::move(r_eager).unwrap();

  {
    Vec<u8> empty;
    bytes.swap(empty);
  }

  constexpr u32 SWITCH_ITERS = 200u;
  Workspace ws(*eager_proj);
  Editor ed(ws.active_graph(), ws.active_history(), eager_proj->library());
  const u64 t_sw0 = au::time::monotonic_ns();
  for (u32 i = 0u; i < SWITCH_ITERS; ++i)
  {
    (void)ws.open(i % gcount);
    ed.bind(ws.active_graph(), ws.active_history());
  }
  const u64 t_sw1 = au::time::monotonic_ns();

  const Graph *mid_graph = eager_proj->graph(mid_gid);
  const Scene2D &mid_scene = mid_graph->scene();
  const iavis::RectItems2D items = mid_scene.card_items();

  Camera2D cam_tile{};
  cam_tile.set_viewport(1920.0f, 1080.0f, 1.0f);
  cam_tile.origin_x = 0.0;
  cam_tile.origin_y = static_cast<f64>(STRESS_TILES_TOP);
  cam_tile.zoom = 1.0f;

  Aabb2D graph_bounds{};
  for (u32 i = 0u; i < mid_scene.card_count(); ++i)
  {
    if (mid_scene.is_card_live(i))
    {
      const Card2D &c = mid_scene.cards[i];
      graph_bounds.expand(c.x, c.y, c.x + c.w, c.y + c.h);
    }
  }

  Camera2D cam_fit{};
  cam_fit.set_viewport(1920.0f, 1080.0f, 1.0f);
  cam_fit.zoom = 0.1f;
  if (graph_bounds.is_valid())
  {
    const f64 cx = 0.5 * (static_cast<f64>(graph_bounds.min_x) + static_cast<f64>(graph_bounds.max_x));
    const f64 cy = 0.5 * (static_cast<f64>(graph_bounds.min_y) + static_cast<f64>(graph_bounds.max_y));
    cam_fit.origin_x = cx - 0.5 * static_cast<f64>(cam_fit.viewport_w) / static_cast<f64>(cam_fit.zoom);
    cam_fit.origin_y = cy - 0.5 * static_cast<f64>(cam_fit.viewport_h) / static_cast<f64>(cam_fit.zoom);
  }

  constexpr u32 QUERY_ITERS = 200u;
  Vec<u32> out;
  volatile usize sink = 0u;

  const u64 t_qt0 = au::time::monotonic_ns();
  for (u32 i = 0u; i < QUERY_ITERS; ++i)
  {
    mid_scene.index.query_frustum(cam_tile.visible_bounds(24.0f), 2000u, items, out);
    sink += out.size();
  }
  const u64 t_qt1 = au::time::monotonic_ns();
  const u32 tile_count = static_cast<u32>(out.size());

  const u64 t_qf0 = au::time::monotonic_ns();
  for (u32 i = 0u; i < QUERY_ITERS; ++i)
  {
    mid_scene.index.query_frustum(cam_fit.visible_bounds(24.0f), 2000u, items, out);
    sink += out.size();
  }
  const u64 t_qf1 = au::time::monotonic_ns();
  const u32 fit_count = static_cast<u32>(out.size());
  (void)sink;

  usize scene_mem_bytes = 0u;
  for (GraphId gid = 0u; gid < gcount; ++gid)
  {
    const Graph *g = eager_proj->graph(gid);
    if (g)
      scene_mem_bytes += g->scene().memory_bytes();
  }

  std::printf("generate: %.2f ms\n", ns_to_ms(t_gen1 - t_gen0));
  std::printf("graphs: %u\n", static_cast<unsigned>(rep.graphs));
  std::printf("functions: %u\n", static_cast<unsigned>(rep.functions));
  std::printf("nodes: %u\n", static_cast<unsigned>(rep.nodes));
  std::printf("edges: %u\n", static_cast<unsigned>(rep.edges));
  std::printf("calls: %u\n", static_cast<unsigned>(rep.calls));
  std::printf("finalize: %.2f ms\n", ns_to_ms(t_fin1 - t_fin0));
  std::printf("save: %.2f ms\n", ns_to_ms(t_save1 - t_save0));
  std::printf("save size: %.2f MB\n", bytes_to_mb(save_bytes));
  std::printf("load lazy: %.2f ms\n", ns_to_ms(t_lazy1 - t_lazy0));
  std::printf("load eager: %.2f ms\n", ns_to_ms(t_eager1 - t_eager0));
  std::printf("first open: %.2f ms\n", ns_to_ms(t_open1 - t_open0));
  std::printf("switch: %.2f us\n", ns_to_us(t_sw1 - t_sw0) / static_cast<f64>(SWITCH_ITERS));
  std::printf("visible query tile: %.2f us\n", ns_to_us(t_qt1 - t_qt0) / static_cast<f64>(QUERY_ITERS));
  std::printf("visible query tile count: %u\n", static_cast<unsigned>(tile_count));
  std::printf("visible query fit: %.2f us\n", ns_to_us(t_qf1 - t_qf0) / static_cast<f64>(QUERY_ITERS));
  std::printf("visible query fit count: %u\n", static_cast<unsigned>(fit_count));
  std::printf("memory: %.2f MB\n", bytes_to_mb(scene_mem_bytes));

  return 0;
}
