"""Levenshtein distance benchmark in pure Python. See ../SPEC.md.

    python3 lev.py naive|tworow|optimized N REPS

`optimized` is Myers' bit-parallel algorithm. Python's integers have no fixed width, so the whole
pattern is one integer however long it is, and no blocks are needed. The pairs are shared over
THREADS worker processes (default: all cores), since threads can't run Python code in parallel.
"""

import multiprocessing
import os
import statistics
import sys
import time


def make_strings(count):
    seed = 42

    def next_value(k):
        nonlocal seed
        seed = (seed * 1103515245 + 12345) % 2147483648
        return (seed >> 16) % k

    strs = []
    for _ in range(count):
        length = 100 + next_value(401)
        strs.append(bytes(next_value(4) for _ in range(length)))
    return strs


def naive(a, b):
    m, n = len(a), len(b)
    d = [[0] * (n + 1) for _ in range(m + 1)]
    for i in range(m + 1):
        d[i][0] = i
    for j in range(n + 1):
        d[0][j] = j
    for i in range(1, m + 1):
        x = a[i - 1]
        row, above = d[i], d[i - 1]
        for j in range(1, n + 1):
            row[j] = min(above[j] + 1, row[j - 1] + 1, above[j - 1] + (x != b[j - 1]))
    return d[m][n]


def tworow(a, b):
    n = len(b)
    prev = list(range(n + 1))
    for i, x in enumerate(a, 1):
        cur = [i] + [0] * n
        for j in range(1, n + 1):
            cur[j] = min(prev[j] + 1, cur[j - 1] + 1, prev[j - 1] + (x != b[j - 1]))
        prev = cur
    return prev[n]


def build_peq(s):
    peq = [0, 0, 0, 0]
    for i, c in enumerate(s):
        peq[c] |= 1 << i
    return peq


def myers(peq, m, b):
    mask = (1 << m) - 1
    last = 1 << (m - 1)
    vp, vn, score = mask, 0, m
    for c in b:
        x = peq[c]
        d0 = ((((x & vp) + vp) ^ vp) | x | vn) & mask
        hp = (vn | ~(d0 | vp)) & mask
        hn = d0 & vp
        if hp & last:
            score += 1
        if hn & last:
            score -= 1
        hp = ((hp << 1) | 1) & mask  # the top row counts up by one
        hn = (hn << 1) & mask
        vp = (hn | ~(d0 | hp)) & mask
        vn = hp & d0
    return score


_STRS = []
_THREADS = 1


def _rows(t):
    strs = _STRS
    peqs = [build_peq(s) for s in strs]
    total = 0
    for i in range(t, len(strs), _THREADS):  # rows dealt round-robin, to balance the triangle
        peq, m = peqs[i], len(strs[i])
        for j in range(i + 1, len(strs)):
            total += myers(peq, m, strs[j])
    return total


def main():
    global _STRS, _THREADS
    if len(sys.argv) != 4:
        sys.exit("usage: lev.py naive|tworow|optimized N REPS")
    variant, count, reps = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
    if variant not in ("naive", "tworow", "optimized"):
        sys.exit(f"unknown variant {variant}")
    if count < 2 or reps < 1:
        sys.exit("need N >= 2 and REPS >= 1")
    strs = make_strings(count)
    cells = sum(len(strs[i]) * len(strs[j]) for i in range(count) for j in range(i + 1, count))

    threads = 1
    pool = None
    if variant == "optimized":
        threads = max(1, int(os.environ.get("THREADS", os.cpu_count() or 1)))
        _STRS, _THREADS = strs, threads
        if threads > 1:
            pool = multiprocessing.get_context("fork").Pool(threads)

        def run():
            return sum(pool.map(_rows, range(threads))) if pool else _rows(0)
    else:
        dist = naive if variant == "naive" else tworow

        def run():
            return sum(dist(strs[i], strs[j]) for i in range(count) for j in range(i + 1, count))

    # Warm-up: repeat for at least one second, so caches and clocks are settled.
    warm = time.perf_counter()
    checksum = run()
    while time.perf_counter() - warm < 1.0:
        checksum = run()
    times = []
    for _ in range(reps):
        start = time.perf_counter()
        checksum = run()
        times.append((time.perf_counter() - start) * 1e3)
    label = os.environ.get("LANG_LABEL", "python")
    print(
        f"RESULT lang={label} variant={variant} n={count} reps={reps} threads={threads} work={cells} "
        f"min_ms={min(times):.3f} median_ms={statistics.median(times):.3f} checksum={checksum}"
    )


if __name__ == "__main__":
    main()
