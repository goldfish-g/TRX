// The types of trx-adapter.js, which loads the browser build of TRX.

/**
 * What the engine asks of the page. The engine waits for each promise before
 * it goes on. It logs a rejected promise and goes on as well.
 */
export interface TrxAdapters {
    /**
     * Resolves after the first click or key of the player, before which a
     * browser plays no sound. Called once for each page.
     */
    startGate: () => Promise<void>;

    /**
     * Mounts storage that outlives the session, such as IDBFS, at the path
     * `/persist/<game>`. The engine keeps the settings and the saves of the
     * game there, in `cfg` and `saves`.
     */
    mountPersistence: (mountPath: string) => Promise<void>;

    /** Reads the mounted storage in. */
    syncPersistenceIn: () => Promise<void>;

    /**
     * Writes the mounted storage out. Called after each change of a save or of
     * the settings. The engine does not wait for it.
     */
    flushPersistence: () => void;
}

export interface TrxCreateOptions {
    /**
     * The canvas to draw on. Its id has to be `canvas`. The engine gets keys only
     * while the canvas has the focus, so it needs a `tabindex`.
     */
    canvas: HTMLCanvasElement;
    adapters: TrxAdapters;

    /** Defaults to `trx-engine.js`. */
    jsUrl?: string;
    /** Defaults to `TRX.wasm`. */
    wasmUrl?: string;
    /** Defaults to `TRX.data`. */
    dataUrl?: string;

    /** Gets each line of the log. Defaults to console.log. */
    onStdout?: (text: string) => void;
    /** Gets each line of the error output. Defaults to console.warn. */
    onStderr?: (text: string) => void;
}

export interface TrxEngine {
    canvas: HTMLCanvasElement;
    /**
     * The file system of Emscripten. The page puts the files of a game into
     * `/games/<game>/` before it calls run().
     */
    fs: unknown;
    /** The storage type to mount: `fs.mount(idbfs, {}, mountPath)`. */
    idbfs: unknown;
    /** The version of the engine. */
    version: string;

    /**
     * Starts the engine with a command line, such as `['--game', 'tr1']`.
     * Resolves with the exit code when the player quits.
     */
    run(args: string[]): Promise<number>;

    /**
     * Tells the engine that the canvas has a new size. The engine notices a new
     * size of the window itself.
     */
    syncViewport(): void;
}

export function createTRX(options: TrxCreateOptions): Promise<TrxEngine>;
