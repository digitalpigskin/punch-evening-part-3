#!/usr/bin/env bash
# The Linux test release: out/release/punch-evening-part-3-<version>-linux-x86_64.tar.gz.
#
# Builds the committed HEAD (and the SDK commit it points to), not the working tree, in an Ubuntu 24.04
# container (scripts/release/Dockerfile), so the program runs on any distribution with glibc 2.38 or newer
# and holds no path from this machine. It needs only the Vulkan loader and zlib: the C++ runtime, glslang
# and SPIRV-Tools are linked in. The archive holds no game data: no disc image, settings, saves or logs.
#
# Needs Docker, and assets/default.xbe (./build.sh extracts it from your disc image): the recompiler
# generates the game's code from it, as every build does.
#   ./scripts/release-linux.sh [version]      version: the short commit by default
set -euo pipefail
cd "$(dirname "$0")/.."
ROOT="$PWD"
VERSION="${1:-$(git rev-parse --short HEAD)}"
NAME="punch-evening-part-3-test-$VERSION-linux-x86_64"
OUT="$ROOT/out/release"; SRC="$OUT/src"; PKG="$OUT/$NAME"
IMAGE=pe3-release-build

die() { printf 'error: %s\n' "$*" >&2; exit 1; }
command -v docker >/dev/null 2>&1 || die "Docker is required"
[ -f "$ROOT/assets/default.xbe" ] || die "assets/default.xbe is missing: put your disc image in assets/ and run ./build.sh once"
git diff --quiet HEAD -- . ':!assets' || echo "note: uncommitted changes are left out; the release is built from HEAD"

echo "[1/4] build image"
docker build -q -t "$IMAGE" "$ROOT/scripts/release" >/dev/null

echo "[2/4] source: HEAD $(git rev-parse --short HEAD), SDK $(git rev-parse --short HEAD:sdk)"
rm -rf "$SRC" "$PKG" "$OUT/$NAME.tar.gz"
mkdir -p "$SRC/sdk" "$SRC/assets"
git archive HEAD | tar -x -C "$SRC"
git -C sdk archive "$(git rev-parse HEAD:sdk)" | tar -x -C "$SRC/sdk"
cp "$(readlink -f "$ROOT/assets/default.xbe")" "$SRC/assets/default.xbe"

echo "[3/4] build (a full recompile: 10 to 20 minutes)"
docker run --rm -u "$(id -u):$(id -g)" -e HOME=/tmp -e TMPDIR=/src/.tmp -v "$SRC:/src" -w /src "$IMAGE" sh -c '
  mkdir -p .tmp
  cmake --preset linux-release -B out -DXBE_SHADER_BACKEND=glslang \
    "-DCMAKE_EXE_LINKER_FLAGS=-static-libstdc++ -static-libgcc" \
    "-DCMAKE_CXX_STANDARD_LIBRARIES=-lMachineIndependent -lGenericCodeGen -lOSDependent -lSPIRV-Tools-opt -lSPIRV-Tools" \
    > configure.log 2>&1 || { tail -20 configure.log; exit 1; }
  cmake --build out -j"${JOBS:-6}" > build.log 2>&1 || { grep -m5 -A3 FAILED build.log; exit 1; }'

echo "[4/4] package"
mkdir -p "$PKG/assets" "$PKG/licenses"
cp "$SRC/out/PunchEvening" "$PKG/"
strip --strip-unneeded "$PKG/PunchEvening"
docker run --rm -u "$(id -u):$(id -g)" -v "$PKG:/pkg" "$IMAGE" sh -c '
  cp /usr/share/doc/glslang-dev/copyright /pkg/licenses/glslang.txt
  cp /usr/share/doc/spirv-tools/copyright /pkg/licenses/SPIRV-Tools.txt'
cat > "$PKG/punch-evening" <<'SH'
#!/bin/sh
# Starts the game. Put your disc image in the assets folder first (see README.txt).
here=$(dirname "$(readlink -f "$0")")
exec "$here/PunchEvening" "$@"
SH
chmod 755 "$PKG/punch-evening" "$PKG/PunchEvening"
sed "s/@VERSION@/$VERSION/" "$ROOT/scripts/release/README.txt" > "$PKG/README.txt"
cp "$SRC/LICENSE" "$PKG/LICENSE"
cp "$SRC/sdk/LICENSE" "$PKG/LICENSE-SDK"
cp "$SRC/sdk/THIRD_PARTY.txt" "$PKG/THIRD_PARTY.txt"
cp "$SRC/sdk/res/fonts/OFL.txt" "$PKG/licenses/Barlow-OFL.txt"
echo "Put your disc image (.iso or .xiso) here. See README.txt." > "$PKG/assets/PUT-YOUR-DISC-IMAGE-HERE.txt"
tar -C "$OUT" --owner=0 --group=0 --numeric-owner -czf "$OUT/$NAME.tar.gz" "$NAME"
rm -rf "$PKG"
echo
echo "  $OUT/$NAME.tar.gz"
sha256sum "$OUT/$NAME.tar.gz" | cut -d' ' -f1 | sed 's/^/  sha256 /'
