#!/bin/zsh
# Builds the release zip: winmm.dll from build.sh, INSTALL.txt, and Valve's steam_api.dll, which is
# checked against the pinned hash first so a wrong or 64-bit copy can't ship.
#   ./package.sh [path/to/steam_api.dll]
set -euo pipefail
cd "${0:A:h}"
# SHA-256 of Windows-x86/steam_api.dll in Steamworks.NET Standalone 2025.164.1, as in the README.
pinned=fdafb7c65ec7d4182b42bf92cc8671c68e4dc547cc6e613899d2618a47eb65da
steam=${1:-dist/pkg/steam_api.dll}
version=$(sed -n 's/^#define MOD_VERSION "\(.*\)"$/\1/p' menu.h)
if [ -z "$version" ]; then print -u2 "No MOD_VERSION found in menu.h."; exit 1; fi
if [ ! -f "$steam" ]; then
  print -u2 "No $steam. Pass the path to Windows-x86/steam_api.dll from Steamworks.NET Standalone 2025.164.1."
  exit 1
fi
actual=$(shasum -a 256 "$steam" | cut -d' ' -f1)
if [ "$actual" != "$pinned" ]; then
  print -u2 "$steam is not the pinned steam_api.dll."
  print -u2 "  expected $pinned"
  print -u2 "  got      $actual"
  exit 1
fi
out=dist/fnaf4-coop-v$version.zip
if [ -e "$out" ]; then
  print -u2 "$out is already there. Bump MOD_VERSION in menu.h for a new release, or remove the zip to rebuild it."
  exit 1
fi
./build.sh
stage=$(mktemp -d)
cp dist/winmm.dll INSTALL.txt "$stage/"
cp "$steam" "$stage/steam_api.dll"
(cd "$stage" && zip -q -X release.zip winmm.dll steam_api.dll INSTALL.txt)
mv "$stage/release.zip" "$out"
rm -rf "$stage"
print "Built $out"
unzip -l "$out"
