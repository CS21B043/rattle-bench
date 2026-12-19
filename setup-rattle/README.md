# setup-rattle (unofficial)

A GitHub Action that installs [Rattle](https://github.com/anthropics/rattle)'s compiler on an x86-64 Linux runner, so a workflow can prove and build Rattle programs with upstream's own Bazel rules. Upstream publishes no binaries, and bootstrapping the compiler takes hours; this skips that step.

Personal project. Not affiliated with Anthropic. Rattle is a research preview.

```yaml
jobs:
  build:
    runs-on: ubuntu-24.04
    steps:
      - uses: actions/checkout@v4
      - uses: CS21B043/rattle-bench/setup-rattle@COMMIT  # pin a full commit of this repository
      - run: bazel build --override_module=rattle="$RATTLE_WORKSPACE" //:program
```

Your repository needs a `MODULE.bazel` with `bazel_dep(name = "rattle")`, a `.bazelversion` with `9.3.1`, and a `BUILD.bazel` that uses `rattle_binary` from `@rattle//bazel:rules.bzl`. [`example/`](example) has all three, and [the test workflow](../.github/workflows/test-setup-rattle.yml) proves, builds and runs it.

## What it does

1. Downloads the compiler for the requested upstream commit from [this repository's release](https://github.com/CS21B043/rattle-bench/releases/tag/rattle-3237c1496), and stops unless the archive and the compiler match SHA-256 hashes written in [`action.yml`](action.yml).
2. Fetches upstream's sources at the same commit, and puts the compiler where upstream's Bazel rules expect it (`rattle/build/rattle`).
3. Adds swap, since proving the standard library can need more memory than a 16 GiB runner has.
4. Keeps Bazel's results between runs, so the standard library's proofs (about 10 minutes) are checked once rather than every run.

It sets `RATTLE_WORKSPACE` (upstream's Bazel module) and `RATTLE_COMMIT`, and puts `rattle` on the `PATH`.

| Input | Default | |
|---|---|---|
| `commit` | `3237c1496` | The upstream commit. Only the commits listed in `action.yml` are supported. |
| `sources` | `true` | Fetch upstream's sources too. |
| `cache-proofs` | `true` | Keep Bazel's results between runs. |
| `swap-gb` | `16` | Swap to add, in GiB. `0` adds none. |

## What you are trusting

The compiler is part of what a Rattle proof trusts, and upstream recommends building it yourself. This action trusts a binary instead, so here is what backs it:

- It was bootstrapped from the unchanged upstream sources by a [public workflow run](https://github.com/CS21B043/rattle-bench/actions/runs/50370021049), whose log you can read.
- Its SHA-256, `f33002fbf311d44a0c1d4df229dbcbed5bdb06e401a992fb12f615fdc35747e0`, is the one that independent bootstraps of the same commit reported in [anthropics/rattle#13](https://github.com/anthropics/rattle/issues/13).
- The action checks that hash itself, so a changed release asset fails the step rather than running.

If that isn't enough for your use, bootstrap the compiler yourself with [`scripts/build-rattle.sh`](../scripts/build-rattle.sh) and compare its hash.

## License

The action is MIT licensed, like the rest of this repository. Rattle is Apache-2.0, and the release includes its license and notices.
