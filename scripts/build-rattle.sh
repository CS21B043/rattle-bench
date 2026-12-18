#!/usr/bin/env bash
# Builds Anthropic's Rattle compiler from source, at a pinned commit, on x86-64 Linux,
# and packages the result with a record of how it was built.
#
#   scripts/build-rattle.sh            # clone, bootstrap, package into dist/
#
# Upstream's requirements: x86-64 Linux with AVX2, 32 GiB of memory, rustup, gcc, Bash 4.4+,
# GNU coreutils 8.31+. The bootstrap takes four to six hours on 12 cores.

set -euo pipefail

RATTLE_REPO=${RATTLE_REPO:-https://github.com/anthropics/rattle.git}
RATTLE_COMMIT=${RATTLE_COMMIT:-3237c1496bb7566637d2bacf51c67d8c984d4e56}
SRC=${SRC:-$HOME/rattle-src}
OUT=${OUT:-$(cd "$(dirname "$0")/.." && pwd)/dist}

stamp() { date -u +%Y-%m-%dT%H:%M:%SZ; }
say() { echo "[$(stamp)] $*"; }

grep -qw avx2 /proc/cpuinfo || { echo "This machine has no AVX2, which Rattle needs." >&2; exit 1; }
mem_gib=$(awk '/^MemTotal/ { print int($2 / 1048576) }' /proc/meminfo)
[ "$mem_gib" -ge 30 ] || echo "Warning: ${mem_gib} GiB of memory; upstream asks for 32 GiB." >&2

say "Installing system packages"
sudo apt-get update -qq
sudo apt-get install -y -qq build-essential musl-tools zstd curl git >/dev/null

if ! command -v rustup >/dev/null; then
  say "Installing rustup"
  curl -sSf https://sh.rustup.rs | sh -s -- -y --profile minimal --default-toolchain none
fi
# shellcheck disable=SC1091
source "$HOME/.cargo/env"

say "Fetching rattle at $RATTLE_COMMIT"
if [ ! -d "$SRC/.git" ]; then
  git init -q "$SRC"
  git -C "$SRC" remote add origin "$RATTLE_REPO"
fi
git -C "$SRC" fetch -q --depth 1 origin "$RATTLE_COMMIT"
git -C "$SRC" checkout -q --detach FETCH_HEAD

(cd "$SRC/antt" && rustup target add x86_64-unknown-linux-musl)

say "Bootstrapping (this is the long part)"
start=$(date +%s)
(cd "$SRC/rattle" && ./bootstrap.sh)
end=$(date +%s)
say "Bootstrap finished in $(( (end - start) / 60 )) minutes"

say "Packaging"
short=${RATTLE_COMMIT:0:9}
name=rattle-$short-x86_64-linux
mkdir -p "$OUT/$name"
install -m 755 "$SRC/rattle/build/rattle" "$OUT/$name/rattle"
cp "$SRC/LICENSE" "$SRC/NOTICE" "$OUT/$name/"
{
  echo "rattle commit:   $RATTLE_COMMIT"
  echo "built:           $(stamp)"
  echo "bootstrap time:  $(( (end - start) / 60 )) minutes"
  echo "cpu:             $(grep -m1 'model name' /proc/cpuinfo | cut -d: -f2- | xargs)"
  echo "cores:           $(nproc)"
  echo "memory:          ${mem_gib} GiB"
  echo "kernel:          $(uname -sr)"
  echo "rustc (antt):    $(cd "$SRC/antt" && rustc --version)"
  echo "stage 4 = stage 5: yes (bootstrap.sh fails otherwise)"
} > "$OUT/$name/BUILD-INFO.txt"
(cd "$OUT/$name" && sha256sum rattle > SHA256SUMS)
tar -C "$OUT" -cf - "$name" | zstd -19 -T0 -q -o "$OUT/$name.tar.zst"
(cd "$OUT" && sha256sum "$name.tar.zst" > "$name.tar.zst.sha256")
say "Done: $OUT/$name.tar.zst"
cat "$OUT/$name/BUILD-INFO.txt" "$OUT/$name/SHA256SUMS"
