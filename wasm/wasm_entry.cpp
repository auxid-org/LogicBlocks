#include <auxid/macros.hpp>

#include <cstdio>
#include <cstdlib>
#include <emscripten.h>
#include <webgpu/webgpu.h>

import auxid;
import iaghi;
import iavis.canvas2d;
import LogicBlocks;

using namespace au;
using namespace lb;

namespace
{
  iavis::Canvas2D g_canvas{};
  bool g_auxid_inited = false;

  auto ensure_initialized() -> void
  {
    if (!g_auxid_inited)
    {
      auxid::initialize_main_thread();
      g_auxid_inited = true;
    }
  }

  auto create_canvas_surface(void *instance_handle, void *user_data) -> void *
  {
    const auto *selector = static_cast<const char *>(user_data);
    WGPUEmscriptenSurfaceSourceCanvasHTMLSelector canvas_src = WGPU_EMSCRIPTEN_SURFACE_SOURCE_CANVAS_HTML_SELECTOR_INIT;
    canvas_src.selector = WGPUStringView{selector, selector ? WGPU_STRLEN : 0u};

    WGPUSurfaceDescriptor desc = WGPU_SURFACE_DESCRIPTOR_INIT;
    desc.nextInChain = &canvas_src.chain;
    return wgpuInstanceCreateSurface(static_cast<WGPUInstance>(instance_handle), &desc);
  }
} // namespace

extern "C"
{
  EMSCRIPTEN_KEEPALIVE auto lb_alloc(usize n) -> u8 *
  {
    // SAFETY: matched by lb_free.
    return static_cast<u8 *>(memory::HeapAllocator::alloc(n));
  }

  EMSCRIPTEN_KEEPALIVE auto lb_free(u8 *ptr) -> void
  {
    // SAFETY: ptr came from lb_alloc.
    memory::HeapAllocator::free(ptr);
  }

  EMSCRIPTEN_KEEPALIVE auto logicblocks_init(const char *canvas_selector, u32 fb_w, u32 fb_h, f32 css_w, f32 css_h,
                                             f32 dpr) -> i32
  {
    ensure_initialized();

    const iavis::Canvas2DInitInfo info{
        .app_name = "LogicBlocks",
        .framebuffer_width = fb_w,
        .framebuffer_height = fb_h,
        .validation_enabled = true,
        .surface_callback = create_canvas_surface,
        .surface_user_data = const_cast<char *>(canvas_selector),
    };
    g_canvas.init_async(info);

    return 0;
  }

  EMSCRIPTEN_KEEPALIVE auto logicblocks_canvas_resize(u32 width, u32 height) -> void
  {
    g_canvas.resize(width, height);
  }
} // extern "C"
