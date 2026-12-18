#!/bin/bash
set -euo pipefail
mode=${1:-all}
cd "$(dirname "$0")/.."
export MACOSX_DEPLOYMENT_TARGET=27.0
sdk=$(xcrun --show-sdk-version)
if (( ${sdk%%.*} < ${MACOSX_DEPLOYMENT_TARGET%%.*} )); then
    printf 'ocean live needs the macos %s sdk or newer. selected sdk is %s.\n' "$MACOSX_DEPLOYMENT_TARGET" "$sdk" >&2
    exit 1
fi
if [[ ! -f deps/zerolang/test/arm64-decoder.test.ts ]]; then
    printf '%s\n' 'missing zerolang dependency. run git submodule update --init --recursive from the project root.' >&2
    exit 1
fi
mkdir -p out/objects
exec > >(tee out/checks.log) 2>&1
if ! (cd deps/zerolang && node --test test/arm64-decoder.test.ts) >out/zerolang.log 2>&1; then
    cat out/zerolang.log
    exit 1
fi
tail -8 out/zerolang.log
node helpers/tools/check.mjs
python3 helpers/tools/data.py
set -- -arch arm64 -std=c++20 -Ihelpers/mac -fblocks -O2
for f in $(python3 -c 'import json; print(*json.load(open("src/targets.json")))'); do
 set -- "$@" "-Wl,-sectcreate,__TEXT,__$f,out/objects/$f.bin,-sectalign,__TEXT,__$f,10"
done
set -- "$@" -Wl,-sectcreate,__TEXT,__modes,out/objects/modes.bin,-sectalign,__TEXT,__modes,10
set -- "$@" -Wl,-sectcreate,__TEXT,__params,out/objects/params.bin,-sectalign,__TEXT,__params,10
set -- "$@" -Wl,-sectcreate,__TEXT,__lroc,out/objects/lroc.bin,-sectalign,__TEXT,__lroc,10
clang++ "$@" helpers/tests/test.cpp helpers/tests/bench.cpp -o out/test
ulimit -c 0
python3 helpers/tools/verify_image.py --test | tail -1
out/test
clang++ -arch arm64 -std=c++20 -Ihelpers/mac -fobjc-arc \
    -framework Cocoa -framework QuartzCore helpers/tests/controls.mm -o out/controls-test
out/controls-test
if [ "$mode" = test ]; then exit 0; fi
app='ocean live.app'
mkdir -p "$app/Contents/MacOS"
mkdir -p "$app/Contents/Resources"
helpers/tools/icon.sh "$app/Contents/Resources/ocean-live.icns"
cat > "$app/Contents/Info.plist" <<PLIST
<plist version="1.0"><dict>
<key>CFBundleExecutable</key><string>ocean-live</string>
<key>CFBundleIdentifier</key><string>local.ocean.live</string>
<key>CFBundleName</key><string>ocean live</string>
<key>CFBundleDisplayName</key><string>ocean live</string>
<key>CFBundleIconFile</key><string>ocean-live.icns</string>
<key>LSMinimumSystemVersion</key><string>$MACOSX_DEPLOYMENT_TARGET</string>
<key>CFBundleVersion</key><string>2</string>
<key>CFBundleShortVersionString</key><string>1.0</string>
<key>CFBundlePackageType</key><string>APPL</string>
</dict></plist>
PLIST
clang++ "$@" -fobjc-arc -framework QuartzCore -framework IOSurface -framework CoreVideo helpers/mac/main.mm -framework Cocoa -framework AVFoundation -o "$app/Contents/MacOS/ocean-live"
codesign --force -s - "$app"
codesign --verify "$app"
touch "$app"
python3 helpers/tools/verify_image.py
