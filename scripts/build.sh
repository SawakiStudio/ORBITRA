#!/usr/bin/env bash
set -euo pipefail

# Build ORBITRA from source. Defaults keep all generated files inside
# .build/, then copy and ad-hoc sign the three macOS bundles into dist-1.7.0/.

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_ROOT="${ATMOS_BUILD_ROOT:-$ROOT/.build}"
DEPS_DIR="$BUILD_ROOT/deps"
BUILD_DIR="$BUILD_ROOT/cmake-build"
JUCE_DIR="$DEPS_DIR/JUCE"
ARCH="${ATMOS_ARCH:-$(uname -m)}"
JOBS="${ATMOS_BUILD_JOBS:-$(sysctl -n hw.ncpu 2>/dev/null || echo 4)}"

mkdir -p "$BUILD_ROOT" "$DEPS_DIR"

# Prefer a system CMake. Otherwise bootstrap a private copy with pip so the
# build works on machines that only have the Xcode command line tools.
if command -v cmake >/dev/null 2>&1; then
    CMAKE="$(command -v cmake)"
elif [ -x "$BUILD_ROOT/tools/cmake/data/bin/cmake" ]; then
    CMAKE="$BUILD_ROOT/tools/cmake/data/bin/cmake"
else
    echo "CMake not found; installing a private copy into $BUILD_ROOT/tools/cmake ..."
    python3 -m pip install --quiet --disable-pip-version-check --target "$BUILD_ROOT/tools/cmake" "cmake>=3.22"
    CMAKE="$(find "$BUILD_ROOT/tools/cmake" -type f -path '*/cmake/data/bin/cmake' | head -1)"
    if [ -z "$CMAKE" ]; then
        echo "Could not locate the cmake executable after pip install." >&2
        exit 1
    fi
fi

if [ ! -f "$JUCE_DIR/CMakeLists.txt" ] && [ -f "$ROOT/vendor/JUCE-9.0.7.tar.gz" ]; then
    mkdir -p "$JUCE_DIR"
    tar -xzf "$ROOT/vendor/JUCE-9.0.7.tar.gz" --strip-components 1 -C "$JUCE_DIR"
fi
if [ ! -f "$JUCE_DIR/CMakeLists.txt" ]; then
    echo "Fetching JUCE 9.0.7 ..."
    git clone --quiet --depth 1 --branch 9.0.7 \
        https://github.com/juce-framework/JUCE.git "$JUCE_DIR"
fi

echo "Configuring ($ARCH) ..."
"$CMAKE" -S "$ROOT" -B "$BUILD_DIR" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_OSX_ARCHITECTURES="$ARCH" \
    -DJUCE_SOURCE_DIR="$JUCE_DIR"

echo "Building ..."
"$CMAKE" --build "$BUILD_DIR" --parallel "$JOBS" \
    --target AtmosPanner_All AtmosPannerTests AtmosPannerSnapshots \
             AtmosPannerHostCheck AtmosPannerAUHostCheck

ARTEFACTS="$BUILD_DIR/AtmosPanner_artefacts/Release"
DIST="${ATMOS_DIST:-$ROOT/dist-1.7.0}"
mkdir -p "$DIST"

copy_bundle() {
    local source="$1"
    local destination="$2"
    rm -rf "$destination"
    ditto "$source" "$destination"
    # On ExFAT/network volumes macOS may attach AppleDouble "._*" files when
    # copying. They are not part of a code bundle and break deep code signing.
    find "$destination" \( -name '._*' -o -name '.DS_Store' \) -type f -delete
    codesign --force --deep --sign - "$destination"
    codesign --verify --deep --strict "$destination"
}

copy_bundle "$ARTEFACTS/AU/ORBITRA.component" "$DIST/ORBITRA.component"
copy_bundle "$ARTEFACTS/VST3/ORBITRA.vst3" "$DIST/ORBITRA.vst3"
copy_bundle "$ARTEFACTS/Standalone/ORBITRA.app" "$DIST/ORBITRA.app"

echo
echo "Built and ad-hoc signed:"
echo "  $DIST/ORBITRA.component"
echo "  $DIST/ORBITRA.vst3"
echo "  $DIST/ORBITRA.app"
echo
echo "Next: bash scripts/install.sh"
