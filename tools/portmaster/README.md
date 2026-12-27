# TRX for PortMaster handhelds

*Tomb Raider I* to *IV* and their expansions on 64-bit ARM handhelds, with
[TRX](https://github.com/LostArtefacts/TRX), the open-source engine by the
TRX team. One port plays all the games; the menu switches between them.

This is a build of its own by
[goldfish-g](https://github.com/goldfish-g/TRX), not one of the TRX team's
releases. The games are not in it: you bring your own copies, from Steam, GOG
or the original discs.

<!-- instructions -->
## What you need

- A handheld with [PortMaster](https://portmaster.games), a 64-bit ARM
  processor and OpenGL ES 3.0. Its system must have glibc 2.28 or newer, as
  current versions of muOS, ArkOS, ROCKNIX and Knulli do. The first
  release was tried on the Anbernic RG34SP with muOS.
- About 400 MB on the card, and room for your games.
- Your own copies of the games.

## Install

1. Download `trx-portmaster-….zip` from the
   [release](https://github.com/goldfish-g/TRX/releases). Leave it zipped.
2. Copy the zip, still zipped, into this folder on the handheld's card. Make it if
   it is not there.
   - muOS: `MUOS/PortMaster/autoinstall` on the first card, even with two.
   - Others: `ports/autoinstall`.

3. Open **PortMaster**, on muOS under Applications. It installs TRX. Then quit
   it.
4. Copy your games into `ports/trx/games`, laid out as below. With two cards on
   muOS, that is on the second. TRX offers the games it finds.
5. Start **TRX** from your ports, on muOS under Explore Content.

| Game | Folder in `ports/trx/games` | What goes in it |
| --- | --- | --- |
| Tomb Raider | `tr1` | `levels/` with the `.phd` files, `fmv/`, `music/` |
| Unfinished Business | `tr1-ub` | `levels/` with `cat.phd`, `egypt.phd`, `end.phd`, `end2.phd`; needs Tomb Raider too |
| Tomb Raider II | `tr2` | `levels/` with the `.tr2` files, `main.sfx`, `fmv/`, `music/` |
| The Golden Mask | `tr2-gm` | `levels/` with `level1.tr2` to `level5.tr2` and `title.tr2`, `main.sfx` |
| Tomb Raider III | `tr3` | `levels/` and `cuts/` with the `.tr2` files, `main.sfx`, `audio/cdaudio.wad`, `fmv/` |
| The Lost Artifact | `tr3-la` | `levels/` with its `.tr2` files, `main.sfx` |
| The Last Revelation | `tr4` | `levels/` with the original `data` folder's files, `audio/`, `fmv/` |

TRX's own guide says
[which file of each edition goes where](https://github.com/LostArtefacts/TRX/blob/trx-1.13/docs/trx/INSTALLING.md#manually-copying-original-game-files).

### What this package leaves out

TRX's releases for computers also carry a few files of the original games.
This package does not, and everything else plays without them:

- **The Golden Mask** and **Tomb Raider's PC demo**: the menu offers them once
  their levels are there.
- One short piece of **Tomb Raider II**'s music, `57.mp3`, which some editions
  of the game lack. Without it, the game is silent where it would play.

To add them, download `TRX-1.13-Linux.zip` from the
[TRX team's release](https://github.com/LostArtefacts/TRX/releases/tag/trx-1.13)
and copy these out of its `games` folder to the same places in
`ports/trx/games`: `tr2-gm/levels`, `tr2-gm/main.sfx`, `tr1-demo-pc/levels` and
`tr2/music/57.mp3`.

## Update

Install the newer package the same way. Your games, saves and settings stay.

## Remove

In PortMaster, open **Manage Ports**, pick TRX and choose **Uninstall**. This
deletes `ports/trx` with your games and saves in it, so copy
`ports/trx/saves` elsewhere first if you want to keep them.

## If something goes wrong

- **PortMaster installs nothing.** The zip was unpacked, or it is not in the
  folder of step 2.
- **TRX closes at once.** It found no games. Check that the levels are in
  `ports/trx/games/tr1/levels` and the like.
<!-- /instructions -->

## Good to know

- **Controls.** Menus confirm with A and go back with B. In the game, Lara's
  moves sit where the original controllers had them: on a handheld labelled
  the Nintendo way, B is Action, A is Roll, Y is Jump and X draws weapons.
  Everything can be changed in Options → Controls.
- **Videos.** The processor decodes them, so keep them near the screen's
  size. The original videos play fine; upscaled ones, such as 1920x720
  packs, can play as sound over a black screen.
- **The Last Revelation's logo.** The game ships it packed. On a computer
  with Python and Pillow,
  `tools/tr4/convert_logos path/to/tr4/data -o images/` in the TRX source
  makes the pictures for `games/tr4/images/`.
- **Where things are**, in `ports/trx`: `saves/`, `cfg/`, `screenshots/`, and
  `TRX.log`, the log of the last run.
- [Tombs Nexus for handhelds](https://github.com/goldfish-g/tombs-nexus-portmaster)
  plays with this port too, and keeps its games and saves apart from it.

## Building

`tools/portmaster/build_port.sh` makes `tools/portmaster/out/trx.zip` with
Docker or Podman, and `tools/portmaster/deploy.sh` puts it on a handheld over
SSH. `tools/portmaster/release.sh` makes the package of a release.

## Credits and licenses

- Engine: the [TRX team](https://github.com/LostArtefacts/TRX/) and everyone
  who contributed to it.
- Original games: Core Design and Eidos Interactive.
- Handheld port: goldfish-g.

TRX is free software under the GNU General Public License, version 3.
`licenses/` holds its text, the licenses of the libraries inside, and the
commit this package was built from.
