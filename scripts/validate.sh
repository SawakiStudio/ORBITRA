#!/usr/bin/env bash
set -euo pipefail

# Runs the automated checks on an installed AU. On Apple Silicon the native
# CoreAudio host check uses the real AudioUnit layout/automation path that
# Logic uses. Run scripts/install.sh first.

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${ATMOS_CMAKE_BUILD_DIR:-$ROOT/.build/cmake-build}"

find_tool() {
    local pattern="$1"
    find "$BUILD_DIR" -type f -name "$pattern" -perm -111 2>/dev/null | head -1
}

TESTS="$(find_tool AtmosPannerTests)"
AU_HOST="$(find_tool AtmosPannerAUHostCheck)"
if [ -z "$TESTS" ] || [ -z "$AU_HOST" ]; then
    echo "Could not find test binaries under $BUILD_DIR"
    echo "Run: bash \"$ROOT/scripts/build.sh\""
    exit 1
fi

echo "=== 1/3  Offline DSP + plugin integration tests ==="
"$TESTS"

echo
echo "=== 2/3  Apple auval (AudioUnit conformance) ==="
auval -q -v aufx Atmp WshP

echo
echo "=== 3/3  Native CoreAudio host test (7.1.4 / 7.1.2 / 5.1.4 / 5.1.2) ==="
"$AU_HOST"

echo
echo "All automated checks passed."

