# TRX (Tomb Raider 1-4)

TRX is an open-source reimplementation of *Tomb Raider 1*, *Tomb Raider 2*,
*Tomb Raider 3* and *Tomb Raider 4* (plus the *Unfinished Business*,
*Golden Mask*, and *The Lost Artefact* expansions). One binary handles all
four games and their expansions; switch between installed games from the
in-app menu.

This is a **port**, not the games themselves. You must supply your own
copies of the original Tomb Raider data files (Steam, GOG, or original
disc installs all work).

## Installing your game data

After the port is installed, drop your original game files into:

```
ports/trx/games/
├── tr1/
│   ├── levels/        *.phd
│   ├── fmv/           *.rpl, *.avi
│   └── music/         *.flac (or original CD-rip)
├── tr1-ub/
│   └── levels/        cat.phd, egypt.phd, end.phd, end2.phd
├── tr2/
│   ├── levels/        *.tr2
│   ├── main.sfx
│   ├── fmv/           *.rpl
│   └── music/         *.mp3
├── tr2-gm/
│   ├── levels/        level1..5.tr2, title.tr2
│   └── main.sfx
├── tr3/
│   ├── levels/        *.tr2
│   ├── main.sfx
│   ├── audio/cdaudio.wad
│   ├── cuts/          *.tr2
│   └── fmv/           *.rpl
├── tr3-la/
│   ├── levels/        chunnel.tr2, scotland.tr2, slinc.tr2,
│   │                  undersea.tr2, willsden.tr2, zoo.tr2, title.tr2
│   └── main.sfx
└── tr4/
    ├── levels/        *.tr4, *.pak (the original data/ folder)
    ├── audio/         *.wav
    ├── fmv/           *.bik
    └── images/        logo.png, logo-en-us.png, logo-de.png, logo-fr.png
```

The TR4 title logos are not files the game ships as images. Make them
from the `*logo.pak` files on a computer with Python and Pillow:

```sh
tools/tr4/convert_logos path/to/tr4/data -o images/
```

Keep the videos close to the screen's size. The handheld's CPU decodes
them in software, and a video it cannot decode in time plays as sound
over a black screen: the upscaled 1920x720 TR1 videos some packs ship
are too much, while the original game's videos play fine.

You only need to populate the games you actually own — TRX will detect
which mods are available at startup and offer them in the in-app menu.

For the full per-game file mapping (Steam install ↔ TRX layout), see the
upstream guides at:

- <https://github.com/LostArtefacts/TRX/blob/develop/docs/tr1/INSTALLING.md>
- <https://github.com/LostArtefacts/TRX/blob/develop/docs/tr2/INSTALLING.md>
- <https://github.com/LostArtefacts/TRX/blob/develop/docs/tr3/INSTALLING.md>

## Controls

TRX speaks SDL2 game controllers natively, so any controller PortMaster
sees should Just Work. Menus confirm with A and go back with B. In the
game, Lara's moves sit where the original controllers had them: on a
handheld labelled the Nintendo way, B (bottom) is Action, A (right) is
Roll, Y (left) is Jump and X (top) draws weapons. Mappings are configurable in-game from
*Options → Controls*. The on-disk `trx.gptk` is only a safety net for
menu navigation if the SDL controller subsystem misbehaves on your CFW.

## Saves, config, screenshots, logs

All written under the port directory:

- Saves: `ports/trx/saves/`
- Config: `ports/trx/cfg/`
- Screenshots: `ports/trx/screenshots/`
- Cache: `ports/trx/cache/`
- Crash log: `ports/trx/TRX.log`

## Credits

- Engine: the [TRX team](https://github.com/LostArtefacts/TRX/) and the
  countless contributors to the original
  [TR1X](https://github.com/LostArtefacts/TR1X) /
  [TR2X](https://github.com/LostArtefacts/TR2X) /
  [TR3X](https://github.com/LostArtefacts/TR3X) projects.
- Original games: Core Design / Eidos Interactive.
- PortMaster integration: TRX team.

Big thanks to the LostArtefacts community for keeping these classics
playable on modern hardware.

## Licenses

See `trx/licenses/` for the full text of each component's license:
TRX (GPL-3.0), SDL2 (zlib), FFmpeg (LGPL-2.1+/GPL-2+), Lua (MIT),
PCRE2 (BSD-3), zlib (zlib), gptokeyb (GPL-2.0+).
