# rattle-bench

Independent, reproducible benchmarks of [Rattle](https://github.com/anthropics/rattle), Anthropic's verified, Rust-like systems language, against C, Rust, Java and Python on classic CS kernels.

> **Unofficial.** This project is not affiliated with, sponsored by or endorsed by Anthropic. Rattle is a research preview; see its README for what it does and does not guarantee.

## Status

Work in progress. **No results have been published yet.** Every number that appears here will come from a run that anyone can repeat, with the hardware, versions and scripts recorded next to it.

1. Build the Rattle compiler from source at a pinned commit: [`scripts/build-rattle.sh`](scripts/build-rattle.sh).
2. Port the kernels (matrix multiplication first) to Rattle: an unproved Rust-dialect version, a version with proven bounds and no run-time checks, and a version with a functional-correctness proof.
3. Run every language on the same machine, many times, and report medians.

## Building Rattle yourself

On x86-64 Linux with AVX2 and 32 GiB of memory:

```sh
scripts/build-rattle.sh
```

Without such a machine, fork this repository and run the **Build Rattle** workflow from the Actions tab. It splits the bootstrap over up to six chained runs on free GitHub-hosted runners (4 cores, 16 GiB, 6 hours each), and each run goes on from the last.

The script pins the upstream commit, runs the stages of upstream's `bootstrap.sh` with upstream's own steps (the last two stages must match byte for byte), and writes the compiler, upstream's `LICENSE` and `NOTICE`, a `BUILD-INFO.txt` and checksums to `dist/`.

## License

Apache-2.0. Rattle itself is Copyright 2026 Anthropic PBC, under Apache-2.0.
