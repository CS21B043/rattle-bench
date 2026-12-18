# Levenshtein distance: the rules every implementation follows

Each program is run as `PROGRAM VARIANT N REPS` and prints exactly one line:

```
RESULT lang=LANG variant=VARIANT n=N reps=REPS threads=T work=CELLS min_ms=X median_ms=Y checksum=Z
```

## Input

`N` DNA-like strings over the letters `ACGT`, made by the same 31-bit linear congruential
generator as the matrix multiplication benchmark:

```
s = 42
next(k): s = (s * 1103515245 + 12345) mod 2^31
         return (s >> 16) mod k
```

For each string in turn, its length is `100 + next(401)` (so 100 to 500 letters), and then each of
its letters is `"ACGT"[next(4)]`.

## Work

The Levenshtein distance (insertions, deletions and substitutions, each costing 1) of every pair
of strings `i < j`, with string `i` as the first argument. The checksum is the sum of all those
distances, and `work` is the number of cells in their dynamic-programming tables: the sum of
`len(i) × len(j)` over the pairs. The rate is in billions of cells per second.

## Variants and levels

| Level | Variant | Threads | What it is |
|---|---|--:|---|
| 1 | `naive` | 1 | The textbook algorithm: a full `(m+1) × (n+1)` table, allocated for each pair. |
| 2 | `tworow` | 1 | The same recurrence keeping only two rows, allocated for each pair. This is how most people write it. |
| 3 | `optimized` | 1 | Anything, on one core. Every language here uses Myers' bit-parallel algorithm in Hyyrö's block form: 64 cells per machine word, no allocation per pair. |
| 4 | `optimized` | all | The same, with the pairs shared across every core (`THREADS`, default: all of them). |

The rules for `optimized` are the same as for the matrix multiplication: the language's standard
toolchain and library only, an exact result for every input this spec allows, and all
preparation (such as building each string's bit masks) inside the timed run.

## Timing

An untimed warm-up that repeats the work for at least one second (so a JIT such as Java's has
compiled the kernel), then `REPS` timed runs of the whole set of pairs, on the language's
monotonic wall clock. `min_ms` and `median_ms` are over the timed runs.
