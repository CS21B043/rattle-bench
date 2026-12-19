"""Builds the data for the matmul "four levels" chart from a benchmark run.

    python3 visuals/build_levels_data.py matmul/results [N] > visuals/levels-data.js

For each language it takes the best configuration at each level: 1 naive, 2 reordered (both
with the language's ordinary indexing), 3 optimized on one thread, 4 optimized on every core.
NumPy's level 1 is its plain `A @ B` on int32, and it has no level 2.
"""

import json
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "common"))
from summarize import entries_of, parse  # noqa: E402

ORDER = ["C", "Rust", "Java", "Python", "Rattle", "NumPy"]  # the order of the palette slots


def best(entries, n, language, variants, multi):
    pick = [e for e in entries if e["n"] == n and e["language"] == language and e["variant"] in variants
            and (e["threads"] > 1) == multi and "overflow-checks" not in e["lang"]]
    if not pick:
        return None
    e = min(pick, key=lambda e: e["ms"])
    return {"label": e["lang"], "variant": e["variant"], "threads": e["threads"], "ms": e["ms"], "rate": e["rate"]}


def cpu_name(raw):
    """'INTEL(R) XEON(R) PLATINUM 8573C' -> 'Intel Xeon Platinum 8573C'; 'AMD EPYC 9V74 80-Core Processor' -> 'AMD EPYC 9V74'."""
    import re
    name = re.sub(r"\((R|TM)\)|\bCPU\b|\d+-Core Processor|Processor", "", raw)
    words = [w.capitalize() if w.isupper() and w.isalpha() and w not in ("AMD", "EPYC", "CPU") else w for w in name.split()]
    return " ".join(words)


def main():
    folder = sys.argv[1]
    entries, checksums = entries_of(parse(os.path.join(folder, "raw.txt")))
    n = int(sys.argv[2]) if len(sys.argv) > 2 else 256
    machine = {}
    with open(os.path.join(folder, "machine.txt")) as f:
        for line in f:
            key, _, value = line.partition(":")
            machine[key.strip()] = value.strip()

    languages = []
    for lang in ORDER:
        levels = [
            best(entries, n, lang, {"naive", "matmul"}, False),
            best(entries, n, lang, {"reordered"}, False),
            best(entries, n, lang, {"optimized"}, False),
            best(entries, n, lang, {"optimized"}, True),
        ]
        languages.append({"language": lang, "levels": levels, "pending": not any(levels)})

    # What Rust's bounds checks cost: the same reordered loop with and without them.
    checked = best(entries, n, "Rust", {"reordered"}, False)
    unchecked = best(entries, n, "Rust", {"reordered-unchecked"}, False)
    bounds = None
    if checked and unchecked:
        # Compare within each build (the same rustc flags), and keep every build's figure.
        costs = []
        for label in {e["lang"] for e in entries if e["language"] == "Rust"}:
            c = [e for e in entries if e["n"] == n and e["lang"] == label and e["threads"] == 1]
            r = next((e["ms"] for e in c if e["variant"] == "reordered"), None)
            u = next((e["ms"] for e in c if e["variant"] == "reordered-unchecked"), None)
            if r and u:
                costs.append({"label": label, "checked_ms": r, "unchecked_ms": u, "factor": r / u})
        bounds = sorted(costs, key=lambda x: x["factor"]) or None

    # What Rattle's overflow checks cost: its reordered loop with and without them, against Rust's.
    r_checked = best(entries, n, "Rattle", {"reordered"}, False)
    r_wrapping = best(entries, n, "Rattle", {"reordered-wrapping"}, False)
    overflow = None
    if r_checked and r_wrapping and checked:
        overflow = {"checked_ms": r_checked["ms"], "wrapping_ms": r_wrapping["ms"], "rust_ms": checked["ms"]}

    data = {"n": n, "checksum": min(checksums[n]), "cpu": cpu_name(machine.get("cpu", "unknown CPU")),
            "cores": max(e["threads"] for e in entries), "languages": languages, "bounds": bounds,
            "overflow": overflow}
    print("window.LEVELS_DATA = " + json.dumps(data, indent=1) + ";")


if __name__ == "__main__":
    main()
