# Matrix multiplication: the rules every implementation follows

Each program is run as `PROGRAM VARIANT N REPS` and prints exactly one line:

```
RESULT lang=LANG variant=VARIANT n=N reps=REPS min_ms=X median_ms=Y checksum=Z
```

## Input

Two `N × N` matrices of 32-bit signed integers, stored flat in row-major order (`A[i*N + j]`).
A 31-bit linear congruential generator fills `A` and then `B`, row by row:

```
s = 42
next():  s = (s * 1103515245 + 12345) mod 2^31
         return (s >> 16) mod 1000
```

So every value is in `0..999`, and every language multiplies the same matrices.

## No overflow, by construction

`N ≤ 2048`, so every entry of `C` is at most `2048 × 999 × 999 = 2,043,906,048`, which is below
`2^31 − 1 = 2,147,483,647`. 32-bit arithmetic never overflows, so no program has undefined
behavior, and a verified program can prove it.

## Variants

- `naive`: `i, j, k` order. `C[i][j]` is the dot product of row `i` of `A` and column `j` of `B`.
- `reordered`: `i, k, j` order, so the inner loop walks `B` and `C` along rows.
- Some languages add variants of the same loops, such as Rust's `unchecked` ones, which skip bounds checks.

## Timing

- One untimed warm-up run, then `REPS` timed runs. A timed run covers the multiplication only,
  including zeroing `C` where the variant accumulates into it.
- The clock is the language's monotonic wall clock.
- `min_ms` and `median_ms` are over the timed runs.

## Checksum

The sum of every entry of `C` from the last run, as a 64-bit integer. It must agree across
languages for the same `N`, or the result is rejected.

## Why not the original programs

The programs in [`original/`](original) are kept for reference, and they have these problems as
benchmarks:

- `rand()` gives values up to `2^31 − 1`, so `A[i][k] * B[k][j]` overflows `int`. In C and C++
  that is undefined behavior: an `-fsanitize=undefined` build stops at the first multiplication.
- `C` is never read afterwards, so an optimizing compiler is allowed to delete the work being timed.
- Each language used a different `N`, a different random generator and a different clock
  (`clock()` is CPU time, Python's `time.time()` is wall time), so the timings couldn't be compared.
