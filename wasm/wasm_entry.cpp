#include <auxid/macros.hpp>

#include <emscripten.h>

import auxid;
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
    return 0;
  }

  // TODO: Add exported WASM C ABI functions
} // extern "C"
