<div align="center">
  <img src="logo.png" alt="LogicBlocks Logo" width="190" style="border-radius: 1.15rem;"/>
  <br/>

  <img src="https://img.shields.io/badge/license-Apache_2.0-darkblue.svg" alt="License"/>
  <img src="https://img.shields.io/badge/standard-C%2B%2B20-darkred.svg" alt="C++ Standard"/>
  <img src="https://img.shields.io/badge/compiler-MSVC | Clang | Emscripten-darkgreen.svg" alt="Compiler"/>
  <img src="https://img.shields.io/badge/platforms-Linux | Windows | WASM-darkslateblue.svg" alt="Platforms"/>

  <p style="padding-top: 0.2rem;">
    <b>LogicBlocks: The Visual Logic Engine</b>
  </p>
</div>

LogicBlocks is a node-based visual logic engine: you build logic by placing blocks and wiring their ports together. It is the C++20 successor to the original 2019 LogicBlocks by IASoft (PVT) LTD, built on [Auxid](https://github.com/auxid-org/LibAuxid), [IAGHI](https://github.com/auxid-org/IAGHI) and [IAVis](https://github.com/auxid-org/IAVis). The editor canvas is drawn by IAVis Canvas2D, with **Vulkan** on desktop and **WebGPU** in the browser (via Emscripten).

> LogicBlocks is at an early stage. `lb::Engine` draws and edits a large wired block graph (the demo scene), and the web sandbox drives it through the WebAssembly entry. Real logic blocks are not in yet.

## Targets & Modules

| CMake Target | C++20 Modules | Dependencies | Platforms | What it provides |
| --- | --- | --- | --- | --- |
| `LogicBlocks` | `logicblocks`, `logicblocks.types`, `logicblocks.engine` (namespace `lb`) | `libauxid`, `IAVisCore`, `IAVisCanvas2D`, `IAGHI` | Linux, Windows, WASM | The engine library: `lb::Engine` owns the canvas, camera and scene and handles input. It re-exports `auxid` and the IAVis modules it uses |
| `LogicBlocks_wasm` | — | `LogicBlocks` | WASM (WebGPU) | `LogicBlocks_wasm.mjs` + `.wasm`, an ES module that drives a Canvas2D scene in an HTML canvas |
| `TestSuite` | — | `LogicBlocks` | Linux, Windows, WASM | Unit tests on Auxid's test runner |

## Quick start (web sandbox)

The sandbox in [examples/sandbox](examples/sandbox) is a React + Vite page that loads the WebAssembly build and renders a 60 × 50 grid of 3,000 blocks wired together. It needs [Emscripten](https://emscripten.org), Node.js and a browser with WebGPU.

```bash
git clone --recursive https://github.com/auxid-org/LogicBlocks.git
cd LogicBlocks

emcmake cmake --preset LogicBlocks-wasm32-emscripten
cmake --build --preset LogicBlocks-wasm32-emscripten --config Release

cd examples/sandbox
npm install
npm run dev
```

Building `LogicBlocks_wasm` copies `LogicBlocks_wasm.mjs` and `LogicBlocks_wasm.wasm` into `examples/sandbox/public`, so rebuild it and reload the page after changing the C++.

In your own page, [LogicBlocks.ts](examples/sandbox/src/LogicBlocks.ts) does the loading. Give it a canvas and it loads the module, gives the canvas a unique id if it has none, starts the renderer and keeps the framebuffer sized to the canvas:

```ts
import { LogicBlocks } from './LogicBlocks';

const lb = new LogicBlocks();
await lb.initialize(canvas);  // rejects (and logs) if WebGPU is missing or loading fails
// ...
lb.dispose();                 // stops resize tracking
```

The WebAssembly build is single-threaded (`AUXID_WASM_THREADS` is off), so the page needs no cross-origin isolation headers.

## Using it from CMake

```cmake
include(FetchContent)

FetchContent_Declare(
  LogicBlocks
  GIT_REPOSITORY https://github.com/auxid-org/LogicBlocks.git
  GIT_TAG        main  # pin a commit
)
FetchContent_MakeAvailable(LogicBlocks)

add_executable(my_app main.cpp)
set_target_properties(my_app PROPERTIES CXX_SCAN_FOR_MODULES ON)
target_link_libraries(my_app PRIVATE LogicBlocks)
```

```cpp
import logicblocks;  // also brings in auxid
```

If a parent project already provides `libauxid`, LogicBlocks reuses it. IAGHI and IAVis are downloaded at configure time. If an IAVis checkout sits next to the repository (`../IAVis`), it is used instead.

LogicBlocks and everything linked into it use Auxid's compile flags: no exceptions and no RTTI. They must also share one C++ standard. The default is C++20, so set `CMAKE_CXX_STANDARD` before `FetchContent_MakeAvailable` if you want a newer one.

## Building & Testing

### CMake Options

| Option | Default | Description |
| --- | --- | --- |
| `LogicBlocks_BUILD_TESTS` | `ON` (top-level) | Build `TestSuite` |

### Desktop (Linux / Windows)

```bash
cmake --preset LogicBlocks-x64-linux
cmake --build --preset LogicBlocks-x64-linux --config Release
ctest --preset LogicBlocks-x64-linux
```

On Windows use the `LogicBlocks-x64-windows-msvc` preset. On an Apple Silicon Mac use `LogicBlocks-arm64-darwin`: it needs Homebrew LLVM (`brew install llvm ninja`), because AppleClang can't build C++20 modules, and the Vulkan SDK (installed system-wide by its installer; otherwise set `VULKAN_SDK` to its `macOS` folder). [CMakePresets.json](CMakePresets.json) also has presets for ARM64, GCC and MinGW.

### WebAssembly / WebGPU (Emscripten)

```bash
emcmake cmake --preset LogicBlocks-wasm32-emscripten
cmake --build --preset LogicBlocks-wasm32-emscripten --config Release
```

To embed LogicBlocks in your own WASM executable, link `LogicBlocks_wasm_entry` (an `OBJECT` library exposing `wasm/` for `#include <wasm_entry.hpp>`) with the same Emscripten link options as `LogicBlocks_wasm` and call `lb::wasm::set_host_templates(...)` at startup before the page invokes `lb_load_project`. All `lb_*` entry exports are preserved, including `lb_graph_folder`, `lb_graph_key`, `lb_subfolder_count`, `lb_subfolder_name`, `lb_folder_graph_count`, `lb_folder_graph`, `lb_set_read_only`, and `lb_is_read_only`.

[CI](.github/workflows/ci.yaml) runs on every push and pull request to `main`. It builds with Clang on Linux x64 (and runs the tests), with MSVC on Windows x64 and with Emscripten for WebAssembly, each at C++20 and C++23. It also lints and builds the web sandbox and checks `AI-Human-Map.md`.

## Who wrote what

[AI-Human-Map.md](AI-Human-Map.md) records which parts of LogicBlocks were written by people and which by AI, with the model named for each part. Run `python3 tools/authorship_map.py` when you change the code. CI checks it.

## License

Copyright © 2026 IASoft (PVT) LTD. Licensed under the [Apache License, Version 2.0](LICENSE).

LogicBlocks downloads IAGHI and IAVis at configure time, and the web sandbox installs React and Vite from npm. Each has its own license.
