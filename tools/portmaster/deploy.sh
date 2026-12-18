#!/usr/bin/env bash
# Puts a built trx.zip straight onto a handheld over SSH, and reads its log
# back, so testing a build needs no SD card swaps or reboots.
#
# Usage:
#   tools/portmaster/deploy.sh <host>          install out/trx.zip on <host>
#   tools/portmaster/deploy.sh <host> log      print the last run's TRX.log
#
# <host> is anything ssh accepts, e.g. root@192.168.1.50 or root@muos.local.
# Extra ssh options go in DEPLOY_SSH_OPTS, e.g. "-o HostKeyAlias=muos.local"
# to reach the device by address while checking the key known for its name.
# Set up key login once with `ssh-copy-id <host>` so this never asks for a
# password. Only files that ship in the zip are written: game data, saves and
# settings on the device are left alone.
set -euo pipefail

host="${1:?usage: $0 <host> [log]}"
action="${2:-install}"
port_dir="$(cd "$(dirname "$0")" && pwd)"
zip="$port_dir/out/trx.zip"
ssh_opts=(-o BatchMode=yes -o ConnectTimeout=10 ${DEPLOY_SSH_OPTS:-})

# Where the device keeps ports, whichever card PortMaster put them on.
remote_root="$(ssh "${ssh_opts[@]}" "$host" '
    for d in /mnt/union /mnt/sdcard /mnt/mmc /roms; do
        if [ -d "$d/ports" ]; then echo "$d"; exit 0; fi
    done
    exit 1')" || { echo "No ports folder found on $host." >&2; exit 1; }
# The launcher folder is ROMS/Ports on muOS; match its case on the device.
remote_launcher_dir="$(ssh "${ssh_opts[@]}" "$host" "
    for d in '$remote_root/ROMS/Ports' '$remote_root/roms/ports' '$remote_root/ROMS/PORTS'; do
        if [ -d \"\$d\" ]; then echo \"\$d\"; exit 0; fi
    done
    echo '$remote_root/ROMS/Ports'")"

case "$action" in
    log)
        ssh "${ssh_opts[@]}" "$host" "cat '$remote_root/ports/trx/TRX.log'"
        ;;
    install)
        [ -f "$zip" ] || { echo "No $zip. Run build_port.sh first." >&2; exit 1; }
        stage="$(mktemp -d)"
        trap 'rm -rf "$stage"' EXIT
        unzip -q "$zip" -d "$stage"

        echo "Installing to $host:$remote_root/ports/trx"
        # Owned by root, as muOS expects, rather than by whoever built it.
        tar --owner=0 --group=0 --numeric-owner -C "$stage" -cf - trx \
            | ssh "${ssh_opts[@]}" "$host" "mkdir -p '$remote_root/ports' && tar -xf - -C '$remote_root/ports'"
        ssh "${ssh_opts[@]}" "$host" "mkdir -p '$remote_launcher_dir'" \
            && ssh "${ssh_opts[@]}" "$host" "cat > '$remote_launcher_dir/TRX.sh' && chmod +x '$remote_launcher_dir/TRX.sh' '$remote_root/ports/trx/TRX' && sync" \
                < "$stage/TRX.sh"

        # PortMaster's installer would copy the art into muOS's catalogue,
        # named after the launcher. Installing around it means doing the same.
        catalogue='/run/muos/storage/info/catalogue/External - Ports'
        ssh "${ssh_opts[@]}" "$host" "[ -d '$catalogue' ] || exit 1" \
            || catalogue="$remote_root/MUOS/info/catalogue/External - Ports"
        for art in box:cover.png preview:screenshot.png; do
            ssh "${ssh_opts[@]}" "$host" "mkdir -p '$catalogue/${art%%:*}' && cat > '$catalogue/${art%%:*}/TRX.png'" \
                < "$stage/trx/${art#*:}"
        done

        echo "Installed $(md5sum "$zip" | cut -d' ' -f1)."
        echo "Launch it from Explore Content > Ports, then run: $0 $host log"
        ;;
    *)
        echo "Unknown action: $action" >&2
        exit 1
        ;;
esac
