#!/usr/bin/env bash
# Builds every matrix multiplication implementation that this machine has a toolchain for, runs
# each one, and appends its RESULT lines to $OUT/raw.txt. Then run summarize.py on that file.
#
#   matmul/run.sh                      # the full run
#   SIZES="128" PY_SIZES="64" REPS=3 PROCS=1 matmul/run.sh    # a quick check
#   RATTLE_MATMUL=path/to/binary matmul/run.sh                # also run a Rattle build
#
# Each configuration runs in PROCS separate processes, with REPS timed runs in each.

set -euo pipefail
cd "$(dirname "$0")"

OUT=${OUT:-results}
SIZES=${SIZES:-256 512 1024}
PY_SIZES=${PY_SIZES:-128 256}
REPS=${REPS:-5}
PROCS=${PROCS:-3}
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
  echo "cores:    $(getconf _NPROCESSORS_ONLN)"
  command -v gcc >/dev/null && echo "gcc:      $(gcc --version | head -1)"
  command -v clang >/dev/null && echo "clang:    $(clang --version | head -1)"
  command -v rustc >/dev/null && echo "rustc:    $(rustc --version)"
  java -version >/dev/null 2>&1 && echo "java:     $(java -version 2>&1 | head -1)"
  command -v python3 >/dev/null && echo "python:   $(python3 --version)"
  python3 -c 'import numpy; print("numpy:    " + numpy.__version__)' 2>/dev/null || true
  [ -n "${RATTLE_MATMUL:-}" ] && echo "rattle:   ${RATTLE_VERSION:-$RATTLE_MATMUL}"
} > "$OUT/machine.txt"
cat "$OUT/machine.txt"

case "$(uname -m)" in
  x86_64) native=-march=native ;;
  *) native=-mcpu=native ;;
esac

# label, then the command; the variant, N and REPS are appended.
programs=()
add() { programs+=("$*"); }

# On macOS, gcc is clang under another name; only a real GCC gets the c-gcc labels.
if command -v gcc >/dev/null && ! gcc --version 2>&1 | grep -qi clang; then
  gcc -O3 -o build/c-gcc c/matmul.c && add "c-gcc build/c-gcc"
  gcc -O3 $native -o build/c-gcc-native c/matmul.c && add "c-gcc-native build/c-gcc-native"
fi
if command -v clang >/dev/null; then
  clang -O3 -o build/c-clang c/matmul.c && add "c-clang build/c-clang"
  clang -O3 $native -o build/c-clang-native c/matmul.c && add "c-clang-native build/c-clang-native"
fi
if command -v rustc >/dev/null; then
  rustc -C opt-level=3 -o build/rust rust/matmul.rs && add "rust build/rust"
  rustc -C opt-level=3 -C target-cpu=native -o build/rust-native rust/matmul.rs && add "rust-native build/rust-native"
fi
if javac -version >/dev/null 2>&1; then
  javac -d build/java java/MatMul.java && add "java java -cp build/java MatMul"
fi
if [ -n "${RATTLE_MATMUL:-}" ]; then
  add "${RATTLE_LABEL:-rattle} $RATTLE_MATMUL"
fi

variants_of() {
  case "$1" in
    rust*) echo naive reordered naive-unchecked reordered-unchecked ;;
    *) echo naive reordered ;;
  esac
}

for program in "${programs[@]}"; do
  read -r label cmd <<< "$program"
  for variant in $(variants_of "$label"); do
    for n in $SIZES; do
      for _ in $(seq "$PROCS"); do
        LANG_LABEL=$label $cmd "$variant" "$n" "$REPS" | tee -a "$raw"
      done
    done
  done
done

if command -v python3 >/dev/null; then
  for variant in naive reordered; do
    for n in $PY_SIZES; do
      for _ in $(seq "$PROCS"); do
        python3 python/matmul.py "$variant" "$n" 3 | tee -a "$raw"
      done
    done
  done
  if python3 -c 'import numpy' 2>/dev/null; then
    for n in $SIZES; do
      for _ in $(seq "$PROCS"); do
        python3 python/matmul.py numpy "$n" "$REPS" | tee -a "$raw"
      done
    done
  fi
fi

python3 summarize.py "$raw" | tee "$OUT/summary.md"
