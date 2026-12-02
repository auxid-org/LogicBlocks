const MODULE_URL = new URL(`${import.meta.env.BASE_URL}LogicBlocks_wasm.mjs`, window.location.origin).href;

export type LogicBlocksModule = any;

export class LogicBlocks {
    _pending: Promise<LogicBlocksModule> | null = null;
    _canvas: HTMLCanvasElement | null = null;
    _mod: LogicBlocksModule | null = null;

    async initialize(canvas: HTMLCanvasElement): Promise<LogicBlocksModule> {
        this._canvas = canvas;
        if (!this._pending) {
            this._pending = (async () => {
                const { default: createLogicBlocksModule } = await import(/* @vite-ignore */ MODULE_URL);
                this._mod = await createLogicBlocksModule();


            })();
            this._pending.catch(() => { this._pending = null; });
        }
        return this._pending;
    }
};

