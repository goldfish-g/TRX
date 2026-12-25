#!/bin/bash
# PORTMASTER: trx.zip, TRX.sh
# TRX launcher for PortMaster.
#
# TRX is a single binary that runs Tomb Raider 1, 2, 3, 4, and their expansions.
# Switch between installed games from the in-app menu — there is intentionally
# only one launcher script.
#
# All TRX-managed paths are redirected via environment variables so the binary
# never tries to write inside its read-only install dir.

XDG_DATA_HOME=${XDG_DATA_HOME:-$HOME/.local/share}

controlfolder="/roms/ports/PortMaster"
[ -d "/opt/system/Tools/PortMaster/" ] && controlfolder="/opt/system/Tools/PortMaster"
[ -d "/opt/tools/PortMaster/" ] && controlfolder="/opt/tools/PortMaster"
[ -d "$XDG_DATA_HOME/PortMaster/" ] && controlfolder="$XDG_DATA_HOME/PortMaster"

# shellcheck source=/dev/null
source "$controlfolder/control.txt"
[ -f "$controlfolder/mod_${CFW_NAME}.txt" ] && source "$controlfolder/mod_${CFW_NAME}.txt"
get_controls

GAMEDIR="/$directory/ports/trx"
cd "$GAMEDIR"

# Redirect TRX-managed dirs to writable locations under the port directory.
# These are honoured by src/trx/game/shell/paths.c.
export TRX_CONFIG_DIR="$GAMEDIR/cfg"
export TRX_SAVES_DIR="$GAMEDIR/saves"
export TRX_CACHE_DIR="$GAMEDIR/cache"
export TRX_SCREENSHOTS_DIR="$GAMEDIR/screenshots"
export TRX_GAMES_DIR="$GAMEDIR/games"
mkdir -p "$TRX_SAVES_DIR" "$TRX_CACHE_DIR" "$TRX_SCREENSHOTS_DIR"

# Sanity-check: the user must have placed at least one TR install in the
# games dir. Bail out with a friendly message if not.
shopt -s nocaseglob
if ! compgen -G "$TRX_GAMES_DIR/tr*/levels/*.phd" > /dev/null \
   && ! compgen -G "$TRX_GAMES_DIR/tr*/levels/*.tr2" > /dev/null \
   && ! compgen -G "$TRX_GAMES_DIR/tr*/levels/*.tr4" > /dev/null; then
    pm_message "TRX: no game data found under $TRX_GAMES_DIR/."
    pm_message "Place your original Tomb Raider files like this:"
    pm_message "  $TRX_GAMES_DIR/tr1/levels/*.phd"
    pm_message "  $TRX_GAMES_DIR/tr2/levels/*.tr2  (and main.sfx)"
    pm_message "  $TRX_GAMES_DIR/tr3/levels/*.tr2  (and main.sfx, audio/, cuts/)"
    pm_message "  $TRX_GAMES_DIR/tr4/levels/*.tr4  (and audio/, fmv/)"
    pm_message "See README.md inside the port directory for the full layout."
    sleep 5
    pm_finish
    exit 1
fi

# Do NOT start gptokeyb. TRX reads SDL2 game controllers natively
# (src/trx/game/input/backends/controller.c), and gptokeyb's default
# mappings would emit keyboard scancodes in parallel with the SDL
# controller events — so e.g. the right trigger fires both the in-game
# "sprint" controller binding AND a keyboard scancode that TRX's
# keyboard backend interprets as "roll". Letting SDL2 own the gamepad
# end-to-end avoids the double-input.
[ -x ./TRX ] || $ESUDO chmod +x ./TRX
pm_platform_helper "$GAMEDIR/TRX"
./TRX > "$GAMEDIR/TRX.log" 2>&1
pm_finish
