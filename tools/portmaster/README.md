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
    ├── levels/        *.tr4 (from the original data/ folder)
    ├── audio/         *.wav
    └── fmv/           fmv00.avi … (as TRX names them)
```

You only need to populate the games you actually own — TRX will detect
which mods are available at startup and offer them in the in-app menu.

For the full per-game file mapping (Steam install ↔ TRX layout), see the
upstream guides at:

- <https://github.com/LostArtefacts/TRX/blob/develop/docs/tr1/INSTALLING.md>
- <https://github.com/LostArtefacts/TRX/blob/develop/docs/tr2/INSTALLING.md>
- <https://github.com/LostArtefacts/TRX/blob/develop/docs/tr3/INSTALLING.md>

## Controls

TRX speaks SDL2 game controllers natively, so any controller PortMaster
sees should Just Work. Default mappings are configurable in-game from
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
