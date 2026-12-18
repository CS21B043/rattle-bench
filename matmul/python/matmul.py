"""Matrix multiplication benchmark in pure Python, and with NumPy. See ../SPEC.md.

    python3 matmul.py naive|reordered|optimized N REPS          pure Python
    python3 matmul.py numpy|numpy-optimized N REPS              NumPy

`optimized` (pure Python) transposes B so that each entry of C is one `sum(map(mul, row, col))`,
whose loop runs in C inside the interpreter, and splits the rows of C over THREADS worker
processes (default: all cores), since threads can't run Python code in parallel.

`numpy` multiplies the int32 arrays, which NumPy does with its own loops. `numpy-optimized`
converts them to float64 and multiplies with BLAS, which is exact here: every product and every
sum is an integer below 2^53. BLAS uses THREADS threads (run.sh sets its environment variables).
"""

import multiprocessing
import os
import statistics
import sys
import time
from operator import mul


def values(count, seed):
    out = []
    for _ in range(count):
        seed = (seed * 1103515245 + 12345) % 2147483648
        out.append((seed >> 16) % 1000)
    return out, seed


def naive(a, b, c, n):
    for i in range(n):
        row = i * n
        for j in range(n):
            s = 0
            for k in range(n):
                s += a[row + k] * b[k * n + j]
            c[row + j] = s


def reordered(a, b, c, n):
    for i in range(n * n):
        c[i] = 0
    for i in range(n):
        row = i * n
        for k in range(n):
            x = a[row + k]
            kn = k * n
            for j in range(n):
                c[row + j] += x * b[kn + j]


_A = _B = None
_N = 0


def _rows(bounds):
    lo, hi = bounds
    n = _N
    cols = list(zip(*[_B[k * n:(k + 1) * n] for k in range(n)]))
    out = []
    for i in range(lo, hi):
        row = _A[i * n:(i + 1) * n]
        out.append([sum(map(mul, row, col)) for col in cols])
    return lo, out


def threads_wanted():
    return max(1, int(os.environ.get("THREADS", os.cpu_count() or 1)))


def main():
    if len(sys.argv) != 4:
        sys.exit("usage: matmul.py naive|reordered|optimized|numpy|numpy-optimized N REPS")
    variant, n, reps = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
    if not (1 <= n <= 2048 and reps >= 1):
        sys.exit("need 1 <= N <= 2048 and REPS >= 1")
    a, seed = values(n * n, 42)
    b, _ = values(n * n, seed)

    threads = 1
    if variant in ("numpy", "numpy-optimized"):
        import numpy as np

        a_np = np.array(a, dtype=np.int32).reshape(n, n)
        b_np = np.array(b, dtype=np.int32).reshape(n, n)
        if variant == "numpy":
            def kernel():
                return a_np @ b_np
        else:
            threads = threads_wanted()

            def kernel():
                return (a_np.astype(np.float64) @ b_np.astype(np.float64)).astype(np.int32)

        label = "numpy"
    elif variant == "optimized":
        global _A, _B, _N
        _A, _B, _N = a, b, n
        threads = threads_wanted()
        pool = multiprocessing.get_context("fork").Pool(threads) if threads > 1 else None
        bounds = [(n * t // threads, n * (t + 1) // threads) for t in range(threads)]
        c = [0] * (n * n)

        def kernel():
            parts = pool.map(_rows, bounds) if pool else [_rows(bounds[0])]
            for lo, rows in parts:
                for r, row in enumerate(rows):
                    c[(lo + r) * n:(lo + r + 1) * n] = row
            return c

        label = "python"
    elif variant in ("naive", "reordered"):
        c = [0] * (n * n)
        fn = naive if variant == "naive" else reordered

        def kernel():
            fn(a, b, c, n)
            return c

        label = "python"
    else:
        sys.exit(f"unknown variant {variant}")

    # Warm-up: repeat for at least one second, so caches and clocks are settled.
    warm = time.perf_counter()
    kernel()
    while time.perf_counter() - warm < 1.0:
        kernel()
    times = []
    for _ in range(reps):
        start = time.perf_counter()
        result = kernel()
        times.append((time.perf_counter() - start) * 1e3)
    if variant.startswith("numpy"):
        checksum = int(result.sum(dtype=np.int64))
        variant = "matmul" if variant == "numpy" else "optimized"
    else:
        checksum = sum(result)
    label = os.environ.get("LANG_LABEL", label)
    print(
        f"RESULT lang={label} variant={variant} n={n} reps={reps} threads={threads} "
        f"min_ms={min(times):.3f} median_ms={statistics.median(times):.3f} checksum={checksum}"
    )


if __name__ == "__main__":
    main()
