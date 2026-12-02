const MODULE_URL = new URL(`${import.meta.env.BASE_URL}LogicBlocks_wasm.mjs`, window.location.origin).href;

export type LogicBlocksModule = any;

export class LogicBlocks {
    _pending: Promise<LogicBlocksModule> | null = null;
    _canvas: HTMLCanvasElement | null = null;
    _mod: LogicBlocksModule | null = null;

    async initialize(canvas: HTMLCanvasElement): Promise<void> {
        if (!this._pending) {
            this._pending = (async () => {
                const { default: createLogicBlocksModule } = await import(/* @vite-ignore */ MODULE_URL);
                this._mod = await createLogicBlocksModule();

                this._canvas = canvas;

                const rect = this._canvas.getBoundingClientRect();
                this._with_c_string("canvas", (ptr: any) => {
                    const dpr = Math.min(window.devicePixelRatio || 1, 2.0);
                    const w = Math.max(1, rect.width);
                    const h = Math.max(1, rect.height);
                    const fbW = Math.max(1, Math.round(w * dpr));
                    const fbH = Math.max(1, Math.round(h * dpr));
                    this._mod._lb_initialize(ptr, fbW, fbH, w, h, dpr);
                });

                const obs = new ResizeObserver((entries) => {
                    if (entries.length === 0) return;
                    const cr = entries[0].contentRect;
                    this._on_resize(cr.width, cr.height);
                });
                obs.observe(this._canvas);

                return () => obs.disconnect();
            })();
            this._pending.catch(() => { this._pending = null; });
        }
    }

    dispose() {

    }

    _on_resize(cssW: number, cssH: number) {
        if (!this._canvas) return;

        const dpr = Math.min(window.devicePixelRatio || 1, 2.0);
        const w = Math.max(1, cssW);
        const h = Math.max(1, cssH);
        const fbW = Math.max(1, Math.round(w * dpr));
        const fbH = Math.max(1, Math.round(h * dpr));
        if (this._canvas.width !== fbW || this._canvas.height !== fbH) {
            this._canvas.width = fbW;
            this._canvas.height = fbH;
        }

        this._mod._c2d_resize(fbW, fbH, dpr);
    }

    _with_c_string(text: string, fn: (ptr: any) => void) {
        if (!this._mod) return;

        const bytes = this._mod.lengthBytesUTF8(text) + 1;
        const ptr = this._mod._lb_alloc(bytes);

        try {
            this._mod.stringToUTF8(text, ptr, bytes);
            return fn(ptr);
        } finally {
            this._mod._lb_free(ptr);
        }
    }
};

