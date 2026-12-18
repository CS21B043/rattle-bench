"""Turns RESULT lines into Markdown tables, and checks that every checksum for an N agrees.

    python3 summarize.py [--unit GMAC/s] results/raw.txt

A configuration's time is the median over its processes of each process's fastest run. The rate
is in billions of units of work per second: a RESULT line's `work` field if it has one (such as
the dynamic-programming cells of a Levenshtein run), and N^3 otherwise (the multiply-adds of a
matrix multiplication). The summary starts with the fastest configuration of each language on one
thread and on every core, then lists every configuration. With --json, it prints the same data as
JSON for charts.
"""

import argparse
import json
import statistics
from collections import defaultdict

NAMES = {"c": "C", "rust": "Rust", "java": "Java", "python": "Python", "numpy": "NumPy", "rattle": "Rattle"}


def parse(path):
    rows = []
    with open(path) as f:
        for line in f:
            if line.startswith("RESULT "):
                rows.append(dict(field.split("=", 1) for field in line.split()[1:]))
    return rows


def language(label):
    """c-gcc-native -> C, rust-native -> Rust, rattle-rust-dialect -> Rattle, and so on."""
    head = label.split("-")[0]
    return NAMES.get(head, head)


def entries_of(rows):
    checksums = defaultdict(set)
    groups = defaultdict(list)
    work = {}
    for r in rows:
        n = int(r["n"])
        checksums[n].add(int(r["checksum"]))
        groups[(n, r["lang"], r["variant"], int(r.get("threads", 1)))].append(float(r["min_ms"]))
        work[n] = int(r.get("work", n ** 3))
    entries = [
        {"n": n, "language": language(lang), "lang": lang, "variant": variant, "threads": threads,
         "ms": statistics.median(times), "procs": len(times), "rate": work[n] / (statistics.median(times) * 1e6)}
        for (n, lang, variant, threads), times in groups.items()
    ]
    return entries, checksums


def best_of_each(entries, n, multi):
    best = {}
    for e in entries:
        if e["n"] == n and (e["threads"] > 1) == multi:
            if e["language"] not in best or e["ms"] < best[e["language"]]["ms"]:
                best[e["language"]] = e
    return sorted(best.values(), key=lambda e: e["ms"])


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("raw")
    parser.add_argument("--unit", default="G/s")
    parser.add_argument("--json", action="store_true")
    args = parser.parse_args()
    rows = parse(args.raw)
    if not rows:
        raise SystemExit("no RESULT lines")
    entries, checksums = entries_of(rows)
    bad = {n: sums for n, sums in checksums.items() if len(sums) != 1}
    sizes = sorted({e["n"] for e in entries})

    if args.json:
        print(json.dumps({"unit": args.unit, "entries": entries,
                          "mismatches": {str(n): sorted(s) for n, s in bad.items()}}, indent=1))
        raise SystemExit(1 if bad else 0)

    for n, sums in sorted(bad.items()):
        print(f"**Checksum mismatch for N={n}: {sorted(sums)}**\n")

    print("## Best of each language\n")
    for n in sizes:
        for title, multi in (("one thread", False), ("every core", True)):
            ranked = best_of_each(entries, n, multi)
            if not ranked:
                continue
            fastest = ranked[0]["ms"]
            print(f"### N = {n}, {title}\n")
            print(f"| # | Language | Configuration | Threads | Time (ms) | {args.unit} | vs fastest |")
            print("|--:|---|---|--:|--:|--:|--:|")
            for i, e in enumerate(ranked, 1):
                print(f"| {i} | {e['language']} | {e['lang']} {e['variant']} | {e['threads']} | "
                      f"{e['ms']:,.2f} | {e['rate']:.2f} | {e['ms'] / fastest:.2f}× |")
            print()

    print("## Every configuration\n")
    for n in sizes:
        here = sorted((e for e in entries if e["n"] == n), key=lambda e: e["ms"])
        status = "agrees" if n not in bad else "MISMATCH"
        print(f"### N = {n} (checksum {status}: {min(checksums[n])})\n")
        print(f"| Language | Variant | Threads | Time (ms) | {args.unit} | Processes |")
        print("|---|---|--:|--:|--:|--:|")
        for e in here:
            print(f"| {e['lang']} | {e['variant']} | {e['threads']} | {e['ms']:,.2f} | {e['rate']:.2f} | {e['procs']} |")
        print()
    if bad:
        raise SystemExit(1)


if __name__ == "__main__":
    main()
