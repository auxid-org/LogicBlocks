# LogicBlocksEvolution

Evolved engine of original 2019 LogicBlocks project by IASoft PVT LTD

## CI

[CI](.github/workflows/ci.yaml) runs on every push and pull request to `main`. It builds with Clang on Linux x64 (and runs the tests), with MSVC on Windows x64 and with Emscripten for WebAssembly, each at C++20 and C++23. It also lints and builds the [web sandbox](examples/sandbox) and checks `AI-Human-Map.md`.

## AI-Human Map

[AI-Human-Map.md](AI-Human-Map.md) records which parts of LogicBlocks were written by people and which by AI, with the model named for each part. Run `python3 tools/authorship_map.py` when you change the code. CI checks it.
