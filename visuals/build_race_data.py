"""Builds the data for the Levenshtein race animation from a benchmark run.

    python3 visuals/build_race_data.py levenshtein/results [N] > visuals/race-data.js

It reads raw.txt and machine.txt from the results folder, and picks, for each language, its best
configuration in each act of the race. Every number in the animation comes from this file.
"""

import json
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "common"))
from summarize import entries_of, parse  # noqa: E402

ORDER = ["C", "Rust", "Java", "Python", "Rattle"]  # lane order, and the order of the palette slots


def best(entries, n, language, variant, multi):
    pick = [e for e in entries if e["n"] == n and e["language"] == language and e["variant"] == variant
            and (e["threads"] > 1) == multi]
    return min(pick, key=lambda e: e["ms"]) if pick else None


def lane(e, language, detail):
    if e is None:
        return {"language": language, "pending": True, "detail": detail}
    return {"language": language, "label": e["lang"], "detail": detail, "ms": e["ms"], "threads": e["threads"]}


def with_after(lanes, language, extra):
    """The lanes, with `extra` right after the lane of `language`."""
    out = []
    for item in lanes:
        out.append(item)
        if item["language"] == language:
            out.append(extra)
    return out if extra in out else out + [extra]


def cpu_name(raw):
    """'INTEL(R) XEON(R) PLATINUM 8573C' -> 'Intel Xeon Platinum 8573C'; 'AMD EPYC 9V74 80-Core Processor' -> 'AMD EPYC 9V74'."""
    import re
    name = re.sub(r"\((R|TM)\)|\bCPU\b|\d+-Core Processor|Processor", "", raw)
    words = [w.capitalize() if w.isupper() and w.isalpha() and w not in ("AMD", "EPYC", "CPU") else w for w in name.split()]
    return " ".join(words)


def main():
    folder = sys.argv[1]
    rows = parse(os.path.join(folder, "raw.txt"))
    entries, checksums = entries_of(rows)
    sizes = sorted({e["n"] for e in entries if e["language"] == "Python" and e["variant"] == "tworow"})
    n = int(sys.argv[2]) if len(sys.argv) > 2 else sizes[-1]
    machine = {}
    with open(os.path.join(folder, "machine.txt")) as f:
        for line in f:
            key, _, value = line.partition(":")
            machine[key.strip()] = value.strip()
    present = [lang for lang in ORDER if any(e["language"] == lang for e in entries)]
    langs = [lang for lang in ORDER if lang in present or lang == "Rattle"]
    cores = max(e["threads"] for e in entries)
    unit = "cores" if machine.get("cpu", "").startswith("Apple") else "vCPUs"  # cloud runners share cores

    textbook = [lane(best(entries, n, lang, "tworow", False), lang, "two-row DP · 1 core") for lang in langs]
    smart_python = lane(best(entries, n, "Python", "optimized", True), "Python",
                        f"bit-parallel · {cores} {unit}")
    all_out = [lane(best(entries, n, lang, "optimized", True), lang, f"bit-parallel · {cores} {unit}")
               for lang in langs]

    count = n
    data = {
        "n": n,
        "pairs": count * (count - 1) // 2,
        "checksum": min(checksums[n]),
        "cpu": cpu_name(machine.get("cpu", "unknown CPU")),
        "cores": cores,
        "acts": [
            {"title": "The classic race", "subtitle": "Textbook algorithm (two-row dynamic programming), one core",
             "lanes": textbook},
            {"title": "Now give Python a better algorithm", "subtitle": "Same lanes, same speed scale",
             "lanes": with_after(textbook, "Python", dict(smart_python, highlight=True))},
            {"title": "Everyone goes all out", "subtitle": f"Bit-parallel algorithm (Myers), all {cores} {unit}",
             "lanes": all_out},
        ],
    }
    print("window.RACE_DATA = " + json.dumps(data, indent=1) + ";")


if __name__ == "__main__":
    main()
