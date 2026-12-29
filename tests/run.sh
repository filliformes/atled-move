#!/bin/bash
# Every test, in parallel, about a minute. Needs Docker; python with numpy for the level, tuning and filter checks.
# Usage: tests/run.sh
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"; cd "$ROOT"
OUT=build/test; rm -rf "$OUT"; mkdir -p "$OUT/lv"
M="$ROOT"; command -v cygpath >/dev/null && M="$(cygpath -w "$ROOT")"
IMG="${ATLED_GCC:-gcc:13-bookworm}"
job() { MSYS_NO_PATHCONV=1 docker run --rm --init --cpus 2 -v "$M:/p" -w /p "$IMG" bash -ec "$2" > "$OUT/$1.txt" 2>&1 && echo "PASS $1" || { echo "FAIL $1"; touch "$OUT/failed"; }; }

job circuit 'gcc -O2 -Wall -Wextra tests/circuit.c -lm -o /tmp/c; /tmp/c' &
job ui      'gcc -O2 -Wall -Wextra tests/ui.c src/engine/delta.c -lm -o /tmp/ui; mkdir -p /tmp/d; /tmp/ui /tmp/d; python3 -I tests/check_ui.py /tmp/d;
             gcc -O2 -include src/engine/delta.c tests/wheels.c -lm -o /tmp/w; /tmp/w' &
job fuzz    'gcc -O2 -ffast-math tests/fuzz.c -lm -o /tmp/f; gcc -g -O1 -fsanitize=address,undefined -fno-sanitize-recover=all tests/fuzz.c -lm -o /tmp/g; /tmp/f 31 & a=$!; /tmp/g 32; wait $a' &
job guard   'gcc -O2 -ffast-math tests/guard.c -lm -o /tmp/g; /tmp/g' &
job presets 'gcc -O2 tests/presets.c src/engine/delta.c -lm -o /tmp/n; /tmp/n' &
wait
job render 'gcc -w -O2 -ffast-math tests/render.c src/engine/delta.c -o /tmp/render -lm; gcc -w -O2 tests/filter_probe.c -lm -o /tmp/fp; cd build/test/lv; /tmp/fp; R=/tmp/render
  M="synth_vol=10 strings_vol=0 volume=10"; T="synth_vol=0 strings_vol=10 volume=10"
  { echo "$R l_syn.f32 2 $M sg8=10 cutoff=10 reso=0 @0:+57"; echo "$R l_gate.f32 2 $M sg8=10 cutoff=10 reso=0 vca_mode=1 @0:+57"; echo "$R l_str.f32 2 $T oct_bal=5 s_attack=0 @0:+36"; echo "$R l_noi.f32 2 $M sg8=0 noise=10 cutoff=5 reso=0 @0:+57"
    for a in 0 5 10; do echo "$R ea$a.f32 8 $M attack=$a @0.1:+57"; echo "$R ed$a.f32 8 $M decay=$a sustain=0 @0.1:+57"; echo "$R er$a.f32 8 $M release=$a @0.1:+57 @1:-57"; echo "$R sa$a.f32 9 $T s_attack=$a @0.1:+57"; echo "$R sr$a.f32 9 $T s_attack=0 s_release=$a @0.1:+57 @1:-57"; done
    for n in 36 45 48 54 59 69 84; do echo "$R n$n.f32 2.5 $M sg8=10 cutoff=8 reso=0 @0:+$n"; done; for n in 84 96; do echo "$R a$n.f32 2.5 $M sg8=10 cutoff=10 reso=0 @0:+$n"; done; } | xargs -P 4 -I{} sh -c "{}"'
tail -n 2 "$OUT"/{circuit,ui,fuzz,guard}.txt
PY="${PYTHON:-python3}"; "$PY" -c 'import numpy' 2>/dev/null || PY=python
if "$PY" -c 'import numpy' 2>/dev/null; then
  "$PY" -I tests/level_check.py "$OUT/lv"; "$PY" -I tests/basic_check.py "$OUT/lv"; "$PY" -I tests/filter_check.py "$OUT/lv/filt.txt"
else echo "numpy missing: level, tuning and filter checks SKIPPED"; fi
rm -f "$OUT"/lv/*.f32; [ ! -e "$OUT/failed" ] || { echo "SOME TESTS FAILED: see $OUT"; exit 1; }
