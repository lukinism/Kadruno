#!/bin/bash
set -euo pipefail

# Usage: tools/package-macos.sh [installed-prefix] [output-directory]
install_dir="${1:-dist}"
output_dir="${2:-output}"
installed_app="$install_dir/Kadruno.app"
if [[ ! -x "$installed_app/Contents/MacOS/Kadruno" ]]; then
    echo "Missing installed Kadruno.app: run cmake --install first" >&2
    exit 1
fi
# Assemble outside synced folders: file providers can recreate FinderInfo
# immediately after xattr removal, which prevents codesigning.
stage=$(mktemp -d "${TMPDIR:-/tmp}/kadruno-package.XXXXXX")
trap 'rm -rf "$stage"' EXIT
app="$stage/Kadruno.app"
ditto --norsrc --noextattr "$installed_app" "$app"
version=$(/usr/libexec/PlistBuddy -c 'Print CFBundleShortVersionString' "$app/Contents/Info.plist")
arch=$(lipo -archs "$app/Contents/MacOS/Kadruno")
case "$arch" in
    arm64|x86_64) ;;
    *) echo "Expected a single architecture, got: $arch" >&2; exit 1 ;;
esac
resources="$app/Contents/Resources"
bash tools/fetch-deno-macos.sh "$arch"
mkdir -p "$resources/licenses" "$resources/tools" "$output_dir"
cp ".tools/deno/$arch/deno" "$resources/tools/deno"
cp packaging/licenses/Deno.txt "$resources/licenses/"
cp LICENSE "$resources/LICENSE"
cp packaging/licenses/{LGPL-3.0-only.txt,GPL-3.0-only.txt,Lucide.txt} "$resources/licenses/"
cp packaging/macos/NOTICE.txt "$resources/licenses/NOTICE.txt"
# Ad-hoc signing makes local Apple Silicon builds runnable. Public releases
# require Developer ID signing and notarization; see docs/MACOS.md.
xattr -cr "$app"
codesign --force --deep --sign - "$app"
codesign --verify --deep --strict "$app"
# macdeployqt includes the native cocoa plugin, not the test-only offscreen plugin.
QT_QPA_PLATFORM=cocoa "$app/Contents/MacOS/Kadruno" --check-install
"$resources/tools/deno" eval 'if (1 + 1 !== 2) throw new Error("JS runtime check failed")'
image="$output_dir/Kadruno-$version-macos-$arch.dmg"
ln -s /Applications "$stage/Applications"
hdiutil create -ov -format UDZO -volname Kadruno -srcfolder "$stage" "$image"
hdiutil verify "$image"
(cd "$output_dir" && shasum -a 256 "$(basename "$image")" > "$(basename "$image").sha256")
