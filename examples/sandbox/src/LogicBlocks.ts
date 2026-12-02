// LogicBlocks: Evolved Engine of the 2019 LogicBlocks Project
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
    lengthBytesUTF8(text: string): number;
    stringToUTF8(text: string, ptr: number, maxBytes: number): void;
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

    // Loads the module and starts the renderer once; attaches resize tracking on every call, so it
    // pairs with dispose() (React StrictMode mounts, disposes and mounts again in dev).
    async initialize(canvas: HTMLCanvasElement): Promise<LogicBlocksModule> {
        if (this._canvas && this._canvas !== canvas)
            throw new Error("LogicBlocks: already bound to a different canvas");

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

        this._observer?.disconnect();
        this._observer = new ResizeObserver((entries) => {
            const entry = entries[entries.length - 1];
            if (entry) this._on_resize(entry.contentRect.width, entry.contentRect.height);
        });
        this._observer.observe(canvas);

        return mod;
    }

    dispose(): void {
        this._observer?.disconnect();
        this._observer = null;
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
