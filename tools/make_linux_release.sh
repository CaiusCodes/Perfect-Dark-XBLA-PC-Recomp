#!/usr/bin/env bash
# Builds the Linux portable release in out/release (as GoldenEye's port does):
#   Perfect-Dark-XBLA-PC-Recomp-v<VERSION>-linux-x86_64.tar.gz holding one folder
#   "Perfect Dark/" = "Perfect Dark.sh" (launcher: imports the player's own package on first
#   run), README.txt, licenses/, resources/runtime/ (the game, its .so files, the shader
#   compiler, the default settings, the pipeline list, extract_stfs.py, pd_update.py,
#   version.txt), recomplauncher.json (RecompLauncher).
# Run after the Linux build (cmake --build <build dir>).
# Usage: tools/make_linux_release.sh [build dir] [version]
#        (defaults: out/build/linux, the VERSION file)
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BUILD="${1:-$ROOT/out/build/linux}"
VERSION="${2:-$(tr -d ' \r\n' < "$ROOT/VERSION")}"
PKG="$ROOT/packaging"
OUT="$ROOT/out/release"
NAME="Perfect-Dark-XBLA-PC-Recomp-v$VERSION-linux-x86_64"
STAGE="$OUT/staging-linux/Perfect Dark"
RUNTIME="$STAGE/resources/runtime"

for f in perfect_dark librexruntime.so libdxcompiler.so; do
  [ -f "$BUILD/$f" ] || { echo "missing $BUILD/$f - build first" >&2; exit 1; }
done

rm -rf "$OUT/staging-linux" "$OUT/$NAME.tar.gz"
mkdir -p "$RUNTIME" "$STAGE/licenses"

install -m 755 "$PKG/linux/Perfect Dark.sh" "$STAGE/Perfect Dark.sh"
sed "s/@VERSION@/$VERSION/g" "$PKG/linux/README.txt" > "$STAGE/README.txt"
# RecompLauncher's manifest (issue #31), as in the Windows ZIP: on Linux its setup step runs
# "Perfect Dark.sh --setup --unattended --package=<path>" and it starts "Perfect Dark.sh".
install -m 644 "$PKG/recomplauncher.json" "$STAGE/recomplauncher.json"
cp "$PKG"/licenses/*.txt "$STAGE/licenses/"
# (Windows-only parts' licences: the D3D12 allocator and DXIL are not in this build.)
rm -f "$STAGE/licenses/LICENSE-D3D12MemoryAllocator.txt" "$STAGE/licenses/LICENSE-DXIL.txt"

install -m 755 "$BUILD/perfect_dark" "$RUNTIME/Perfect Dark"
for f in "$BUILD"/*.so; do install -m 644 "$f" "$RUNTIME/"; done
# Only $ORIGIN: the libraries find each other beside the game, never in a build folder.
command -v patchelf >/dev/null 2>&1 || { echo "patchelf not found: install it" >&2; exit 1; }
for f in "$RUNTIME/Perfect Dark" "$RUNTIME"/*.so; do patchelf --set-rpath '$ORIGIN' "$f"; done
install -m 644 "$ROOT/tools/extract_stfs.py" "$RUNTIME/"
# Check for Updates > Update now and "Perfect Dark.sh --update" (download, checksum, install);
# version.txt tells it which version this folder holds.
install -m 644 "$ROOT/tools/pd_update.py" "$RUNTIME/"
printf '%s\n' "$VERSION" > "$RUNTIME/version.txt"
install -m 644 "$PKG/perfect_dark.toml" "$RUNTIME/perfect_dark.toml"
install -m 644 "$PKG/native_pipelines.bin" "$RUNTIME/"
mkdir -p "$RUNTIME/logs"

# Audit: no game data, no build-machine paths, nothing unexpected.
bad=0
for f in default.xex guest_image.bin xstr_decompressed.bin memdump.bin PackedSegFile; do
  if find "$STAGE" -name "$f" | grep -q .; then echo "AUDIT: $f must never ship" >&2; bad=1; fi
done
if grep -rlaF -- "$HOME" "$STAGE" >/dev/null 2>&1; then
  echo "AUDIT: the builder's home folder ($HOME) appears in:" >&2; grep -rlaF -- "$HOME" "$STAGE" >&2; bad=1
fi
# The builder's user name as part of a path, and Windows-style user folders. (As a path part,
# not a bare word: a user called "deck" would match SDL's own SDL_hidapi_steamdeck.c.)
me="$(id -un)"
for word in "/home/$me" "/$me/" "\\$me\\" "Users/$me" "C:/Users/" 'C:\Users\'; do
  if grep -rlaF -- "$word" "$STAGE" >/dev/null 2>&1; then
    echo "AUDIT: \"$word\" appears in:" >&2; grep -rlaF -- "$word" "$STAGE" >&2; bad=1
  fi
done
for f in "$RUNTIME/Perfect Dark" "$RUNTIME"/*.so; do
  rp="$(readelf -d "$f" | sed -n 's/.*\(RPATH\|RUNPATH\).*\[\(.*\)\]/\2/p')"
  [ -z "$rp" ] || [ "$rp" = '$ORIGIN' ] || { echo "AUDIT: $f search path $rp" >&2; bad=1; }
done
[ "$bad" = 0 ] || { echo "Release audit failed." >&2; exit 1; }

(cd "$OUT/staging-linux" && tar --owner=0 --group=0 -czf "$OUT/$NAME.tar.gz" "Perfect Dark")
echo "TAR:    $OUT/$NAME.tar.gz"
echo "Size:   $(du -sh "$OUT/$NAME.tar.gz" | cut -f1)"
echo "SHA256: $(sha256sum "$OUT/$NAME.tar.gz" | cut -d' ' -f1)"
