#!/usr/bin/env bash
# Builds the engine and AI to WebAssembly in build/cmake-web/web. Requires Emscripten.
# Arguments are passed on to CMake's configure step.
set -euo pipefail

cd "$(dirname "${BASH_SOURCE[0]}")"

emcmake cmake -S . -B build/cmake-web -DCMAKE_BUILD_TYPE=Release "$@"
cmake --build build/cmake-web --target Prismata_Web --parallel
