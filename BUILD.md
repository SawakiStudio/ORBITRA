# ORBITRA 1.7.0 build

This distribution includes the corresponding source, project assets, build scripts and unmodified JUCE 9.0.7 source archive. Original upstream URL <https://codeload.github.com/juce-framework/JUCE/tar.gz/refs/tags/9.0.7>.

Use an Apple Silicon Mac, Xcode Command Line Tools and CMake 3.22 or newer on a native macOS filesystem. The release used AppleClang 21.0.0 and CMake 4.5.1. From the directory containing CMakeLists.txt, use the following to build without fetching dependencies.

```sh
mkdir -p .build/deps/JUCE
tar -xzf vendor/JUCE-9.0.7.tar.gz --strip-components 1 -C .build/deps/JUCE
cmake -S . -B .build/cmake-build -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64 -DJUCE_SOURCE_DIR="$PWD/.build/deps/JUCE" -DATMOS_BUILD_HOST_CHECK=OFF
cmake --build .build/cmake-build --parallel 8
.build/cmake-build/AtmosPannerTests_artefacts/Release/AtmosPannerTests
```

Products appear in .build/cmake-build/AtmosPanner_artefacts/Release. Alternatively run bash scripts/build.sh from a clean source copy to build the test tools and stage ad-hoc signed bundles in dist-1.7.0. This replaces that copy's prebuilt bundles. No signing key is required. To install an AU build, quit Logic and run bash scripts/install.sh. Backups are stored under ~/Library/Application Support/Sawaki Studio/Backups.
