#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
cmake -S . -B build-mac -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0
cmake --build build-mac --config Release --parallel "${JOBS:-3}"
ctest --test-dir build-mac --output-on-failure

mkdir -p dist
for fmt in AU/Playbox.component VST3/Playbox.vst3; do
    bundle="build-mac/Playbox_artefacts/Release/$fmt"
    codesign --force --sign - --timestamp=none "$bundle"
    codesign --verify --strict --verbose "$bundle"
    lipo "$bundle/Contents/MacOS/Playbox" -verify_arch arm64
    ditto "$bundle" "dist/${fmt#*/}"
done
cp README.md LICENSE Panel.png build-mac/ThirdParty.txt dist/
if [[ "${1:-}" != --stage ]]; then
    ditto -c -k --keepParent dist Playbox-macOS-arm64.zip
fi
