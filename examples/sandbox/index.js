import createLogicBlocksModule from "./LogicBlocks_wasm.mjs";
import { attachCanvasInput, defineStruct, loadWasmModule, startFrameLoop, watchCanvasSize, withCString } from "./iavis-canvas.js";

const canvas = document.getElementById("canvas");
const hud = document.getElementById("hud");
if (!navigator.gpu) {
    hud.textContent = "This browser has no WebGPU (navigator.gpu is missing).";
    throw new Error("WebGPU unavailable");
}

let lb_initialized = false;
const mod = await loadWasmModule("LogicBlocks_wasm", createLogicBlocksModule, { canvas });
globalThis.lb = mod;

watchCanvasSize(canvas, (fbW, fbH, _cssW, _cssH, dpr) => {
    if (!lb_initialized) {
        withCString(mod, "canvas", (ptr) => {
            mod._lb_initialize(ptr, 1280, 720, 1280, 720, 1.0);
            lb_initialized = true;
        }, {
            alloc: mod._lb_alloc,
            free: mod._lb_free,
        });
    }
    mod._c2d_resize(fbW, fbH, dpr);
});
attachCanvasInput(canvas, {
    down: (x, y, _button, mods) => mod._c2d_pointer_down(x, y, mods.shift ? 1 : 0),
    move: (x, y) => mod._c2d_pointer_move(x, y),
    up: () => mod._c2d_pointer_up(),
    wheel: (x, y, factor) => mod._c2d_wheel(x, y, factor),
    dblclick: (x, y) => mod._c2d_add_card(x, y),
});
window.addEventListener("keydown", (e) => {
    if (e.key === "Delete" || e.key === "Backspace") mod._c2d_delete_selected();
});

// Mirrors the u32 out[10] written by c2d_stats().
const Stats = defineStruct({
    status: "u32", lod: "u32", zoomMilli: "u32", visible: "u32", glyphs: "u32",
    clusters: "u32", selected: "u32", cards: "u32", pending: "u32", textHits: "u32",
});
const statsPtr = mod._lb_alloc(Stats.size);
const lodNames = ["LOD 0 (full)", "LOD 1 (GPU-culled)", "LOD 2 (BVH clusters)"];
const states = ["failed", "starting", "ready"];

// The engine renders from emscripten_set_main_loop; this loop only refreshes the HUD.
startFrameLoop(() => { }, {
    onStats: ({ fps }) => {
        mod._c2d_stats(statsPtr);
        const s = Stats.read(mod, statsPtr);
        hud.textContent =
            `WebGPU: ${states[s.status]}   ${lodNames[s.lod]}   zoom ${(s.zoomMilli / 1000).toFixed(2)}   ${fps.toFixed(0)} fps\n` +
            `${s.cards.toLocaleString()} cards · visible ${s.visible} · glyphs ${s.glyphs} (cached runs ${s.textHits}) · ` +
            `clusters ${s.clusters} · selected ${s.selected} · outside BVH ${s.pending}\n` +
            `Drag a card to move it · Shift+click to multi-select · double-click to add · Delete to hide · wheel to zoom`;
    },
});
