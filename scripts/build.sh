#!/usr/bin/env bash
set -euo pipefail

# Build the experiment against a pinned upstream Sphaira revision.
# Requires devkitPro Switch toolchain and Sphaira dependencies installed.
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
UPSTREAM_COMMIT="1973f031e2881c8512efdaca2a81a37f4feac64a"
HEAP_RESERVE_MIB="${HEAP_RESERVE_MIB:-96}"
WORK_DIR="${WORK_DIR:-$ROOT/work}"
SRC="$WORK_DIR/sphaira"

if ! [[ "$HEAP_RESERVE_MIB" =~ ^[0-9]+$ ]]; then
    echo "HEAP_RESERVE_MIB must be a whole number" >&2
    exit 2
fi

mkdir -p "$WORK_DIR"
if [ ! -d "$SRC/.git" ]; then
    git clone https://github.com/NaGaa95/sphaira.git "$SRC"
fi

git -C "$SRC" fetch origin "$UPSTREAM_COMMIT"
git -C "$SRC" checkout --detach "$UPSTREAM_COMMIT"
git -C "$SRC" reset --hard "$UPSTREAM_COMMIT"
git -C "$SRC" clean -fdx

git -C "$SRC" apply --check "$ROOT/patches/0001-configurable-hbl-heap-reserve.patch"
git -C "$SRC" apply "$ROOT/patches/0001-configurable-hbl-heap-reserve.patch"

reserve_bytes=$((HEAP_RESERVE_MIB * 1024 * 1024))
cmake -S "$SRC" -B "$SRC/build/Release" -G Ninja \
    -DCMAKE_BUILD_TYPE=MinSizeRel \
    -DLTO=ON \
    -DCMAKE_C_FLAGS="-DHBL_HEAP_RESERVE=$reserve_bytes"
cmake --build "$SRC/build/Release" --parallel "$(nproc)"

echo "Built: $SRC/build/Release/sphaira.nro"
echo "HBL executable: $SRC/build/Release/hbl/exefs/main"
echo "HBL NPDM: $SRC/build/Release/hbl/exefs/main.npdm"
