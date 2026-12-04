#!/usr/bin/env bash
# Build and run the host-side unit tests (no hardware, no ESP-IDF).
set -euo pipefail
cd "$(dirname "$0")"

CXX="${CXX:-g++}"
OUT="build/test_logic"

mkdir -p build
"$CXX" -std=c++20 -O2 -Wall -Wextra -Werror \
	-I../../main/src -I../../main/lib/glm \
	test_logic.cpp ../../main/src/Util/Hysteresis.cpp \
	-o "$OUT"

"$OUT"
