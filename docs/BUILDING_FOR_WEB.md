# Building for web browsers

TRX builds for web browsers as WebAssembly that draws through WebGL 2. The
build is the engine alone. It needs a web page around it that supplies the game
files and answers what the engine asks for.

## Compiling

1. Install Docker and [just](https://github.com/casey/just).
2. Run `just trx-package-webgl release -o build/web --no-zip`.

The package holds these files:

| File               | Content                                         |
|--------------------|-------------------------------------------------|
| `trx-adapter.js`   | The loader, a module that exports `createTRX()` |
| `trx-adapter.d.ts` | The types of the loader, with their description |
| `trx-engine.js`    | The JavaScript part of the engine               |
| `TRX.wasm`         | The engine                                      |
| `TRX.data`         | The files from `data/trx/ship/`                 |

## Writing a page

1. Serve every file with the headers `Cross-Origin-Opener-Policy: same-origin`
   and `Cross-Origin-Embedder-Policy: require-corp`. The engine decodes films
   and sound on threads, and browsers offer threads only to such a page.
2. Add a canvas with the id `canvas` and a `tabindex`, and give it the focus.
   The engine gets keys only while the canvas has the focus.
3. Call `createTRX()` with the canvas and the adapters. `trx-adapter.d.ts`
   describes the adapters.
4. Write the files of the game into `/games/<game>/` through `engine.fs`, in
   the [layout](trx/FILE_LAYOUT.md) that the desktop build uses.
5. Call `engine.run(['--game', '<game>'])`.

The engine keeps the settings and the saves of a game in `/persist/<game>`. The
page mounts storage there that outlives the session. `engine.idbfs` is a file
system of Emscripten that writes to IndexedDB.

## Differences from the desktop build

- WebGL 2 is OpenGL ES 3.0. The game draws its objects one by one instead of in
  batches, and there is no affine texture mapping, no multisample antialiasing
  and no GPU timing.
- A browser cannot wait inside a function. When the game waits in
  `Clock_Delay`, Asyncify, a part of Emscripten, saves the stack, gives control
  to the page, and restores the stack afterwards.
- Code that differs by platform is in `*_emscripten.c` and `*_emscripten.h`,
  next to the `*_generic` files of the other platforms.
- When a thread fails, Emscripten can show a later error in place of the first
  one. `tools/shared/emscripten/first-error.js` writes the first one to the
  console of the browser.
