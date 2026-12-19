#!/usr/bin/env bash
# Describes this machine and its toolchains, for a results folder.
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
python3 -c 'import numpy; print("numpy:    " + numpy.__version__)' 2>/dev/null
[ -n "${RATTLE_VERSION:-}" ] && echo "rattle:   $RATTLE_VERSION"
true
