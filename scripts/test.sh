#!/usr/bin/env bash

set -euo pipefail

cd "$(dirname "${BASH_SOURCE[0]}")/.."

cmake --preset testing
cmake --build --preset testing
ctest --preset testing "$@"
