#include <auxid/macros.hpp>

#include <cstdio>
#include <emscripten.h>

import auxid;
import iaghi;
import LogicBlocks;

using namespace au;
using namespace lb;

namespace
{
  bool g_auxid_inited = false;

  auto ensure_initialized() -> void
  {
    if (!g_auxid_inited)
    {
      auxid::initialize_main_thread();
      g_auxid_inited = true;
    }
  }
} // namespace

extern "C"
{
  EMSCRIPTEN_KEEPALIVE auto logicblocks_init() -> i32
  {
    ensure_initialized();
    printf("Hello from LogicBlocks\n");
    return 0;
  }

  EMSCRIPTEN_KEEPALIVE auto logicblocks_canvas_resize(u32 width, u32 height) -> void
  {
  }
} // extern "C"
