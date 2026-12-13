#!/bin/bash
set -euo pipefail
# Pinned official Deno runtime for yt-dlp's bundled EJS scripts.
arch="${1:?Usage: fetch-deno-macos.sh arm64|x86_64 [cache-directory]}"
cache="${2:-.tools/deno/$arch}"
version=v2.9.9
case "$arch" in
    arm64)
        target=aarch64-apple-darwin
        sha=09a92f9c78ae8f6215631156dd5585f038aa81f9e20d185d6f8a7dcfe925e17f ;;
    x86_64)
        target=x86_64-apple-darwin
        sha=a9b39ef1fb1839eb3a5c37573f3967ce43be4ea0cc0592cacec7a924b2f9e6cb ;;
    *) echo "Unsupported architecture: $arch" >&2; exit 1 ;;
esac
mkdir -p "$cache"
archive="$cache/deno-$version.zip"
valid_archive() {
    [[ -f "$archive" ]] && [[ "$(shasum -a 256 "$archive" | awk '{print $1}')" == "$sha" ]]
}
if ! valid_archive; then
    curl --fail --location --retry 2 --max-time 180 \
        "https://github.com/denoland/deno/releases/download/$version/deno-$target.zip" \
        --output "$archive.part"
    mv "$archive.part" "$archive"
fi
if ! valid_archive; then
    echo "Deno SHA-256 mismatch; refusing to package" >&2
    exit 1
fi
# Extract only the expected file; never unpack archive paths into the project.
unzip -p "$archive" deno > "$cache/deno"
chmod 755 "$cache/deno"
lipo "$cache/deno" -verify_arch "$arch"
