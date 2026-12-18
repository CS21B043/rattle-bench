"""Matrix multiplication benchmark in pure Python, and with NumPy. See ../SPEC.md.

    python3 matmul.py naive|reordered|numpy N REPS
"""

import os
import statistics
import sys
import time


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


def main():
    if len(sys.argv) != 4:
        sys.exit("usage: matmul.py naive|reordered|numpy N REPS")
    variant, n, reps = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
    if not (1 <= n <= 2048 and reps >= 1):
        sys.exit("need 1 <= N <= 2048 and REPS >= 1")
    a, seed = values(n * n, 42)
    b, _ = values(n * n, seed)

    if variant == "numpy":
        import numpy as np

        a_np = np.array(a, dtype=np.int32).reshape(n, n)
        b_np = np.array(b, dtype=np.int32).reshape(n, n)

        def kernel():
            return a_np @ b_np

        label = "numpy"
    elif variant in ("naive", "reordered"):
        c = [0] * (n * n)
        fn = naive if variant == "naive" else reordered

        def kernel():
            fn(a, b, c, n)
            return c

        label = "python"
    else:
        sys.exit(f"unknown variant {variant}")

    kernel()  # warm-up
    times = []
    for _ in range(reps):
        start = time.perf_counter()
        result = kernel()
        times.append((time.perf_counter() - start) * 1e3)
    if variant == "numpy":
        checksum = int(result.sum(dtype=np.int64))
        variant = "matmul"
    else:
        checksum = sum(result)
    label = os.environ.get("LANG_LABEL", label)
    print(
        f"RESULT lang={label} variant={variant} n={n} reps={reps} "
        f"min_ms={min(times):.3f} median_ms={statistics.median(times):.3f} checksum={checksum}"
    )


if __name__ == "__main__":
    main()
