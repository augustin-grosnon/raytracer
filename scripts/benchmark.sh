#!/usr/bin/env bash

set -euo pipefail

cd "$(dirname "${BASH_SOURCE[0]}")/.."

cmake --preset release
cmake --build --preset release --target raytracer_benchmark
exec build/release/benchmarks/raytracer_benchmark "$@"
