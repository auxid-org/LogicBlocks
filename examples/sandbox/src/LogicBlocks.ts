// LogicBlocks: The Visual Logic Engine
//
// Copyright (C) 2026 I-A-S (ias@iasoft.dev)
// Copyright (C) 2026 IASoft (PVT) LTD (contact@iasoft.dev)
//
// This source code is licensed under the Apache License, Version 2.0.
// A copy of this license is included in the LICENSE file at the root of this project,
// and is also available at <https://www.apache.org/licenses/LICENSE-2.0>.

// Must be a full URL: Vite's dev server rewrites "/..." dynamic imports to "...?import" and then
// refuses to serve public/ files that way ("Failed to load url"). Absolute URLs pass through untouched.
const MODULE_URL = new URL(`${import.meta.env.BASE_URL}LogicBlocks_wasm.mjs`, window.location.origin).href;

// Caps the framebuffer on high-density screens so it stays a reasonable size.
const MAX_DPR = 2.0;

// The subset of the Emscripten module this wrapper calls.
export interface LogicBlocksModule {
    _lb_alloc(n: number): number;
    _lb_free(ptr: number): void;
    _lb_initialize(selector: number, fbW: number, fbH: number, cssW: number, cssH: number, dpr: number): void;
    _lb_resize(fbW: number, fbH: number, dpr: number): void;
    _lb_pointer_down(sx: number, sy: number, shift: number): void;
    _lb_pointer_move(sx: number, sy: number): void;
    _lb_pointer_up(sx: number, sy: number): void;
    _lb_wheel(sx: number, sy: number, factor: number): void;
    _lb_double_click(sx: number, sy: number): number;
    _lb_add_card(sx: number, sy: number): void;
    _lb_delete_selected(): void;
    _lb_group_selected(): number;
    _lb_ungroup_selected(): number;
    _lb_undo(): void;
    _lb_redo(): void;
    _lb_cancel(): void;
    _lb_node_value(node: number, outPtr: number, cap: number): number;
    _lb_set_value(node: number, textPtr: number): number;
    _lb_graph_count(): number;
    _lb_graph_name(id: number, outPtr: number, cap: number): number;
    _lb_graph_kind(id: number): number;
    _lb_graph_folder(graph: number, outPtr: number, cap: number): number;
    _lb_graph_key(graph: number, outPtr: number, cap: number): number;
    _lb_subfolder_count(folderPtr: number): number;
    _lb_subfolder_name(folderPtr: number, i: number, outPtr: number, cap: number): number;
    _lb_folder_graph_count(folderPtr: number): number;
    _lb_folder_graph(folderPtr: number, i: number): number;
    _lb_set_read_only(on: number): void;
    _lb_is_read_only(): number;
    _lb_active_graph(): number;
    _lb_open_graph(id: number): number;
    _lb_back(): number;
    _lb_forward(): number;
    _lb_can_back(): number;
    _lb_can_forward(): number;
    _lb_breadcrumb(outPtr: number, cap: number): number;
    _lb_usage_count(): number;
    _lb_usage_label(i: number, outPtr: number, cap: number): number;
    _lb_open_usage(i: number): number;
    _lb_ui_version(): number;
    _lb_save_project(outLenPtr: number): number;
    _lb_load_project(bytesPtr: number, len: number): number;
    _lb_import_lbg(bytesPtr: number, len: number, namePtr: number): number;
    HEAPU8: Uint8Array;
    HEAPU32: Uint32Array;
    lengthBytesUTF8(text: string): number;
    stringToUTF8(text: string, ptr: number, maxBytes: number): void;
    UTF8ToString(ptr: number): string;
}

export interface GraphInfo {
    id: number;
    name: string;
    isFunction: boolean;
}

interface FramebufferSize {
    cssW: number;
    cssH: number;
    fbW: number;
    fbH: number;
    dpr: number;
}

let nextCanvasId = 0;

export class LogicBlocks {
    private _pending: Promise<LogicBlocksModule> | null = null;
    private _canvas: HTMLCanvasElement | null = null;
    private _mod: LogicBlocksModule | null = null;
    private _observer: ResizeObserver | null = null;
    private _inputAbort: AbortController | null = null;
    private _disposed = false;

    // Loads the module and starts the renderer once; attaches resize and input tracking on every
    // call so it pairs with dispose() (React StrictMode mounts, disposes and mounts again in dev).
    async initialize(canvas: HTMLCanvasElement): Promise<LogicBlocksModule> {
        if (this._canvas && this._canvas !== canvas)
            throw new Error("LogicBlocks: already bound to a different canvas");

        this._disposed = false;
        if (!this._pending) {
            this._pending = this._load_and_start(canvas);
            this._pending.catch((err) => {
                console.error("LogicBlocks: failed to initialize", err);
                this._pending = null;
                this._canvas = null;
                this._mod = null;
            });
        }
        const mod = await this._pending;
        if (this._disposed) return mod;

        this._observer?.disconnect();
        this._observer = new ResizeObserver((entries) => {
            const entry = entries[entries.length - 1];
            if (entry) this._on_resize(entry.contentRect.width, entry.contentRect.height);
        });
        this._observer.observe(canvas);

        this._attach_input(canvas, mod);

        return mod;
    }

    dispose(): void {
        this._disposed = true;
        this._observer?.disconnect();
        this._observer = null;
        this._inputAbort?.abort();
        this._inputAbort = null;
    }

    graphs(): GraphInfo[] {
        const mod = this._mod;
        if (!mod) return [];
        const count = mod._lb_graph_count() >>> 0;
        const list: GraphInfo[] = [];
        for (let id = 0; id < count; id++) {
            const name = this._read_string(mod, (ptr, cap) => mod._lb_graph_name(id, ptr, cap));
            const isFunction = (mod._lb_graph_kind(id) >>> 0) === 1;
            list.push({ id, name, isFunction });
        }
        return list;
    }

    activeGraph(): number {
        return this._mod ? (this._mod._lb_active_graph() >>> 0) : 0xFFFFFFFF;
    }

    breadcrumb(): number[] {
        const mod = this._mod;
        if (!mod) return [];
        let cap = 16;
        let ptr = mod._lb_alloc(cap * 4);
        try {
            let count = mod._lb_breadcrumb(ptr, cap) >>> 0;
            if (count === 0) return [];
            if (count > cap) {
                mod._lb_free(ptr);
                cap = count;
                ptr = mod._lb_alloc(cap * 4);
                count = mod._lb_breadcrumb(ptr, cap) >>> 0;
            }
            const n = Math.min(count, cap);
            const base = ptr >>> 2;
            const out: number[] = [];
            for (let i = 0; i < n; i++) {
                out.push((mod.HEAPU32[base + i] ?? 0) >>> 0);
            }
            return out;
        } finally {
            mod._lb_free(ptr);
        }
    }

    openGraph(id: number): boolean {
        return this._mod ? (this._mod._lb_open_graph(id) >>> 0) !== 0 : false;
    }

    back(): boolean {
        return this._mod ? (this._mod._lb_back() >>> 0) !== 0 : false;
    }

    forward(): boolean {
        return this._mod ? (this._mod._lb_forward() >>> 0) !== 0 : false;
    }

    canBack(): boolean {
        return this._mod ? (this._mod._lb_can_back() >>> 0) !== 0 : false;
    }

    canForward(): boolean {
        return this._mod ? (this._mod._lb_can_forward() >>> 0) !== 0 : false;
    }

    usages(): string[] {
        const mod = this._mod;
        if (!mod) return [];
        const count = mod._lb_usage_count() >>> 0;
        const list: string[] = [];
        for (let i = 0; i < count; i++) {
            list.push(this._read_string(mod, (ptr, cap) => mod._lb_usage_label(i, ptr, cap)));
        }
        return list;
    }

    openUsage(i: number): boolean {
        return this._mod ? (this._mod._lb_open_usage(i) >>> 0) !== 0 : false;
    }

    uiVersion(): number {
        return this._mod ? (this._mod._lb_ui_version() >>> 0) : 0;
    }

    saveProject(): Uint8Array {
        const mod = this._mod;
        if (!mod) return new Uint8Array(0);
        const lenPtr = mod._lb_alloc(4);
        let dataPtr = 0;
        try {
            dataPtr = mod._lb_save_project(lenPtr);
            const len = (mod.HEAPU32[lenPtr >>> 2] ?? 0) >>> 0;
            if (!dataPtr || len === 0) return new Uint8Array(0);
            return mod.HEAPU8.slice(dataPtr, dataPtr + len);
        } finally {
            if (dataPtr) mod._lb_free(dataPtr);
            mod._lb_free(lenPtr);
        }
    }

    loadProject(bytes: Uint8Array): number {
        const mod = this._mod;
        if (!mod) return 1;
        const ptr = mod._lb_alloc(Math.max(1, bytes.byteLength));
        try {
            if (bytes.byteLength > 0) mod.HEAPU8.set(bytes, ptr);
            return mod._lb_load_project(ptr, bytes.byteLength) >>> 0;
        } finally {
            mod._lb_free(ptr);
        }
    }

    importLbg(bytes: Uint8Array, name: string): number {
        const mod = this._mod;
        if (!mod) return 1;
        const ptr = mod._lb_alloc(Math.max(1, bytes.byteLength));
        try {
            if (bytes.byteLength > 0) mod.HEAPU8.set(bytes, ptr);
            return this._with_c_string(name, (namePtr) =>
                mod._lb_import_lbg(ptr, bytes.byteLength, namePtr) >>> 0);
        } finally {
            mod._lb_free(ptr);
        }
    }

    private _attach_input(canvas: HTMLCanvasElement, mod: LogicBlocksModule): void {
        this._inputAbort?.abort();
        const controller = new AbortController();
        this._inputAbort = controller;
        const { signal } = controller;

        canvas.addEventListener("pointerdown", (e) => {
            // Left button edits/pans; middle button is forwarded so empty space pans without knowing hit state in JS.
            if (e.button !== 0 && e.button !== 1) return;
            canvas.setPointerCapture(e.pointerId);
            mod._lb_pointer_down(e.offsetX, e.offsetY, e.shiftKey ? 1 : 0);
        }, { signal });

        canvas.addEventListener("pointermove", (e) => {
            mod._lb_pointer_move(e.offsetX, e.offsetY);
        }, { signal });

        const onPointerEnd = (e: PointerEvent): void => {
            mod._lb_pointer_up(e.offsetX, e.offsetY);
        };
        canvas.addEventListener("pointerup", onPointerEnd, { signal });
        canvas.addEventListener("pointercancel", onPointerEnd, { signal });

        canvas.addEventListener("wheel", (e) => {
            // Prevent page scroll while zooming the canvas.
            e.preventDefault();
            mod._lb_wheel(e.offsetX, e.offsetY, Math.exp(-e.deltaY * 0.0015));
        }, { passive: false, signal });

        canvas.addEventListener("dblclick", (e) => {
            // WASM returns u32 as signed i32 in JS, so normalize with >>> 0 before checking 0xFFFFFFFF.
            const node = mod._lb_double_click(e.offsetX, e.offsetY) >>> 0;
            if (node === 0xFFFFFFFF) return;
            const current = this._read_node_value(mod, node);
            const next = window.prompt("Value", current);
            if (next !== null) {
                this._with_c_string(next, (ptr) => mod._lb_set_value(node, ptr));
            }
        }, { signal });

        canvas.addEventListener("contextmenu", (e) => {
            e.preventDefault();
        }, { signal });

        window.addEventListener("keydown", (e) => {
            const target = e.target;
            if (target instanceof HTMLElement) {
                if (target.tagName === "INPUT" || target.tagName === "TEXTAREA" || target.isContentEditable) {
                    return;
                }
            }
            const modKey = e.ctrlKey || e.metaKey;
            const key = e.key.toLowerCase();
            if (e.key === "Delete" || e.key === "Backspace") {
                e.preventDefault();
                mod._lb_delete_selected();
            } else if (modKey && key === "z" && !e.altKey) {
                e.preventDefault();
                if (e.shiftKey) mod._lb_redo();
                else mod._lb_undo();
            } else if (modKey && key === "g" && !e.altKey) {
                e.preventDefault();
                if (e.shiftKey) mod._lb_ungroup_selected();
                else mod._lb_group_selected();
            } else if (modKey && key === "y" && !e.shiftKey && !e.altKey) {
                e.preventDefault();
                mod._lb_redo();
            } else if (e.key === "Escape") {
                e.preventDefault();
                mod._lb_cancel();
            } else if (e.altKey && !modKey && !e.shiftKey && e.key === "ArrowLeft") {
                e.preventDefault();
                mod._lb_back();
            } else if (e.altKey && !modKey && !e.shiftKey && e.key === "ArrowRight") {
                e.preventDefault();
                mod._lb_forward();
            }
        }, { signal });
    }

    private _read_string(mod: LogicBlocksModule, fn: (ptr: number, cap: number) => number): string {
        let cap = 256;
        let ptr = mod._lb_alloc(cap);
        try {
            const len = fn(ptr, cap) >>> 0;
            if (len >= cap) {
                mod._lb_free(ptr);
                cap = len + 1;
                ptr = mod._lb_alloc(cap);
                fn(ptr, cap);
            }
            return mod.UTF8ToString(ptr);
        } finally {
            mod._lb_free(ptr);
        }
    }

    private _read_node_value(mod: LogicBlocksModule, node: number): string {
        return this._read_string(mod, (ptr, cap) => mod._lb_node_value(node, ptr, cap));
    }

    private async _load_and_start(canvas: HTMLCanvasElement): Promise<LogicBlocksModule> {
        this._canvas = canvas;
        if (!navigator.gpu)
            throw new Error("WebGPU unavailable (navigator.gpu is missing)");

        const { default: createLogicBlocksModule } = await import(/* @vite-ignore */ MODULE_URL);
        const mod: LogicBlocksModule = await createLogicBlocksModule();
        this._mod = mod;

        const rect = canvas.getBoundingClientRect();
        const size = this._apply_size(rect.width, rect.height);
        // C++ copies the selector, so the temporary string can be freed right after the call.
        this._with_c_string(this._selector_for(canvas), (ptr) =>
            mod._lb_initialize(ptr, size.fbW, size.fbH, size.cssW, size.cssH, size.dpr));
        return mod;
    }

    // Gives the canvas a page-unique id (unless it already has one) and returns a selector for it.
    private _selector_for(canvas: HTMLCanvasElement): string {
        if (!canvas.id) {
            let id: string;
            do id = `logicblocks-canvas-${nextCanvasId++}`;
            while (document.getElementById(id));
            canvas.id = id;
        }
        return `#${CSS.escape(canvas.id)}`;
    }

    private _on_resize(cssW: number, cssH: number): void {
        if (!this._canvas || !this._mod) return;
        const size = this._apply_size(cssW, cssH);
        this._mod._lb_resize(size.fbW, size.fbH, size.dpr);
    }

    // Computes the framebuffer size for a CSS size and applies it to the canvas element.
    private _apply_size(cssW: number, cssH: number): FramebufferSize {
        const dpr = Math.min(window.devicePixelRatio || 1, MAX_DPR);
        const w = Math.max(1, cssW);
        const h = Math.max(1, cssH);
        const fbW = Math.max(1, Math.round(w * dpr));
        const fbH = Math.max(1, Math.round(h * dpr));
        const canvas = this._canvas;
        if (canvas && (canvas.width !== fbW || canvas.height !== fbH)) {
            canvas.width = fbW;
            canvas.height = fbH;
        }
        return { cssW: w, cssH: h, fbW, fbH, dpr };
    }

    private _with_c_string<T>(text: string, fn: (ptr: number) => T): T {
        const mod = this._mod;
        if (!mod) throw new Error("LogicBlocks: module not loaded");

        const bytes = mod.lengthBytesUTF8(text) + 1;
        const ptr = mod._lb_alloc(bytes);
        try {
            mod.stringToUTF8(text, ptr, bytes);
            return fn(ptr);
        } finally {
            mod._lb_free(ptr);
        }
    }
}
