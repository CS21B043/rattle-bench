# Experiment: the reordered loop in plain Rattle, with N known only at run time

In Rattle's Rust dialect, the reordered matrix multiplication checks every addition and multiplication for overflow, and those checks keep it scalar (see the main README). In plain Rattle, overflow and out-of-bounds indices aren't checked at run time: each operation is a proof obligation instead. Does the same loop, written in plain Rattle with ordinary `+=` and `*`, compile to vector code when N is only known at run time?

[`src/plain.rt`](src/plain.rt) is that loop, as a plain-Rattle module (`#![dialect(Rattle)]`) called from the benchmark's harness in [`src/main.rt`](src/main.rt). **This build is not proved** (`proved = False` in [`BUILD.bazel`](BUILD.bazel)): its obligations, that no sum overflows and every index is in bounds, are not discharged. The inputs satisfy them by construction (see [`matmul/SPEC.md`](../../matmul/SPEC.md)), and every program printed the same checksum.

[Run 50506851880](https://github.com/CS21B043/rattle-bench/actions/runs/50506851880) of **Experiment plain Rattle**: an AMD EPYC 7763 runner, Rattle `3237c1496` at `-O3`, rustc 1.100.1, one pinned core. Each cell is the median of the best time in each of three processes.

| ms | 256×256 | 512×512 | 1024×1024 |
|---|--:|--:|--:|
| **Plain Rattle, slices** | **0.81** | **7.76** | **62.5** |
| Rust dialect, slices, wrapping | 0.86 | 7.95 | 63.9 |
| Rust dialect, `&Vec`, wrapping | 1.82 | 12.9 | 93.6 |
| Rust dialect, slices, overflow checks | 10.94 | 86.6 | 691 |
| Rust dialect, `&Vec`, overflow checks (the benchmark's version) | 22.27 | 177.8 | 1,433 |
| Rust, `-C target-cpu=native` | 1.38 | 10.9 | 92.2 |
| Rust (default) | 3.23 | 26.8 | 206 |

The plain loop takes 1/27 of the time of the benchmark's checked version at 256, and less time than Rust's with `-C target-cpu=native` at every size.

## The machine code

The plain loop compiles to AVX2: eight lanes per instruction, unrolled four times, with no overflow branches and no index checks inside the loop. Its bound is the run-time N, in a register:

```
1cfa8:  vpmulld ymm1,ymm0,YMMWORD PTR [rsi+rax*4]
1cfae:  vpaddd  ymm1,ymm1,YMMWORD PTR [rcx+rax*4]
1cfb3:  vmovups YMMWORD PTR [rcx+rax*4],ymm1
        ... three more times, at +0x20, +0x40 and +0x60 ...
1cff1:  add     rax,0x20
1cff5:  cmp     rax,rbx
1cff8:  jb      1cfa8
```

## Proved and unproved builds compile the same

The same run also built [`experiments/vecslice`](../vecslice) proved. Its Rust-dialect loops took the same time as the identical loops in this unproved build (10.92 and 10.94 ms checked at 256, and 0.88 and 0.86 ms wrapping), which agrees with [saromanov's finding](https://github.com/anthropics/rattle/issues/128) that proving a function doesn't change its machine code. So a proof of this loop's obligations would make this code safe; it isn't expected to change it.

## What this shows and doesn't

- With N known only at run time, plain Rattle's loop vectorizes, and runs as fast as the Rust dialect's with wrapping arithmetic.
- It is not proved. A proof that no sum overflows and no index leaves its slice, for any N and inputs below 1000, is the missing step; without it this is not safe Rattle.
- It is one CPU type, a different one from the benchmark's Intel runner and from the [vec vs slice](../vecslice) experiment's AMD EPYC 9V74.
