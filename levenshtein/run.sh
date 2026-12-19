#!/usr/bin/env bash
# Builds every Levenshtein implementation that this machine has a toolchain for, runs each one,
# and appends its RESULT lines to $OUT/raw.txt, then summarizes them in $OUT/summary.md.
#
#   levenshtein/run.sh                                            # the full run
#   SIZES="20" PY_SIZES="12" REPS=1 PROCS=1 levenshtein/run.sh    # a quick check
#   RATTLE_LEV=path/to/binary levenshtein/run.sh                  # also run a Rattle build
#
# Every language is run at four levels: naive and tworow on one thread, and optimized on one
# thread and on every core. Pure Python runs naive and tworow only at PY_SIZES.

set -euo pipefail
cd "$(dirname "$0")"

OUT=${OUT:-results}
SIZES=${SIZES:-20 50 200}
PY_SIZES=${PY_SIZES:-20}
BIG_SIZES=${BIG_SIZES:-1000}   # only for the optimized variant, and never for pure Python
REPS=${REPS:-3}
PROCS=${PROCS:-3}
CORES=$(getconf _NPROCESSORS_ONLN)
mkdir -p build "$OUT"
raw=$OUT/raw.txt
: > "$raw"
../common/machine.sh > "$OUT/machine.txt"
cat "$OUT/machine.txt"

case "$(uname -m)" in
  x86_64) native=-march=native ;;
  *) native=-mcpu=native ;;
esac

programs=()
add() { programs+=("$1|$2|$3|$4"); }
all="naive tworow optimized"

if command -v gcc >/dev/null && ! gcc --version 2>&1 | grep -qi clang; then
  gcc -O3 -pthread -o build/c-gcc c/lev.c && add c-gcc "$SIZES" "$all" build/c-gcc
  gcc -O3 $native -pthread -o build/c-gcc-native c/lev.c && add c-gcc-native "$SIZES" "$all" build/c-gcc-native
fi
if command -v clang >/dev/null; then
  clang -O3 -pthread -o build/c-clang c/lev.c && add c-clang "$SIZES" "$all" build/c-clang
  clang -O3 $native -pthread -o build/c-clang-native c/lev.c && add c-clang-native "$SIZES" "$all" build/c-clang-native
fi
if command -v rustc >/dev/null; then
  rustc -C opt-level=3 -o build/rust rust/lev.rs && add rust "$SIZES" "$all" build/rust
  rustc -C opt-level=3 -C target-cpu=native -o build/rust-native rust/lev.rs && add rust-native "$SIZES" "$all" build/rust-native
  # Release builds don't check arithmetic for overflow; Rattle's Rust dialect does. This build
  # turns Rust's checks on, to measure what they cost.
  rustc -C opt-level=3 -C overflow-checks=on -o build/rust-overflow-checks rust/lev.rs &&
    add rust-overflow-checks "$SIZES" "naive tworow" build/rust-overflow-checks
fi
if javac -version >/dev/null 2>&1; then
  javac -d build/java java/Lev.java && add java "$SIZES" "$all" "java -cp build/java Lev"
fi
if [ -n "${RATTLE_LEV:-}" ]; then
  add "${RATTLE_LABEL:-rattle}" "$SIZES" "${RATTLE_VARIANTS:-naive tworow naive-wrapping tworow-wrapping optimized}" "$RATTLE_LEV"
fi
if command -v python3 >/dev/null; then
  add python "$PY_SIZES" "naive tworow" "python3 python/lev.py"
  add python "$SIZES" "optimized" "python3 python/lev.py"
fi

run() {
  local label=$1 threads=$2
  shift 2
  for _ in $(seq "$PROCS"); do
    LANG_LABEL=$label THREADS=$threads "$@" 2>/dev/null | grep '^RESULT' | tee -a "$raw"
  done
}

for program in "${programs[@]}"; do
  IFS='|' read -r label sizes variants cmd <<< "$program"
  for variant in $variants; do
    vsizes=$sizes
    if [ "$variant" = optimized ] && [ "$label" != python ]; then vsizes="$sizes $BIG_SIZES"; fi
    for n in $vsizes; do
      # shellcheck disable=SC2086
      run "$label" 1 $cmd "$variant" "$n" "$REPS"
      if [ "$variant" = optimized ] && [ "$CORES" -gt 1 ]; then run "$label" "$CORES" $cmd "$variant" "$n" "$REPS"; fi
    done
  done
done

python3 ../common/summarize.py --unit "Gcells/s" "$raw" | tee "$OUT/summary.md"
