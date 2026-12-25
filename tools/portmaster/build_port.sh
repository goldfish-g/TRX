#!/usr/bin/env bash
# Builds TRX for PortMaster handhelds (aarch64, OpenGL ES) and packages it as
# the trx.zip that PortMaster installs.
#
# Usage: tools/portmaster/build_port.sh [debug|release|debugoptim]
# Output: tools/portmaster/out/trx.zip
#
# Works with Docker or Podman. The image cross-compiles, so no ARM emulation
# is needed. Where the Docker daemon runs on another machine, or outside this
# container, TRX_MOUNT names the repository's directory as the daemon sees it.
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

image_version="$(sed -n 's/^DOCKER_IMAGE_VERSION := "\(.*\)"$/\1/p' justfile)"
# The tag follows the image's own files too, so changing them builds anew.
recipe="$(cat tools/shared/docker/game-portmaster/* | sha256sum | cut -c1-8)"
image="rrdash/trx-portmaster:${image_version}-${recipe}"

if ! "$engine" image inspect "$image" > /dev/null 2>&1; then
    echo "Building image $image"
    "$engine" build . -f tools/shared/docker/game-portmaster/Dockerfile -t "$image"
fi

run() {
    "$engine" run --rm "${user_args[@]}" -v "${TRX_MOUNT:-$repo_dir}:/app/" \
        -e GIT_DIR=/app/build/history -e GIT_WORK_TREE=/app "$image" "$@"
}

# What tools/get_version says. It is worked out here, as the container cannot
# see the history of a checkout that keeps it elsewhere, such as a worktree.
version="$(git describe --dirty --always --abbrev=7 --tags --exclude latest --match 'trx-*' | sed 's/^trx-//')"

# Meson reads the version only when it sets up the build directory, so a
# release starts from a fresh one to carry the version of what is checked out.
if [ "$target" = release ]; then
    rm -rf build/trx/portmaster
fi

# Releases ship the pictures the repository keeps out of git, as the other
# platforms' releases do.
if [ ! -d data/trx/ship/games/tr1/images ]; then
    PYTHONPATH=tools python3 tools/download_assets all
fi

run build --target "$target" --meson-arg="-Dtrx_version=$version"

# Packaging reads the repository's history, for the files earlier releases
# shipped and this one does not. A submodule or a worktree keeps its history
# elsewhere, so the container gets a copy inside the directory it sees.
[ -d build/history ] || git init -q --bare build/history
git -C build/history fetch -q "$(git rev-parse --path-format=absolute --git-common-dir)" "$(git rev-parse HEAD)"
git -C build/history update-ref HEAD FETCH_HEAD

mkdir -p tools/portmaster/out
# Which source the package was built from, as the GPL asks it to say.
cat > tools/portmaster/out/SOURCE.txt << EOF
TRX $version for PortMaster handhelds
Source: https://github.com/goldfish-g/TRX/tree/$(git rev-parse HEAD)
EOF
run package -o tools/portmaster/out/trx.zip

echo "TRX $version: tools/portmaster/out/trx.zip"
echo "md5: $(md5sum tools/portmaster/out/trx.zip | cut -d' ' -f1)"
