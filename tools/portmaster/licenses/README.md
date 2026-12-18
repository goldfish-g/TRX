# Licenses

The TRX engine itself is licensed under GPL-3.0; the upstream license text
is in `COPYING.md` at the root of the source tree and is copied into this
directory as `TRX-COPYING.md` when the port is packaged.

Bundled third-party components (linked into `TRX`; SDL2 and OpenGL ES come
from the device):

- **FFmpeg / libav*** — built with `--enable-gpl`, so GPL-2+.
  <https://ffmpeg.org/legal.html>
- **Rubber Band** — GPL-2+, used by FFmpeg to stretch audio.
  <https://breakfastquay.com/rubberband/>
- **Lua 5.4** — MIT. <https://www.lua.org/license.html>
- **PCRE2** — BSD-3-Clause. <https://github.com/PCRE2Project/pcre2/blob/master/LICENCE>
- **zlib** — zlib license. <https://zlib.net/zlib_license.html>
- **uthash** — BSD-1-Clause. <https://github.com/troydhanson/uthash/blob/master/LICENSE>

The original Tomb Raider 1-4 game data is **not** bundled — users must
supply their own copies, see `README.md` in the port root.
