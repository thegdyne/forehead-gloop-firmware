#!/usr/bin/env bash
# Builds the Linux release in a container, checks it, and puts the .deb and the VST3 in build/release. Needs podman or docker.
set -euo pipefail
cd "$(dirname "$0")/.."
[ "$(uname -s)" = Linux ] || { echo "error: this is for Linux" >&2; exit 1; }
image=peculiar-juce-build # the one our other plugins are built in
tool=$(command -v podman || command -v docker) || { echo "error: podman not found" >&2; exit 1; }
"$tool" image inspect "$image" >/dev/null 2>&1 || "$tool" build -t "$image" -f packaging/linux/Containerfile packaging/linux
as=(--userns=keep-id)
[ "$(basename "$tool")" = podman ] || as=(--user "$(id -u):$(id -g)")
"$tool" run --rm "${as[@]}" -e HOME=/tmp -v "$PWD":/src:z -w /src "$image" packaging/linux/build.sh
