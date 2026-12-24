# Contributing

Contributions are welcome: results, code and corrections. This is a personal project, not affiliated with Anthropic, and upstream Rattle itself doesn't accept contributions; this repository does.

## Most useful: results from another machine

Rattle's speed varied with the CPU (see the README), so every new machine teaches something.

- **On GitHub's free runners:** fork the repository, open the Actions tab, and run **Benchmark all**. It downloads the compiler, proves and builds the Rattle programs, and runs every language, in about two and a half hours.
- **Another Rattle compiler:** the same workflow takes a compiler's download link and SHA-256, with the sources it was built from (see the README's *Repeat it*). Say in your report which compiler it was.
- **On your own x86-64 Linux machine:** see "Repeat it" in the README. Rattle needs x86-64 with AVX2.

Then [open a results issue](../../issues/new?template=results.yml) with a link to the run or the raw `RESULT` lines and the machine's details. A mismatched checksum or compiler hash is as useful as a match.

## Code

- **A faster or more idiomatic version** in any language, Rattle included. A plain-Rattle version that proves its indices and arithmetic safe, instead of checking them at run time, would be especially interesting.
- **A new language.** Follow [`matmul/SPEC.md`](matmul/SPEC.md) or [`levenshtein/SPEC.md`](levenshtein/SPEC.md), and add it to that benchmark's `run.sh`.

Every program must follow its SPEC: the same input generator, the same variants, and exactly one `RESULT` line with a checksum that matches the other languages'. In your pull request, give a run of **Benchmark all** (or **Check Rattle ports**) on your fork that shows it builds and agrees.

## Corrections

If a number, a claim or an explanation here is wrong, open an issue with what you found and how. Corrections are as welcome as code.

## Ground rules

- Published numbers come only from runs whose logs are public.
- Say what was measured and on what hardware; don't generalize from one machine.
- By contributing, you agree that your contribution is licensed under the repository's [Apache-2.0 license](LICENSE).
