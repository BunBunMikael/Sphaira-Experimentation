#!/usr/bin/env bash
set -euo pipefail

# Build the pinned Sphaira experiment with the devkitPro Switch toolchain.
# Install the same devkitPro dependencies used by the repository CI first.
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
UPSTREAM_COMMIT="1973f031e2881c8512efdaca2a81a37f4feac64a"
HEAP_RESERVE_MIB="${HEAP_RESERVE_MIB:-96}"
SRC="$ROOT/upstream"

if ! [[ "$HEAP_RESERVE_MIB" =~ ^[0-9]+$ ]]; then
    echo "HEAP_RESERVE_MIB must be a whole number" >&2
    exit 2
fi
reserve_bytes=$((HEAP_RESERVE_MIB * 1024 * 1024))

git -C "$ROOT" submodule update --init upstream
git -C "$SRC" checkout --detach "$UPSTREAM_COMMIT"
git -C "$SRC" reset --hard "$UPSTREAM_COMMIT"
git -C "$SRC" clean -fdx

python3 - "$SRC" "$reserve_bytes" <<'PY'
from pathlib import Path
import re
import sys

root = Path(sys.argv[1])
reserve = sys.argv[2]

source = root / "hbl/source/main.c"
text = source.read_text()
header = "#include <switch.h>\n#include <string.h>\n\n"
replacement_header = (
    header
    + "// Configurable HBL heap reserve; upstream default is 96 MiB.\n"
    + "#ifndef HBL_HEAP_RESERVE\n"
    + "#define HBL_HEAP_RESERVE 0x6000000ULL\n"
    + "#endif\n\n"
)
pattern = r"if \(size > 0x6000000\)\s+size -= 0x6000000;"
if len(list(re.finditer(pattern, text))) != 1:
    raise SystemExit("Expected exactly one upstream 96 MiB heap-reserve block")
text = re.sub(
    pattern,
    "if (size > HBL_HEAP_RESERVE)\n        size -= HBL_HEAP_RESERVE;",
    text,
    count=1,
)
if text.count(header) != 1:
    raise SystemExit("Expected HBL source header not found exactly once")
source.write_text(text.replace(header, replacement_header, 1))

cmake_file = root / "hbl/CMakeLists.txt"
cmake = cmake_file.read_text()
marker = '    VERSION="${CMAKE_PROJECT_VERSION}"\n'
if cmake.count(marker) != 1 or "HBL_HEAP_RESERVE=${HBL_HEAP_RESERVE}" in cmake:
    raise SystemExit("Unexpected HBL CMake target definition layout")
cmake = cmake.replace(
    marker,
    marker + '    HBL_HEAP_RESERVE=${HBL_HEAP_RESERVE}\n',
    1,
)
cmake = cmake.replace(
    "add_executable(hbl\n",
    'set(HBL_HEAP_RESERVE "100663296" CACHE STRING "HBL heap reserve in bytes")\n\nadd_executable(hbl\n',
    1,
)
cmake_file.write_text(cmake)
print(f"Applied HBL-only heap reserve: {reserve} bytes")
PY

python3 "$ROOT/scripts/apply-forwarder-bootstrap.py" "$SRC"

cmake --preset Release -DHBL_HEAP_RESERVE="$reserve_bytes"
cmake --build --preset Release --parallel "$(nproc)"

echo "Built: $SRC/build/Release/sphaira.nro"
echo "HBL executable: $SRC/build/Release/hbl/exefs/main"
echo "HBL NPDM: $SRC/build/Release/hbl/exefs/main.npdm"
