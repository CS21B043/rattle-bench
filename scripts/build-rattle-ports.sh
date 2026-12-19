#!/usr/bin/env bash
# Proves and compiles this repo's Rattle ports at O3, with upstream's own Bazel rule (rattle_binary).
#
#   RATTLE_SRC=path/to/anthropics-rattle RATTLE_BIN=path/to/rattle scripts/build-rattle-ports.sh OUTDIR
#
# RATTLE_SRC is a checkout of github.com/anthropics/rattle (the whole repository: its Bazel module
# reads ../x86-model). RATTLE_BIN is a compiler that scripts/build-rattle.sh built. The programs
# are written to OUTDIR as rattle-matmul and rattle-levenshtein. BENCHES picks others: a name with
# no benchmark folder is read from experiments/NAME, either main.rt alone or a src/ folder, with its
# own BUILD.bazel if it has one.
set -euo pipefail

here=$(cd "$(dirname "$0")/.." && pwd)
src=$(cd "${RATTLE_SRC:?set RATTLE_SRC}" && pwd)
bin=${RATTLE_BIN:?set RATTLE_BIN}
mkdir -p "${1:?give an output folder}"
out=$(cd "$1" && pwd)
ws=$src/rattle

mkdir -p "$ws/build"
install -m 755 "$bin" "$ws/build/rattle"   # where //:bootstrapped expects the compiler

benches=${BENCHES:-matmul levenshtein}
for bench in $benches; do
  pkg=$ws/bench/$bench
  rm -rf "$pkg"
  mkdir -p "$pkg/src"
  experiment=$here/experiments/$bench
  if [ -d "$experiment/src" ]; then
    cp -R "$experiment/src/." "$pkg/src/"
  else
    source=$here/$bench/rattle/rust-dialect/src/main.rt
    [ -f "$source" ] || source=$experiment/main.rt
    cp "$source" "$pkg/src/main.rt"
  fi
  if [ -f "$experiment/BUILD.bazel" ]; then
    cp "$experiment/BUILD.bazel" "$pkg/BUILD.bazel"
    continue
  fi
  cat > "$pkg/BUILD.bazel" <<BUILD
load("//bazel:rules.bzl", "rattle_binary")

# Proved (the default), and compiled with every optimization pass.
rattle_binary(
    name = "$bench",
    o3 = True,
    deps = ["//library/std"],
)
BUILD
done

cd "$ws"
start=$(date +%s)
bazel build $(for b in $benches; do echo "//bench/$b"; done)
echo "proved and built in $(( ($(date +%s) - start) / 60 )) minutes, including the standard library"
for bench in $benches; do
  file=$(bazel cquery --output=files "//bench/$bench" 2>/dev/null | head -1)
  install -m 755 "$file" "$out/rattle-$bench"
done
ls -l "$out"
