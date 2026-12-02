import createLogicBlocksModule from "./LogicBlocks_wasm.mjs";

const moduleCache = new Map();

async function _initialize() {

}

export function load() {
    let pending = moduleCache.get(key);
    if (!pending) {
        pending = (async () => {
            await createLogicBlocksModule();
            await _initialize();
        })();
        moduleCache.set(key, pending);
        pending.catch(() => moduleCache.delete(key));
    }
    globalThis.lbmod = pending;
}
