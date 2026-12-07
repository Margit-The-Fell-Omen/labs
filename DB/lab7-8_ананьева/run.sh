#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")"

build_and_run() {
    if [ -z "${CMAKE_PREFIX_PATH:-}" ]; then
        export CMAKE_PREFIX_PATH="$(qmake6 -query QT_INSTALL_PREFIX)"
    fi
    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build -j"$(nproc)"
    export QT_PLUGIN_PATH="$(qmake6 -query QT_INSTALL_PLUGINS)"
    exec ./build/video_rental "$@"
}

if command -v qmake6 >/dev/null 2>&1; then
    build_and_run "$@"
else
    printf -v app_args '%q ' "$@"
    export VIDEO_RENTAL_APP_ARGS="$app_args"
    exec nix-shell --run '
        cmake -S . -B build -DCMAKE_BUILD_TYPE=Release &&
        cmake --build build -j"$(nproc)" &&
        export QT_PLUGIN_PATH="$(qmake6 -query QT_INSTALL_PLUGINS)" &&
        ./build/video_rental $VIDEO_RENTAL_APP_ARGS
    '
fi
