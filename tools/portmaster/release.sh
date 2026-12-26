#!/usr/bin/env bash
# Makes the package of a handheld release, and publishes it on GitHub.
#
# Usage:
#   tools/portmaster/release.sh           build the package, its checksum and
#                                         the release's text into out/release
#   tools/portmaster/release.sh notes     write the release's text anew
#   tools/portmaster/release.sh publish   publish it: as a pre-release while
#                                         tried_on is empty, else as the latest
#                                         release. Run again, it changes the
#                                         text and the mark, not the files
#
# The tag is not named trx-…: those are the TRX team's own, which this
# repository carries, and which the build takes its version from.
set -euo pipefail

name=1.13-r1
repo=goldfish-g/TRX
# The consoles this package was tried on; empty for a new one.
tried_on="Anbernic RG34SP with muOS"

tag="portmaster-$name"
title="TRX 1.13 for PortMaster handhelds (r1)"
zip="trx-portmaster-$name.zip"

port_dir="$(cd "$(dirname "$0")" && pwd)"
cd "$port_dir/../.."
out="$port_dir/out/release"

# The release's text: the notes, and the README's instructions as they are now,
# so that a change of words does not need a new package.
write_notes() {
    local commit
    commit="$(cat "$out/commit")"
    {
        sed "s        echo
|@TRIED_ON@|${tried_on:-not yet on a real console}|" "$port_dir/release-notes.md"
        sed -n '/^<!-- instructions -->$/,/^<!-- \/instructions -->$/p' "$port_dir/README.md" | grep -v '^<!-- /\?instructions -->$'
        printf '\n## Source\n\nBuilt from commit [%s](https://github.com/%s/tree/%s). The package holds the licenses of what is inside in `trx/licenses`.\n' \
            "${commit:0:9}" "$repo" "$commit"
    } > "$out/notes.md"
}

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
        write_notes
        ls -l "$out"
        ;;
    notes)
        write_notes
        ;;
    publish)
        write_notes
        mark=(--prerelease=false --latest)
        [ -n "$tried_on" ] || mark=(--prerelease)
        if gh release view "$tag" --repo "$repo" > /dev/null 2>&1; then
            gh release edit "$tag" --repo "$repo" "${mark[@]}" --notes-file "$out/notes.md"
            exit
        fi
        (cd "$out" && sha256sum -c "$zip.sha256")
        gh release create "$tag" "$out/$zip" "$out/$zip.sha256" --repo "$repo" "${mark[@]}" \
            --target "$(cat "$out/commit")" --title "$title" --notes-file "$out/notes.md"
        ;;
    *)
        echo "Unknown action: $1" >&2
        exit 1
        ;;
esac
