"""Turns RESULT lines into Markdown tables, and checks that every checksum for an N agrees.

    python3 summarize.py results/raw.txt

A configuration's time is the median over its processes of each process's fastest run. The rate
is in billions of multiply-adds per second (N^3 per run). The summary starts with the fastest
configuration of each language on one thread and on every core, then lists every configuration.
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


def language(label):
    """c-gcc-native -> C, rust-native -> Rust, rattle-rust-dialect -> Rattle, and so on."""
    names = {"c": "C", "rust": "Rust", "java": "Java", "python": "Python", "numpy": "NumPy", "rattle": "Rattle"}
    head = label.split("-")[0]
    return names.get(head, head)


def main():
    rows = parse(sys.argv[1])
    if not rows:
        sys.exit("no RESULT lines")

    checksums = defaultdict(set)
    groups = defaultdict(list)
    for r in rows:
        n = int(r["n"])
        checksums[n].add(int(r["checksum"]))
        groups[(n, r["lang"], r["variant"], int(r.get("threads", 1)))].append(float(r["min_ms"]))

    bad = {n: sums for n, sums in checksums.items() if len(sums) != 1}
    for n, sums in sorted(bad.items()):
        print(f"**Checksum mismatch for N={n}: {sorted(sums)}**\n")

    entries = [
        {"n": n, "lang": lang, "variant": variant, "threads": threads,
         "ms": statistics.median(times), "procs": len(times)}
        for (n, lang, variant, threads), times in groups.items()
    ]
    sizes = sorted({e["n"] for e in entries})

    print("## Best of each language\n")
    for n in sizes:
        for title, pick in (("one thread", lambda e: e["threads"] == 1), ("every core", lambda e: e["threads"] > 1)):
            best = {}
            for e in entries:
                if e["n"] == n and pick(e):
                    key = language(e["lang"])
                    if key not in best or e["ms"] < best[key]["ms"]:
                        best[key] = e
            if not best:
                continue
            ranked = sorted(best.values(), key=lambda e: e["ms"])
            fastest = ranked[0]["ms"]
            print(f"### N = {n}, {title}\n")
            print("| # | Language | Configuration | Threads | Time (ms) | GMAC/s | vs fastest |")
            print("|--:|---|---|--:|--:|--:|--:|")
            for i, e in enumerate(ranked, 1):
                print(f"| {i} | {language(e['lang'])} | {e['lang']} {e['variant']} | {e['threads']} | "
                      f"{e['ms']:,.2f} | {n ** 3 / (e['ms'] * 1e6):.2f} | {e['ms'] / fastest:.2f}× |")
            print()

    print("## Every configuration\n")
    for n in sizes:
        here = sorted((e for e in entries if e["n"] == n), key=lambda e: e["ms"])
        status = "agrees" if n not in bad else "MISMATCH"
        print(f"### N = {n} (checksum {status}: {min(checksums[n])})\n")
        print("| Language | Variant | Threads | Time (ms) | GMAC/s | Processes |")
        print("|---|---|--:|--:|--:|--:|")
        for e in here:
            print(f"| {e['lang']} | {e['variant']} | {e['threads']} | {e['ms']:,.2f} | "
                  f"{n ** 3 / (e['ms'] * 1e6):.2f} | {e['procs']} |")
        print()
    if bad:
        sys.exit(1)


if __name__ == "__main__":
    main()
