#!/bin/sh
# Fetches Blood Browser for `afna web`, beside the program: the release this was tried with,
# checked against its known SHA-256. macOS on Apple silicon.
set -e
VERSION=v0.1.13
SUM=6674566a99cc9cb6281ff1d41730f16f9cdbfd57c659cea3025d3b0fd34c5c8e
cd "$(dirname "$0")/.."
if [ "$(uname -sm)" != "Darwin arm64" ]; then
  echo "This fetches the macOS build for Apple silicon. For others see https://github.com/context-dot-dev/blood-browser" >&2
  exit 1
fi
mkdir -p build
part=build/blood-browser.part
trap 'rm -f "$part.gz" "$part"' EXIT
curl -fL --proto '=https' --progress-bar -o "$part.gz" \
  "https://github.com/context-dot-dev/blood-browser/releases/download/$VERSION/blood-browser-macos-arm64.gz"
echo "$SUM  $part.gz" | shasum -a 256 -c - >/dev/null || { echo "The download is not the expected file, so it was thrown away." >&2; exit 1; }
gunzip -c "$part.gz" > "$part"
chmod +x "$part"
mv "$part" build/blood-browser
echo "got build/blood-browser ($VERSION)"
