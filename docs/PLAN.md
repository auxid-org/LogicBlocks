# LogicBlocks Implementation Plan

This is the plan for building LogicBlocks from today's skeleton. Each milestone is one or more pull requests that merge once CI is green. Update this file when a decision changes, and tick off milestones as they land.

## Scope

- LogicBlocks is an **editor and visualiser**. It does not execute graphs. Projects are saved to and loaded from `.lbp` files, and other tools export to that format. Execution may come later as its own milestone.
- Nesting is done with **functions**: a function is its own graph, and other graphs call it. Collapsible groups inside a graph are milestone 7.
- Storage is **binary only**. There is no JSON or other text format to parse. A write-only text dump exists for debugging and for test expectations.

## Prior work

`Dev/engine` is a scratch implementation, mostly written by Gemini. It is a reference, not a base. Code is rewritten module by module with tests. These ideas carry over:

- Pin compatibility. Exec pins connect only to Exec pins. Data pins connect when their types match or when either side is `any`. An edge always joins an output to an input on two different nodes.
- Value validation for boolean, integer, float and string values.
- Undo by tombstones. Deleted nodes and edges stay in place with a flag set, so every step can be undone by flipping the flag back, and ids stay valid.
- The LBG1 binary layout: a header, a chunk table, columnar chunks, optional LZ4, and an optional prebuilt BVH. It is validated on load.

These are not carried over:

- `Graph` inheriting from `iavis::Scene2D`, which mixes editor rules with render records.
- Node templates as a hard-coded array.
- One `Engine` class that does everything.
- The JSON loader and exporter.
- Its BVH adapter and label cache. IAVis now provides both.

The scratch design keeps all declarations in one graph, which is why its Lean exporter lays every declaration side by side. With projects, each declaration gets its own graph and references become call nodes.

## Data model

```
Project
├── TypeRegistry      pin types, shared by every graph so signatures compare across graphs
├── NodeLibrary       built-in node definitions as data (If-Else, For Loop, Cast, ...)
├── SymbolTable       name -> SymbolId -> defining GraphId, plus a reverse index of call sites
└── Graph[GraphId]    kind: Main | Function
    ├── nodes, pins, edges (columns)
    ├── Scene2D       render records and BVH, owned by the graph (not a base class)
    └── History       undo and redo for this graph
```

- A `GraphId` is a dense index in memory. On disk every graph also has a stable string id, so references do not depend on load order.
- Node kinds:
  - `Builtin(TemplateId)`: comes from the `NodeLibrary`.
  - `Value`.
  - `Call(SymbolId)`.
  - `Entry` and `Return`: only in function graphs, one of each.
- A function's signature is the output pins of its Entry node (the parameters) and the input pins of its Return node (the results).
- A call node's pins come from the signature of the function it calls. When a signature changes, the project updates every call site through the reverse index. An edge whose pin no longer exists is flagged as an error, never deleted silently.
- Renaming a function changes the name stored for its `SymbolId`. Call sites hold the `SymbolId`, not the name, so they need no edits.
- Project-level edits, such as creating, deleting or renaming a function, have their own undo history next to the per-graph ones.

## Navigation

A `Workspace` sits next to the `Project` and holds:

- the active `GraphId`;
- a view state per graph (camera and selection), restored on return;
- back and forward stacks, like a browser;
- the breadcrumb of graphs visited.

Behaviour:

- Double-clicking a call node opens the function's graph and moves the camera to its Entry node. The jump goes on the back stack.
- Double-clicking an Entry node lists the function's call sites ("find usages"). Choosing one opens that graph and moves the camera to the call.
- A call to a missing function is flagged as an error and cannot be opened.
- One `iavis::Canvas2D` draws the active graph. Switching graphs points the scene data at the other graph's records and bumps the generation, which forces one full upload. Each graph keeps its own BVH, so switching does not rebuild anything.

## File format: `.lbp`

One binary file, in the style of LBG1:

- Header: magic, version, flags and a hash of the payload.
- Project table: the string table, type registry, symbol table and graph directory. The directory holds each graph's id, kind and name, and the offset and size of its chunks.
- Graph chunks: columnar node, pin and edge data, optionally LZ4-compressed, with an optional prebuilt BVH.

Graphs load lazily. Opening a project reads only the project table, and a graph's chunks are decoded the first time it is opened. This keeps very large projects, such as one exported from a Lean library, fast to open.

Every read is bounds-checked, and the hash is checked before anything is decoded. A malformed file returns an error and leaves the open project as it was.

`lbp-dump`, and `Project::to_text()` as an API call, write a stable, diffable text description of a project. There is no parser for that text.

## Milestones

1. **Graph core.**
   - `TypeRegistry`, `NodeLibrary` and `Graph` with multi-pin nodes, typed edges and the compatibility rules.
   - Unit tests for each.
   - The sandbox's demo grid is replaced by real nodes.
2. **Editing.**
   - Pin hit-testing, and dragging wires with snapping and a preview.
   - Selecting and deleting edges, editing values, and undo and redo.
   - Pin labels at LOD 0.
3. **Project and symbols.**
   - `Project` and `SymbolTable`.
   - Function graphs with Entry and Return nodes, and call nodes.
   - Updating call sites when a signature changes, and find usages.
4. **Navigation.**
   - `Workspace` and opening a graph focused on a node.
   - Double-clicking into a function, and back and forward.
   - In the sandbox: a graph list, a breadcrumb and back and forward buttons.
5. **Persistence.**
   - `.lbp` read and write, with lazy graph loading.
   - Round-trip and malformed-file tests.
   - `lbp-dump`.
   - Import of single-graph `.lbg` files.
6. **Scale.**
   - A stress generator that builds projects with many graphs and about 1M nodes in total.
   - Benchmarks for load time, graph switching and frame time.
   - Later, in the lean4 fork, an exporter that writes `.lbp` with one graph per declaration.
7. **Collapsible groups.**
   - Groups inside a graph that collapse to a single card with the boundary pins, and expand again.
