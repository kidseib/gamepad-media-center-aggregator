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
INC_BOREALIS="$ROOT/library/borealis/library/include"
INC_FMT="$ROOT/library/borealis/library/lib/extern/fmt/include"
INC_TWEENY="$ROOT/library/borealis/library/lib/extern/tweeny/include"
INC_NANOVG="$ROOT/library/borealis/library/include/borealis/extern/nanovg"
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
    if [ "$name" = test_provider_source_runtime ]; then
        # Real JellyfinBackend behind the aggregate gate. Compile just that
        # provider unit, then drop its global init array: the browsing/HTTP half
        # leaves unresolved weak constructors in this standalone link, and the
        # tested URL/auth methods need none of those globals. Production keeps
        # its normal initialization. ELF object handling only; the test skips on
        # hosts without objcopy/llvm-objcopy rather than claiming a pass.
        if ! command -v objcopy >/dev/null && ! command -v llvm-objcopy >/dev/null; then
            echo "SKIP $name: needs objcopy or llvm-objcopy for the provider object"
            rc=1
            continue
        fi
        provider_flags=(-std=gnu++17 "${ARCH_FLAGS[@]}" -Wall -DFMT_HEADER_ONLY
            -D'BRLS_RESOURCES="romfs:/"' -include fmt/format.h
            -I"$INC_STUBS" -I"$INC_APP" -I"$INC_BOREALIS" -I"$INC_JSON"
            -I"$INC_FMT" -I"$INC_TWEENY" -I"$INC_NANOVG")
        if ! "$CXX" "${provider_flags[@]}" -c "$ROOT/app/src/api/jellyfin/backend.cpp" \
            -o "$OUT/jellyfin-provider.o"; then
            echo "COMPILE FAIL: $name (jellyfin provider object)"
            rc=1
            continue
        fi
        if command -v objcopy >/dev/null; then
            objcopy --remove-section .init_array --remove-section .fini_array \
                --remove-section .ctors --remove-section .dtors "$OUT/jellyfin-provider.o"
        else
            llvm-objcopy --remove-section .init_array --remove-section .fini_array \
                --remove-section .ctors --remove-section .dtors "$OUT/jellyfin-provider.o"
        fi
        compile_flags+=(-I"$INC_STUBS" -I"$INC_BOREALIS" -I"$INC_FMT" -I"$INC_TWEENY" -I"$INC_NANOVG"
            -DFMT_HEADER_ONLY -D'BRLS_RESOURCES="romfs:/"' -include fmt/format.h
            "$OUT/jellyfin-provider.o" "${LINK_FLAGS[@]}")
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
