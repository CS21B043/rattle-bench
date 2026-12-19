#!/usr/bin/env bash
# Builds every matrix multiplication implementation that this machine has a toolchain for, runs
# each one, and appends its RESULT lines to $OUT/raw.txt, then summarizes them in $OUT/summary.md.
#
#   matmul/run.sh                                             # the full run
#   SIZES="128" PY_SIZES="64" REPS=3 PROCS=1 matmul/run.sh    # a quick check
#   RATTLE_MATMUL=path/to/binary matmul/run.sh                # also run a Rattle build
#
# Every language is run at four levels: naive and reordered on one thread, and optimized on one
# thread and on every core. Each configuration runs in PROCS separate processes, with REPS timed
# runs in each.

set -euo pipefail
cd "$(dirname "$0")"

OUT=${OUT:-results}
SIZES=${SIZES:-256 512 1024}
PY_SIZES=${PY_SIZES:-128 256}
BIG_SIZES=${BIG_SIZES:-2048}   # only for the optimized variants, and never for pure Python
REPS=${REPS:-5}
PROCS=${PROCS:-3}
CORES=$(getconf _NPROCESSORS_ONLN)
mkdir -p build "$OUT"
raw=$OUT/raw.txt
: > "$raw"

{
  echo "date:     $(date -u +%Y-%m-%dT%H:%M:%SZ)"
  echo "os:       $(uname -srm)"
  if [ -r /proc/cpuinfo ]; then
    echo "cpu:      $(grep -m1 'model name' /proc/cpuinfo | cut -d: -f2- | xargs)"
    echo "memory:   $(awk '/^MemTotal/ { printf "%.1f GiB", $2 / 1048576 }' /proc/meminfo)"
  else
    echo "cpu:      $(sysctl -n machdep.cpu.brand_string 2>/dev/null)"
    echo "memory:   $(( $(sysctl -n hw.memsize 2>/dev/null || echo 0) / 1073741824 )) GiB"
  fi
  echo "cores:    $CORES"
  if command -v lscpu >/dev/null; then
    # Physical cores matter: a vCPU may be one of two hardware threads on a core.
    echo "topology: $(lscpu | awk -F: '/^Socket\(s\)/ { s = $2 } /^Core\(s\) per socket/ { c = $2 } /^Thread\(s\) per core/ { t = $2 } END { gsub(/ /, "", s); gsub(/ /, "", c); gsub(/ /, "", t); printf "%s socket(s) x %s core(s) x %s thread(s) per core", s, c, t }')"
    echo "caches:   $(lscpu | awk -F: '/^L1d cache|^L2 cache|^L3 cache/ { gsub(/^ +/, "", $2); printf "%s%s %s", sep, $1, $2; sep = ", " }')"
  fi
  gcc --version 2>&1 | grep -qi clang || { command -v gcc >/dev/null && echo "gcc:      $(gcc --version | head -1)"; }
  command -v clang >/dev/null && echo "clang:    $(clang --version | head -1)"
  command -v rustc >/dev/null && echo "rustc:    $(rustc --version)"
  java -version >/dev/null 2>&1 && echo "java:     $(java -version 2>&1 | head -1)"
  command -v python3 >/dev/null && echo "python:   $(python3 --version)"
  python3 -c 'import numpy; print("numpy:    " + numpy.__version__)' 2>/dev/null || true
  [ -n "${RATTLE_MATMUL:-}" ] && echo "rattle:   ${RATTLE_VERSION:-$RATTLE_MATMUL}"
  true
} > "$OUT/machine.txt"
cat "$OUT/machine.txt"

case "$(uname -m)" in
  x86_64) native=-march=native ;;
  *) native=-mcpu=native ;;
esac

# Each entry is a label, the sizes to run, the variants, then the command. The variant, N and
# REPS are appended to the command.
programs=()
add() { programs+=("$1|$2|$3|$4"); }
compiled="naive reordered optimized"

# On macOS, gcc is clang under another name; only a real GCC gets the c-gcc labels.
if command -v gcc >/dev/null && ! gcc --version 2>&1 | grep -qi clang; then
  gcc -O3 -pthread -o build/c-gcc c/matmul.c && add c-gcc "$SIZES" "$compiled" build/c-gcc
  gcc -O3 $native -pthread -o build/c-gcc-native c/matmul.c && add c-gcc-native "$SIZES" "$compiled" build/c-gcc-native
  # -O3 is usually faster than -O2, but not always: optimization passes are heuristics.
  gcc -O2 -pthread -o build/c-gcc-O2 c/matmul.c && add c-gcc-O2 "$SIZES" "$compiled" build/c-gcc-O2
fi
if command -v clang >/dev/null; then
  clang -O3 -pthread -o build/c-clang c/matmul.c && add c-clang "$SIZES" "$compiled" build/c-clang
  clang -O3 $native -pthread -o build/c-clang-native c/matmul.c && add c-clang-native "$SIZES" "$compiled" build/c-clang-native
  clang -O2 -pthread -o build/c-clang-O2 c/matmul.c && add c-clang-O2 "$SIZES" "$compiled" build/c-clang-O2
fi
if command -v rustc >/dev/null; then
  rust_variants="naive reordered naive-unchecked reordered-unchecked optimized"
  rustc -C opt-level=3 -o build/rust rust/matmul.rs && add rust "$SIZES" "$rust_variants" build/rust
  rustc -C opt-level=3 -C target-cpu=native -o build/rust-native rust/matmul.rs && add rust-native "$SIZES" "$rust_variants" build/rust-native
  rustc -C opt-level=2 -o build/rust-O2 rust/matmul.rs && add rust-O2 "$SIZES" "$rust_variants" build/rust-O2
  # Release builds don't check arithmetic for overflow; Rattle's Rust dialect does. This build
  # turns Rust's checks on, to measure what they cost in the reordered loop.
  rustc -C opt-level=3 -C overflow-checks=on -o build/rust-overflow-checks rust/matmul.rs &&
    add rust-overflow-checks "$SIZES" "naive reordered" build/rust-overflow-checks
fi
if javac -version >/dev/null 2>&1; then
  javac --add-modules jdk.incubator.vector -d build/java java/MatMul.java 2>/dev/null &&
    add java "$SIZES" "$compiled" "java --add-modules jdk.incubator.vector -cp build/java MatMul"
fi
if [ -n "${RATTLE_MATMUL:-}" ]; then
  add "${RATTLE_LABEL:-rattle}" "$SIZES" "${RATTLE_VARIANTS:-naive reordered naive-wrapping reordered-wrapping optimized}" "$RATTLE_MATMUL"
fi
if command -v python3 >/dev/null; then
  add python "$PY_SIZES" "naive reordered optimized" "python3 python/matmul.py"
  if python3 -c 'import numpy' 2>/dev/null; then
    add numpy "$SIZES" "numpy numpy-optimized" "python3 python/matmul.py"
  fi
fi

# run LABEL THREADS COMMAND...: THREADS also caps the BLAS libraries that NumPy may use.
run() {
  local label=$1 threads=$2
  shift 2
  for _ in $(seq "$PROCS"); do
    LANG_LABEL=$label THREADS=$threads OPENBLAS_NUM_THREADS=$threads OMP_NUM_THREADS=$threads \
      MKL_NUM_THREADS=$threads VECLIB_MAXIMUM_THREADS=$threads "$@" 2>/dev/null | grep '^RESULT' | tee -a "$raw"
  done
}

for program in "${programs[@]}"; do
  IFS='|' read -r label sizes variants cmd <<< "$program"
  for variant in $variants; do
    vsizes=$sizes
    case "$variant" in optimized | numpy-optimized) [ "$label" = python ] || vsizes="$sizes $BIG_SIZES" ;; esac
    for n in $vsizes; do
      reps=$REPS
      [ "$label" = python ] && reps=3
      # shellcheck disable=SC2086
      case "$variant" in
        optimized | numpy-optimized)
          run "$label" 1 $cmd "$variant" "$n" "$reps"
          if [ "$CORES" -gt 1 ]; then run "$label" "$CORES" $cmd "$variant" "$n" "$reps"; fi
          ;;
        *) run "$label" 1 $cmd "$variant" "$n" "$reps" ;;
      esac
    done
  done
done

python3 ../common/summarize.py --unit GMAC/s "$raw" | tee "$OUT/summary.md"
