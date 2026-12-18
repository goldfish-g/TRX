#!/usr/bin/env bash
# Builds TRX for PortMaster handhelds (aarch64, OpenGL ES) and packages it as
# the trx.zip that PortMaster installs.
#
# Usage: tools/portmaster/build_port.sh [debug|release|debugoptim]
# Output: tools/portmaster/out/trx.zip
#
# Works with Docker or Podman. The image cross-compiles, so no ARM emulation
# is needed.
set -euo pipefail

target="${1:-release}"
repo_dir="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$repo_dir"

if command -v docker > /dev/null; then
    engine=docker
    user_args=(--user "$(id -u):$(id -g)")
elif command -v podman > /dev/null; then
    engine=podman
    # Rootless Podman maps the caller onto the container's user only this way.
    user_args=(--userns=keep-id)
else
    echo "Neither docker nor podman is installed." >&2
    exit 1
fi

version="$(sed -n 's/^DOCKER_IMAGE_VERSION := "\(.*\)"$/\1/p' justfile)"
# The tag follows the image's own files too, so changing them builds anew.
recipe="$(cat tools/shared/docker/game-portmaster/* | sha256sum | cut -c1-8)"
image="rrdash/trx-portmaster:${version}-${recipe}"

if ! "$engine" image inspect "$image" > /dev/null 2>&1; then
    echo "Building image $image"
    "$engine" build . -f tools/shared/docker/game-portmaster/Dockerfile -t "$image"
fi

run() {
    "$engine" run --rm "${user_args[@]}" -v "$repo_dir:/app/" "$image" "$@"
}

# Meson reads the version only when it sets up the build directory, so a
# release starts from a fresh one to carry the version of what is checked out.
if [ "$target" = release ]; then
    rm -rf build/trx/portmaster
fi

# Releases ship the pictures and levels the repository keeps out of git, as
# the other platforms' releases do.
if [ ! -d data/trx/ship/games/tr1/images ]; then
    PYTHONPATH=tools python3 tools/download_assets all
fi

run build --target "$target"
mkdir -p tools/portmaster/out
run package -o tools/portmaster/out/trx.zip

echo "md5: $(md5sum tools/portmaster/out/trx.zip | cut -d' ' -f1)"
