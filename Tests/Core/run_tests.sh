#!/usr/bin/env bash
# Builds and runs the engine-independent core tests (no Unreal Engine required).
set -euo pipefail
cd "$(dirname "$0")"
DIR="$(mktemp -d)"
for TEST in test_core test_puzzles test_knowledge test_economy test_textiles test_items test_grimoire test_mechanisms test_delve test_sculpt; do
	g++ -std=c++17 -O1 -Wall -Wextra -Wshadow -Werror -fsanitize=address,undefined "$TEST.cpp" -o "$DIR/$TEST"
	"$DIR/$TEST"
done
