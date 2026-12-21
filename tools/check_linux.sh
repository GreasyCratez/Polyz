#!/usr/bin/env bash
# Polyz: the extra checks that need Linux (or WSL), on top of python tools/build_all.py.
#
#   tools/check_linux.sh        DSP tests under ASan/UBSan, arm32 libc-import check, native .so
#                               (and the OSC page slot test of the real library)
#
# Run tools/build_all.py first (it makes the arm32 build this inspects). Needs g++, readelf and python3; zig from the
# SDK, from $ZIG, or ~/mftools/zigpkg/ziglang/zig. The SDK is two folders up (<sdk>/plugins/Polyz) or $MPC_SDK.
set -euo pipefail
PROJ="$(cd "$(dirname "$0")/.." && pwd)"
SDK="${MPC_SDK:-$(cd "$PROJ/../.." && pwd)}"
SLUG=polyz
cd "$PROJ"
ZIG="${ZIG:-$(command -v zig || echo "$HOME/mftools/zigpkg/ziglang/zig")}"
[ -n "${PYLIB:-}" ] && export PYTHONPATH="$PYLIB${PYTHONPATH:+:$PYTHONPATH}"
[ -d "$HOME/mftools/pylib" ] && export PYTHONPATH="$HOME/mftools/pylib${PYTHONPATH:+:$PYTHONPATH}"
ZIGARG=(); [ -x "$ZIG" ] && ZIGARG=(--zig "$ZIG")
[ -f "$SDK/tools/build.py" ] || { echo "No MPC Plugin SDK at $SDK (set MPC_SDK)"; exit 1; }

echo "== DSP tests (ASan/UBSan): colour stage and Russian filter"
mkdir -p build/linux
for t in color_test russian_test; do
  g++ -std=c++17 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -Iengine tools/$t.cpp -o build/linux/${t}_asan
  ./build/linux/${t}_asan > build/linux/${t}_asan.log 2>&1 || { cat build/linux/${t}_asan.log; exit 1; }
  echo "$t ok"
done

echo "== arm32 imports that pass structs to libc (the DualBank fstat lesson)"
ARM32=$(find build -name "$SLUG-arm32.so" | head -1)
[ -n "$ARM32" ] || { echo "no arm32 build: run python tools/build_all.py first"; exit 1; }
if readelf --dyn-syms "$ARM32" | grep -E ' (fstat|stat|lstat|__fxstat|__xstat)' ; then
  echo "WARNING: struct-passing libc call in arm32 build"; else echo "none"; fi

echo "== native Linux .so"
(cd "$SDK" && python3 tools/build.py "$PROJ" --target native "${ZIGARG[@]}" >/dev/null)

echo "== the real Linux library: OSC page slots, programs and reports"
python3 -B tools/test_osc_slots.py "$PROJ/build/native/$SLUG.so" > build/linux/osc_slots.log 2>&1 || { cat build/linux/osc_slots.log; exit 1; }
tail -1 build/linux/osc_slots.log
echo "== all Linux checks passed"
