"""Turns RESULT lines into a Markdown table, and checks that every checksum for an N agrees.

    python3 summarize.py results/raw.txt

For each language, variant and N, the table reports the median over processes of each
process's fastest run, and the rate in billions of multiply-adds per second (N^3 per run).
"""

import statistics
import sys
from collections import defaultdict


def parse(path):
    rows = []
    with open(path) as f:
        for line in f:
            if line.startswith("RESULT "):
                rows.append(dict(field.split("=", 1) for field in line.split()[1:]))
    return rows


def main():
    rows = parse(sys.argv[1])
    if not rows:
        sys.exit("no RESULT lines")

    checksums = defaultdict(set)
    groups = defaultdict(list)
    for r in rows:
        n = int(r["n"])
        checksums[n].add(int(r["checksum"]))
        groups[(n, r["lang"], r["variant"])].append(float(r["min_ms"]))

    bad = {n: sums for n, sums in checksums.items() if len(sums) != 1}
    for n, sums in sorted(bad.items()):
        print(f"**Checksum mismatch for N={n}: {sorted(sums)}**\n")

    for n in sorted({key[0] for key in groups}):
        entries = [(lang, variant, statistics.median(times), len(times))
                   for (m, lang, variant), times in groups.items() if m == n]
        entries.sort(key=lambda e: e[2])
        langs = {e[0] for e in entries}
        base_lang = "c-gcc" if "c-gcc" in langs else "c-clang"
        baseline = {variant: ms for lang, variant, ms, _ in entries if lang == base_lang}
        status = "agrees" if n not in bad else "MISMATCH"
        print(f"### N = {n} (checksum {status}: {min(checksums[n])})\n")
        print(f"| Language | Variant | Time (ms) | GMAC/s | vs {base_lang} -O3 | Processes |")
        print("|---|---|--:|--:|--:|--:|")
        for lang, variant, ms, procs in entries:
            rate = n ** 3 / (ms * 1e6)
            base_variant = variant.replace("-unchecked", "")
            ratio = f"{ms / baseline[base_variant]:.2f}×" if base_variant in baseline else "–"
            print(f"| {lang} | {variant} | {ms:,.2f} | {rate:.2f} | {ratio} | {procs} |")
        print()
    if bad:
        sys.exit(1)


if __name__ == "__main__":
    main()
