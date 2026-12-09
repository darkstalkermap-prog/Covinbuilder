#!/usr/bin/env bash
# Builds and runs the engine-independent core tests (no Unreal Engine required).
set -euo pipefail
cd "$(dirname "$0")"
OUT="$(mktemp -d)/test_core"
g++ -std=c++17 -O1 -Wall -Wextra -Wshadow -Werror -fsanitize=address,undefined test_core.cpp -o "$OUT"
"$OUT"
