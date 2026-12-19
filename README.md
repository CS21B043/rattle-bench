# rattle-bench

Independent, reproducible benchmarks of [Rattle](https://github.com/anthropics/rattle), Anthropic's verified, Rust-like systems language, against C, Rust, Java and Python on classic CS kernels. Every number below comes from one GitHub Actions run that anyone can repeat.

> **Unofficial, personal project.** It is not affiliated with, sponsored by or endorsed by Anthropic. Rattle is a research preview that Anthropic does not maintain; see its README for what it does and does not guarantee.

![Matrix multiplication: what each level of effort buys](docs/matmul-levels.png)

## First results

From [one run](https://github.com/CS21B043/rattle-bench/actions/runs/50411098686) of the **Benchmark all** workflow on a GitHub-hosted runner: AMD EPYC 9V74, 4 vCPUs, 15.6 GiB, Ubuntu 24.04. gcc 13.3, clang 18.1, rustc 1.100.1, OpenJDK 21, Python 3.12 with NumPy 2.5, and Rattle at commit `3237c1496`. Every language gave the same checksum at every size.

The Rattle programs are written in its Rust dialect. Upstream's `rattle_binary` rule proved them memory safe and compiled them at `-O3` in 10 minutes, standard library included. Like Rust, the dialect checks indices at run time. Unlike Rust's release builds, it also checks every addition and multiplication for overflow.

**Rattle and Rust, one core.** Each cell is the range of the best time in each of three separate processes. The ratio compares their medians.

| Kernel | Rattle | Rust | Rattle's time vs Rust's |
|---|--:|--:|--:|
| Levenshtein, bit-parallel (Myers), 200 strings (19,900 pairs) | 86.5–86.8 ms | 74.3 ms | 1.17× |
| Levenshtein, textbook two-row, 200 strings (19,900 pairs) | 2.75–2.76 s | 2.47 s | 1.12× |
| Matrix multiplication, naive, 256×256 | 14.7–15.5 ms | 12.5–12.8 ms | 1.21× |
| Matrix multiplication, naive, 1024×1024 | 2.40–2.50 s | 2.45–2.50 s | a tie (the ranges overlap) |
| Matrix multiplication, reordered, 256×256 | 9.2–9.7 ms | 2.57–2.65 ms | 3.76× |

Rattle kept its run-time index and overflow checks on, as Rust did. On the four rows with plain scalar inner loops, it takes between the same time as Rust and 1.21× as long, on this runner. The reordered loop is one that the C and Rust compilers auto-vectorize, and there Rattle takes 3.76× as long. My guess is that today's research-preview compiler doesn't auto-vectorize it yet, but I haven't inspected its machine code. If that's right, it's a limit of today's compiler, not of the language. Optimized and multithreaded Rattle ports are next.

**Best of each language at matrix multiplication, 256×256** (billions of multiply-adds per second):

| Language | Naive, 1 core | Reordered, 1 core | Optimized, 1 core | Optimized, 4 vCPUs |
|---|--:|--:|--:|--:|
| C | 1.51 | 20.3 | 44.6 | 59.3 |
| Rust | 1.33 | 6.5 | 44.7 | 59.1 |
| Java | 1.02 | 2.3 | 35.9 | 48.9 |
| NumPy | 1.35 (`A @ B`, int32) | | 14.2 | 20.1 |
| Python | 0.011 | 0.012 | 0.032 | 0.073 |
| Rattle | 1.11 | 1.7 | | |

Rust's reordered loop pays for its bounds checks: 2.9× with `-C target-cpu=native` and 1.1× in a default build. (The checked loop is still vectorized, so the checks don't simply block SIMD; I haven't traced the cause.)

The full tables, every configuration and the raw timings are in that run's `all-results` artifact. [`matmul/SPEC.md`](matmul/SPEC.md) and [`levenshtein/SPEC.md`](levenshtein/SPEC.md) give the rules: the same inputs from the same generator in every language, a warm-up of at least a second, and an "optimized" version per language that may use anything in its standard toolchain.

## Rattle compiler, prebuilt

Anthropic publishes no compiler binary. [This repository's release](https://github.com/CS21B043/rattle-bench/releases/tag/rattle-3237c1496) has one for x86-64 Linux, built from commit `3237c1496` by the **Build Rattle** workflow in one free GitHub-hosted run (3 h 59 min on 4 vCPUs and 15 GiB). The bootstrap's last two stages matched byte for byte.

**It is reproducible.** It is byte-identical to the compiler in [Decryptu/rattle-prebuilt](https://github.com/Decryptu/rattle-prebuilt/releases/tag/build-3237c1496), an independent build of the same commit published earlier by Decryptu:

```
f33002fbf311d44a0c1d4df229dbcbed5bdb06e401a992fb12f615fdc35747e0  rattle
```

If you bootstrap commit `3237c1496` yourself, `sha256sum rattle/build/rattle` should print that hash. It is unofficial and unsigned, so check the hash, or build it yourself as below.

## Repeat it

- **Benchmarks:** fork this repository and run **Benchmark all** from the Actions tab. It downloads the compiler from your latest **Build Rattle** run, or skips Rattle if you set its input to `none`. Locally, `matmul/run.sh` and `levenshtein/run.sh` run the other languages.
- **Compiler:** on x86-64 Linux with AVX2, run `scripts/build-rattle.sh`. Without such a machine, run the **Build Rattle** workflow. It chains up to six runs on free runners, each going on from the last, though one was enough. The script pins the upstream commit, runs upstream's own bootstrap steps, and packages the compiler with upstream's license and notice files.
- **Visuals:** `visuals/` holds the chart above and an animated Levenshtein race. Both are drawn from a run's results, and every caption is computed from the numbers.

## License

Apache-2.0. Rattle itself is Copyright 2026 Anthropic PBC, under Apache-2.0.
