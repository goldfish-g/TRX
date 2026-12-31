// Loads the browser build of TRX for a page. The page answers what the engine
// asks for through adapters. See trx-adapter.d.ts for what each one does.
//
//   import { createTRX } from './trx-adapter.js';
//
//   const engine = await createTRX({
//       canvas: document.getElementById('canvas'),
//       adapters: {
//           startGate: async () => { ... },
//           mountPersistence: async (path) => { ... },
//           syncPersistenceIn: async () => { ... },
//           flushPersistence: () => { ... },
//       },
//   });
//   await engine.run(['--game', 'tr1']);

const REQUIRED_ADAPTERS = [
    'startGate',
    'mountPersistence',
    'syncPersistenceIn',
    'flushPersistence',
];

function checkOptions({ canvas, adapters }) {
    if (!(canvas instanceof HTMLCanvasElement)) {
        throw new Error('createTRX: options.canvas must be a canvas');
    }
    for (const name of REQUIRED_ADAPTERS) {
        if (typeof adapters?.[name] !== 'function') {
            throw new Error(`createTRX: adapters.${name} must be a function`);
        }
    }
}

function loadScript(url) {
    return new Promise((resolve, reject) => {
        const script = document.createElement('script');
        script.src = url;
        script.onload = () => resolve();
        script.onerror = () => reject(new Error(`failed to load ${url}`));
        document.head.appendChild(script);
    });
}

export async function createTRX(options) {
    checkOptions(options);
    const jsUrl = options.jsUrl ?? 'trx-engine.js';
    const wasmUrl = options.wasmUrl ?? 'TRX.wasm';
    const dataUrl = options.dataUrl ?? 'TRX.data';

    // Settles once the player quits, or when the engine aborts.
    let settleRun;
    const runDone = new Promise((resolve, reject) => {
        settleRun = { resolve, reject };
    });

    // The engine is built with EXPORT_NAME=TRX, so this script sets a factory
    // as globalThis.TRX.
    await loadScript(jsUrl);
    const instance = await globalThis.TRX({
        canvas: options.canvas,
        trxAdapters: options.adapters,
        noInitialRun: true,
        // Ends the runtime when main() returns, which calls onExit.
        noExitRuntime: false,
        onExit: (status) => settleRun.resolve(status),
        onAbort: (reason) => settleRun.reject(new Error(String(reason))),
        locateFile: (path) => {
            if (path.endsWith('.wasm')) {
                return wasmUrl;
            }
            return path.endsWith('.data') ? dataUrl : path;
        },
        print: options.onStdout ?? ((text) => console.log(text)),
        printErr: options.onStderr ?? ((text) => console.warn(text)),
    });

    let isRunning = false;
    return {
        canvas: options.canvas,
        fs: instance.FS,
        idbfs: instance.IDBFS,
        version: instance.UTF8ToString(instance._trx_get_version()),

        run(args) {
            if (isRunning) {
                throw new Error('engine.run: the engine is already running');
            }
            isRunning = true;
            // callMain returns at the first wait of the game. onExit reports
            // when main() has returned.
            try {
                instance.callMain(args);
            } catch (error) {
                if (error?.name === 'ExitStatus') {
                    settleRun.resolve(error.status);
                } else {
                    settleRun.reject(error);
                }
            }
            return runDone;
        },

        syncViewport() {
            // SDL measures the canvas when the window reports a new size.
            window.dispatchEvent(new Event('resize'));
        },
    };
}
