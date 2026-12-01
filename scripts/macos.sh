#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
stage=$(mktemp -d "${TMPDIR:-/tmp}/snow-package.XXXXXX")
trap 'rm -rf "$stage"' EXIT
app="$stage/image/Snow.app"
contents="$app/Contents"
mkdir -p "$contents/MacOS" "$contents/Resources" dist build
clang++ -std=c++17 -O2 -Wall -Wextra -fobjc-arc -arch arm64 -arch x86_64 -mmacosx-version-min=12.0 \
    src/world.cpp src/snowballs.cpp src/paint.cpp src/macos/main.mm -framework Cocoa -framework ServiceManagement \
    -framework UniformTypeIdentifiers -framework Vision -framework CoreImage -framework CoreVideo -framework ImageIO -o "$contents/MacOS/Snow"
cp src/macos/Info.plist "$contents/Info.plist"
cp assets/Snow.icns assets/winter.png LICENSE "$contents/Resources"
plutil -lint "$contents/Info.plist"
identity=${SNOW_MAC_IDENTITY:--}
if [[ "$identity" == "-" ]]; then
    codesign --force --sign - "$app"
else
    codesign --force --options runtime --timestamp --sign "$identity" "$app"
fi
codesign --verify --strict --all-architectures "$app"
if [[ -n "${SNOW_NOTARY_PROFILE:-}" ]]; then
    [[ "$identity" != "-" ]] || { echo "Developer ID required for notarization" >&2; exit 1; }
    ditto -c -k --keepParent "$app" "$stage/notary.zip"
    xcrun notarytool submit "$stage/notary.zip" --keychain-profile "$SNOW_NOTARY_PROFILE" --wait
    xcrun stapler staple "$app"
fi
ln -s /Applications "$stage/image/Applications"
cp docs/first-start-mac.txt "$stage/image/Прочитайте меня.txt"
hdiutil create -quiet -volname Snow -srcfolder "$stage/image" -format UDZO "$stage/Snow-macOS.dmg"
if [[ "$identity" != "-" ]]; then codesign --force --timestamp --sign "$identity" "$stage/Snow-macOS.dmg"; fi
if [[ -n "${SNOW_NOTARY_PROFILE:-}" ]]; then
    xcrun notarytool submit "$stage/Snow-macOS.dmg" --keychain-profile "$SNOW_NOTARY_PROFILE" --wait
    xcrun stapler staple "$stage/Snow-macOS.dmg"
fi
hdiutil verify -quiet "$stage/Snow-macOS.dmg"
mv "$stage/Snow-macOS.dmg" dist/Snow-macOS.dmg
echo "dist/Snow-macOS.dmg"
