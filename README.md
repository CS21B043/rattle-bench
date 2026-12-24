# rattle-bench

[![Release downloads](https://img.shields.io/github/downloads/CS21B043/rattle-bench/rattle-3237c1496/total?label=release%20downloads)](https://github.com/CS21B043/rattle-bench/releases/tag/rattle-3237c1496)

Independent, reproducible benchmarks of [Rattle](https://github.com/anthropics/rattle), Anthropic's verified, Rust-like systems language, against C, Rust, Java and Python on classic CS kernels. Every number below comes from one GitHub Actions run that anyone can repeat.

> **Unofficial, personal project.** It is not affiliated with, sponsored by or endorsed by Anthropic. Rattle is a research preview that Anthropic does not maintain; see its README for what it does and does not guarantee.

![Matrix multiplication: what each level of effort buys](docs/matmul-levels.png)

Write-up: [I benchmarked Anthropic's new verified language against C, Rust and Java, for $0](https://dhananjayan.com/blog/rattle-benchmarks).

## Results

From [one run](https://github.com/CS21B043/rattle-bench/actions/runs/50468399622) of the **Benchmark all** workflow on a GitHub-hosted runner: Intel Xeon Platinum 8573C, 4 vCPUs, 15.6 GiB, Ubuntu 24.04. gcc 13.3, clang 18.1, rustc 1.100.1, OpenJDK 21, Python 3.12 with NumPy 2.5, and Rattle at commit `3237c1496`. Every language gave the same checksum at every size. The run's artifact also holds every compiled program and its disassembly.

The Rattle programs are written in its Rust dialect. Upstream's `rattle_binary` rule proved them memory safe and compiled them at `-O3`. Like Rust, the dialect checks indices at run time. Unlike Rust's release builds, it also checks every addition, subtraction and multiplication for overflow.

**Rattle and Rust.** Each cell is the median of the best time in each of three processes, with their range. Rust is its faster build (default or `-C target-cpu=native`).

| Kernel | Rattle | Rust | Rattle's time vs Rust's |
|---|--:|--:|--:|
| Matrix multiplication, optimized, 1024×1024, 1 core | 49.3 ms (48.6–49.4) | 47.0 ms (46.6–47.5) | 1.05× |
| Matrix multiplication, optimized, 2048×2048, 4 vCPUs | 187 ms (186–192) | 185 ms (184–186) | 1.01× |
| Levenshtein, bit-parallel (Myers), 200 strings (19,900 pairs), 1 core | 72.8 ms (72.8–72.8) | 62.8 ms (62.6–62.9) | 1.16× |
| Levenshtein, bit-parallel, 1,000 strings (499,500 pairs), 4 vCPUs | 781 ms (778–782) | 647 ms (646–650) | 1.21× |
| Levenshtein, textbook naive, 200 strings, 1 core | 5.28 s (5.25–5.28) | 4.95 s (4.95–4.96) | 1.07× |
| Levenshtein, textbook two-row, 200 strings, 1 core | 4.68 s (4.68–4.70) | 2.02 s (2.02–2.02) | 2.32× |
| Matrix multiplication, naive, 256×256, 1 core | 17.5 ms (17.5–17.5) | 13.9 ms (13.9–14.0) | 1.25× |
| Matrix multiplication, reordered, 256×256, 1 core | 19.4 ms (19.4–19.5) | 2.32 ms (2.32–2.36) | 8.4× |

The optimized matrix multiplication is safe Rattle with no `unsafe`: a packed 4×16 micro-kernel on `Simd<i32, 8>`, with rows split over threads by `thread::join`. At every size from 256 to 2048, on one core or four, it runs within 1–6% of Rust's hand-written AVX2 intrinsics.

**Overflow checks explain the reordered loop.** Rattle's `-wrapping` variants are the same code with every addition and multiplication wrapping, as in Rust's release builds; the Rust build with `-C overflow-checks=on` goes the other way. One core:

| Kernel | Rattle | Rattle, wrapping | Rust (default) | Rust, overflow checks on |
|---|--:|--:|--:|--:|
| Matrix multiplication, reordered, 256×256 | 19.4 ms | 1.75 ms | 2.88 ms | 13.3 ms |
| Matrix multiplication, reordered, 1024×1024 | 1,233 ms | 127 ms | 205 ms | 826 ms |
| Levenshtein, textbook two-row, 200 strings | 4.68 s | 2.70 s | 2.03 s | 2.37 s |
| Levenshtein, textbook naive, 200 strings | 5.28 s | 3.30 s | 4.95 s | 4.91 s |

The disassembly shows why. With its checks, Rattle's reordered loop is scalar: each element is a multiply, an overflow branch (`jo`), an add and another `jo`. With wrapping arithmetic the same loop compiles to AVX2 (`vpmulld`, eight lanes, unrolled four times), which is why it beats Rust's default build, whose baseline target only has SSE2. Rust with overflow checks compiles that loop to the same scalar pattern as Rattle's. In plain Rattle, as opposed to its Rust dialect, overflow is a proof obligation rather than a run-time check, according to [upstream's guide](https://github.com/anthropics/rattle/blob/main/rattle/docs/GUIDE.md); these benchmarks don't measure that.

**Rattle's scalar code varied by CPU.** The same Levenshtein program, from the same source and compiler, took 1.12× Rust's time for the two-row version on an AMD EPYC 9V74 runner ([run 50460037378](https://github.com/CS21B043/rattle-bench/actions/runs/50460037378)) and 2.32× on this Intel runner; Rust's own times were steady. The checked reordered loop also changed with code layout: in an earlier build of a smaller program, its index checks sat outside the inner loop and it ran in about half the time.

**Best of each language at matrix multiplication, 256×256** (billions of multiply-adds per second):

| Language | Naive, 1 core | Reordered, 1 core | Optimized, 1 core | Optimized, 4 vCPUs |
|---|--:|--:|--:|--:|
| C | 1.13 | 13.6 | 25.5 | 41.3 |
| Rust | 1.20 | 7.2 | 25.3 | 40.8 |
| Rattle | 0.96 | 0.87 | 24.0 | 39.5 |
| Java | 1.04 | 2.5 | 18.2 | 33.5 |
| NumPy | 1.14 (`A @ B`, int32) | | 21.1 | 23.9 |
| Python | 0.013 | 0.015 | 0.033 | 0.072 |

Rust's reordered loop pays for its bounds checks: 1.7× with `-C target-cpu=native`, and nothing measurable in a default build.

The full tables, every configuration and the raw timings are in that run's `all-results` artifact. [`matmul/SPEC.md`](matmul/SPEC.md) and [`levenshtein/SPEC.md`](levenshtein/SPEC.md) give the rules: the same inputs from the same generator in every language, a warm-up of at least a second, and an "optimized" version per language that may use anything in its standard toolchain.

## Rattle compiler, prebuilt

Anthropic publishes no compiler binary. [This repository's release](https://github.com/CS21B043/rattle-bench/releases/tag/rattle-3237c1496) has one for x86-64 Linux, built from commit `3237c1496` by the **Build Rattle** workflow in one free GitHub-hosted run (3 h 59 min on 4 vCPUs and 15 GiB). The bootstrap's last two stages matched byte for byte.

**It is reproducible.** It is byte-identical to the compiler in [Decryptu/rattle-prebuilt](https://github.com/Decryptu/rattle-prebuilt/releases/tag/build-3237c1496), an independent build of the same commit published earlier by Decryptu, and to the compilers from at least six more independent bootstraps on other machines, listed in [setup-rattle's README](https://github.com/CS21B043/setup-rattle#readme), several of them in [anthropics/rattle#13](https://github.com/anthropics/rattle/issues/13):

```
f33002fbf311d44a0c1d4df229dbcbed5bdb06e401a992fb12f615fdc35747e0  rattle
```

If you bootstrap commit `3237c1496` yourself, `sha256sum rattle/build/rattle` should print that hash. It is unofficial and unsigned, so check the hash, or build it yourself as below.

**Used by:** at least 13 public projects install this compiler, directly or through setup-rattle ([see them](https://github.com/search?q=%28%22CS21B043%2Frattle-bench%2Freleases%2Fdownload%22+OR+%22CS21B043%2Fsetup-rattle%40%22%29+-user%3ACS21B043&type=code)).

## Use it in CI

[setup-rattle](https://github.com/CS21B043/setup-rattle) is a GitHub Action that installs this compiler after checking its hash, fetches upstream's sources at the same commit, and caches the standard library's proofs, so a workflow can prove and build Rattle programs with upstream's Bazel rules.

## Repeat it

- **Benchmarks:** fork this repository and run **Benchmark all** from the Actions tab. It downloads the compiler from your latest **Build Rattle** run or, in a fork that has none, from this repository's release, checked against its pinned hash. Set its input to `none` to skip Rattle. Locally, `matmul/run.sh` and `levenshtein/run.sh` run the other languages.
- **Another Rattle compiler,** such as a fork's release: run **Benchmark all** with `compiler_url` (an archive holding a file named `rattle`, or the binary), its `compiler_sha256`, and the sources it was built from, `rattle_source` and `rattle_ref` (a commit or tag). The Rattle programs are then proved and built with that compiler and the Bazel rules from those sources, so they must keep upstream's layout. The run's summary names the compiler and the source commit.
- **Compiler:** on x86-64 Linux with AVX2, run `scripts/build-rattle.sh`. Without such a machine, run the **Build Rattle** workflow. It chains up to six runs on free runners, each going on from the last, though one was enough. The script pins the upstream commit, runs upstream's own bootstrap steps, and packages the compiler with upstream's license and notice files.
- **Visuals:** `visuals/` holds the chart above and an animated Levenshtein race. Both are drawn from a run's results, and every caption is computed from the numbers.


## Contributing

Results from another machine, faster or more idiomatic versions, new languages and corrections are all welcome. [CONTRIBUTING.md](CONTRIBUTING.md) says how; the most useful is a run of **Benchmark all** on your fork, posted as a [results issue](../../issues/new?template=results.yml).

## License

Apache-2.0. Rattle itself is Copyright 2026 Anthropic PBC, under Apache-2.0.
