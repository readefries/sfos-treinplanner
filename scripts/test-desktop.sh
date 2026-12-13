#!/bin/bash
# Fast loop: build core/ + tests/ with desktop Qt 5 in a container and run the tests.
# No network and no API key needed: tests use a fake server with sample_data/.
set -euo pipefail
cd "$(dirname "$0")/.."

ENGINE=${CONTAINER_ENGINE:-$(command -v podman || command -v docker)}
IMAGE=localhost/harbour-reisplanner-desktop

if ! "$ENGINE" image exists "$IMAGE" 2>/dev/null && ! "$ENGINE" image inspect "$IMAGE" >/dev/null 2>&1; then
    "$ENGINE" build -t "$IMAGE" -f scripts/Containerfile.desktop scripts
fi

"$ENGINE" run --rm -v "$PWD":/src:Z -w /src "$IMAGE" bash -c '
    set -e
    mkdir -p build-desktop && cd build-desktop
    qmake-qt5 ../harbour-reisplanner.pro
    make -j"$(nproc)" -s
    QT_QPA_PLATFORM=offscreen ./tests/tst_reisplanner
'
