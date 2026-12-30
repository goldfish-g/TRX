// Linked into the engine's JavaScript. Writes an error that ends a callback to
// the browser's console before a later one can take its place.
//
// Emscripten runs what comes from the browser's event loop, such as a thread
// that wakes up, through callUserCallback(). When that throws, it ends the
// thread in a `finally` block, and if ending the thread fails as well, the
// error of that is the only one anybody gets to see. Damaged memory does this:
// "Assertion failed: thread->mailbox_refcount > 0" then stands in for whatever
// went wrong first.
{
    // The length of `struct pthread` in Emscripten 6.0, in 32-bit words. The
    // first points to the record itself, the 28th is the mailbox_refcount.
    const THREAD_RECORD_WORDS = 30;

    const describeThread = () => {
        const name = ENVIRONMENT_IS_PTHREAD ? globalThis.name : 'main thread';
        const address = _pthread_self();
        if (!address) {
            return `${name}, which runs no thread of the game`;
        }
        const record = new Int32Array(
            wasmMemory.buffer,
            address,
            THREAD_RECORD_WORDS
        );
        const words = Array.from(record, (word) => (word >>> 0).toString(16));
        return `${name}, record at ${address.toString(16)}: ${words.join(' ')}`;
    };

    const reportError = (error) => {
        // console.error() rather than err(), which the page can redirect.
        console.error(
            `TRX: first error of a callback: ${error?.stack ?? error}`
        );
        try {
            console.error(`TRX: thrown in ${describeThread()}`);
        } catch (e) {
            console.error(`TRX: its thread cannot be read: ${e}`);
        }
    };

    const runCallback = callUserCallback;
    callUserCallback = (func, ...args) =>
        runCallback(() => {
            try {
                return func(...args);
            } catch (error) {
                // Emscripten throws these two to leave the game's code.
                if (!(error instanceof ExitStatus) && error !== 'unwind') {
                    reportError(error);
                }
                throw error;
            }
        });
}
