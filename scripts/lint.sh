#!/usr/bin/env bash

set -euo pipefail

cd "$(dirname "${BASH_SOURCE[0]}")/.."

options=()

if [[ "${1:-}" == "--fix" ]]; then
    options=(-fix "-warnings-as-errors=-*")
fi

cmake --preset lint

run-clang-tidy \
    -quiet \
    -p build/lint \
    -header-filter="^$PWD/(include|src|tests|walkthrough)/.*" \
    "${options[@]}" \
    "^$PWD/(benchmarks|src|tests|walkthrough)/.*"

cppcheck \
    --project=build/lint/compile_commands.json \
    --cppcheck-build-dir=build/lint \
    --enable=warning,performance,portability \
    --inline-suppr \
    --suppress="*:*/_deps/*" \
    --suppress="*:*/Stb.cpp" \
    --suppress="*:*/Cgltf.cpp" \
    --suppress=missingIncludeSystem \
    --error-exitcode=1 \
    --quiet \
    -j "$(nproc)"
