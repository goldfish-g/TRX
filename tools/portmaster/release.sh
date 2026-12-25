#!/usr/bin/env bash
# Makes the package of a handheld release, and publishes it on GitHub.
#
# Usage:
#   tools/portmaster/release.sh           build the package, its checksum and
#                                         the release's text into out/release
#   tools/portmaster/release.sh publish "<consoles>"
#                                         publish what is in out/release, naming
#                                         the consoles it was tried on
#
# The tag is not named trx-…: those are the TRX team's own, which this
# repository carries, and which the build takes its version from.
set -euo pipefail

name=1.13-r1
repo=goldfish-g/TRX

tag="portmaster-$name"
title="TRX 1.13 for PortMaster handhelds (r1)"
zip="trx-portmaster-$name.zip"

port_dir="$(cd "$(dirname "$0")" && pwd)"
cd "$port_dir/../.."
out="$port_dir/out/release"

case "${1:-build}" in
    build)
        if [ -n "$(git status --porcelain --untracked-files=no)" ]; then
            echo "Commit your changes first: the package names its source." >&2
            exit 1
        fi
        tools/portmaster/build_port.sh release
        rm -rf "$out"
        mkdir -p "$out"
        cp tools/portmaster/out/trx.zip "$out/$zip"
        (cd "$out" && sha256sum "$zip" > "$zip.sha256")
        git rev-parse HEAD > "$out/commit"
        {
            cat "$port_dir/release-notes.md"
            # The same instructions as in the README.
            sed -n '/^<!-- instructions -->$/,/^<!-- \/instructions -->$/p' "$port_dir/README.md" | grep -v '^<!-- /\?instructions -->$'
            printf '\n## Source\n\nBuilt from commit [%s](https://github.com/%s/tree/%s). The package holds the licenses of what is inside in `trx/licenses`.\n' \
                "$(git rev-parse --short=9 HEAD)" "$repo" "$(git rev-parse HEAD)"
        } > "$out/notes.md"
        ls -l "$out"
        ;;
    publish)
        tried_on="${2:?name the consoles it was tried on}"
        notes="$(sed "s|@TRIED_ON@|$tried_on|" "$out/notes.md")"
        (cd "$out" && sha256sum -c "$zip.sha256")
        gh release create "$tag" "$out/$zip" "$out/$zip.sha256" --repo "$repo" \
            --target "$(cat "$out/commit")" --title "$title" --notes "$notes"
        ;;
    *)
        echo "Unknown action: $1" >&2
        exit 1
        ;;
esac
