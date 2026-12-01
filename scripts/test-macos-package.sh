#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mount_dir=$(mktemp -d "${TMPDIR:-/tmp}/snow-dmg.XXXXXX")
trap 'hdiutil detach "$mount_dir" -quiet || true; rmdir "$mount_dir" 2>/dev/null || true' EXIT
hdiutil attach -nobrowse -readonly -quiet -mountpoint "$mount_dir" dist/Snow-macOS.dmg
bundle="$mount_dir/Snow.app"
binary="$bundle/Contents/MacOS/Snow"
codesign --verify --strict --all-architectures "$bundle"
architectures=$(lipo -archs "$binary")
for arch in arm64 x86_64; do [[ " $architectures " == *" $arch "* ]]; done
[[ "$(readlink "$mount_dir/Applications")" == /Applications ]]
"$binary" --smoke
