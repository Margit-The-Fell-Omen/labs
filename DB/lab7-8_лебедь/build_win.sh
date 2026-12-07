#!/usr/bin/env bash
# Кросс-сборка Windows-приложения (x86_64) из Linux.
set -euo pipefail

cd "$(dirname "$0")"

if ! command -v x86_64-w64-mingw32-g++ >/dev/null 2>&1; then
    exec nix-shell -p pkgsCross.mingwW64.stdenv.cc cmake --run \
        "cd '$PWD' && ./build_win.sh"
fi

cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64.cmake
cmake --build build -j"$(nproc)"

# В exe встроены libpq и зависимые DLL (RCDATA). Рядом с ним ничего не нужно.
rm -rf dist
mkdir -p dist
cp build/TaxAdmin.exe dist/TaxAdmin.exe

echo "Готово: dist/TaxAdmin.exe ($(du -h dist/TaxAdmin.exe | cut -f1))"
echo "Это самодостаточный файл: DLL рядом не требуются."
