#!/usr/bin/env bash
# Standalone logic tests for pleNx (no CMake wiring; BUILD_TESTING is OFF).
# Compiles and runs every tests/test_*.cpp. Header-only pieces (plex types,
# offline catalog logic) that don't pull in Borealis/mpv can be exercised here.
#
#   ./tests/run.sh
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
INC_APP="$ROOT/app/include"
INC_JSON="$ROOT/library/borealis/library/include/borealis/extern"
INC_STUBS="$ROOT/tests/l0_stubs"
CXX="${CXX:-c++}"
ARCH="${ARCH:-x86_64}"
OUT="$(mktemp -d)"
rc=0

# -arch is a Darwin-only driver flag. On Linux the same files compile without it.
ARCH_FLAGS=()
LINK_FLAGS=()
if [ "$(uname -s)" = Darwin ]; then
    ARCH_FLAGS=(-arch "$ARCH")
    LINK_FLAGS=(-Wl,-undefined,dynamic_lookup)
else
    LINK_FLAGS=(-Wl,--unresolved-symbols=ignore-all)
fi

for src in "$ROOT"/tests/test_*.cpp; do
    name="$(basename "$src" .cpp)"
    bin="$OUT/$name"
    compile_flags=(-std=gnu++17 "${ARCH_FLAGS[@]}" -Wall -I"$INC_APP" -I"$INC_JSON")
    if [ "$name" = test_aggregate_source_runtime ]; then
        # Includes the routing unit and uses the L0 stubs; its binary omits the
        # browsing half of AggregatedBackend, hence the unresolved allowance.
        compile_flags+=(-I"$INC_STUBS")
        compile_flags+=("${LINK_FLAGS[@]}")
    fi
    if ! "$CXX" "${compile_flags[@]}" "$src" -o "$bin"; then
        echo "COMPILE FAIL: $name"
        rc=1
        continue
    fi
    if ! "$bin"; then
        rc=1
    fi
done

exit "$rc"
