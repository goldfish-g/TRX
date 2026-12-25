# Licenses

The TRX engine is licensed under the GNU General Public License, version 3:
see `TRX-COPYING.md`. The source this package was built from, with the scripts
that build it, is the commit named in `SOURCE.txt` of
<https://github.com/goldfish-g/TRX>.

These libraries are linked into `TRX`. SDL2 and OpenGL ES come from the
device.

| Library | Version | License | Text | Source |
| --- | --- | --- | --- | --- |
| FFmpeg, built with `--enable-gpl` | 066432ebcf | GPL-2.0-or-later | `FFmpeg-COPYING.GPLv2.txt` | <https://github.com/FFmpeg/FFmpeg> |
| Rubber Band, which FFmpeg stretches audio with | 4.0.0 | GPL-2.0-or-later | `RubberBand-COPYING.txt` | <https://github.com/breakfastquay/rubberband> |
| Lua | 5.4.8 | MIT | `Lua-LICENSE.txt` | <https://www.lua.org/ftp/> |
| PCRE2 | 10.45 | BSD-3-Clause | `PCRE2-LICENCE.md` | <https://github.com/PCRE2Project/pcre2> |
| zlib | 1.3.1 | Zlib | `zlib-LICENSE.txt` | <https://zlib.net/fossils/> |
| libbacktrace | LostArtefacts' fork | BSD-3-Clause | `libbacktrace-LICENSE.txt` | <https://github.com/LostArtefacts/libbacktrace> |
| uthash | 2.3 | BSD-1-Clause | `uthash-LICENSE.txt` | <https://github.com/troydhanson/uthash> |

`tools/shared/docker/game-portmaster/Dockerfile` in the source fetches and
builds each of them the way this package has it.

The original Tomb Raider games are not part of this package. Bring your own
copies: see `README.md` one folder up.
