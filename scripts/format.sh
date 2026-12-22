#!/usr/bin/env bash

set -euo pipefail

cd "$(dirname "${BASH_SOURCE[0]}")/.."

options=(-i)

if [[ "${1:-}" == "--check" ]]; then
    options=(--dry-run --Werror)
fi

find benchmarks include src tests walkthrough -type f \( -name "*.cpp" -o -name "*.hpp" \) -print0 |
    xargs -0 clang-format "${options[@]}"
