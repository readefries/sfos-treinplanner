#!/bin/bash
# Build the RPM in the Sailfish OS Platform SDK container (Qt 5.6 toolchain).
# Usage: scripts/build.sh [aarch64|armv7hl|i486]   (default: aarch64)
# Output: RPMS/harbour-reisplanner-*.rpm
set -euo pipefail
cd "$(dirname "$0")/.."

SDK_RELEASE=${SDK_RELEASE:-5.2.0.15}
ARCH=${1:-aarch64}
IMAGE=docker.io/coderus/sailfishos-platform-sdk:${SDK_RELEASE}
TARGET=SailfishOS-${SDK_RELEASE}-${ARCH}
ENGINE=${CONTAINER_ENGINE:-$(command -v podman || command -v docker)}

mkdir -p RPMS
# Build from a copy inside the container so the host tree stays clean. The RPMs
# are streamed back as a tar on stdout (build log goes to stderr), which avoids
# UID mapping problems with a writable bind mount under rootless podman.
"$ENGINE" run --rm --privileged -v "$PWD":/workspace:ro,Z "$IMAGE" bash -c "
    set -e
    mkdir -p ~/build && cd ~/build
    tar -C /workspace --exclude=./build-desktop --exclude=./RPMS --exclude=./.git -cf - . | tar -xf -
    mb2 -t ${TARGET} build >&2
    tar -C RPMS -cf - .
" | tar -C RPMS -xf -
ls -1 RPMS/harbour-reisplanner-*"${ARCH}".rpm
