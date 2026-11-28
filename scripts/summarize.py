#!/usr/bin/env python3
"""Turn benchmark logs into a Markdown comparison table.

Input lines come from two places:

  === scenario=<name> impl=<impl>            (run.sh header)
  mode=<m> states=<n> alpha=<k> ...          (gen_dfa output)
  impl=<impl> scenario=<method> states_in=<n> [run=<i>] states_out=<m> ...

The fastest run per (scenario, impl) is used for time, the max peak for memory.
"""
import re
import sys

HEADER = re.compile(r"=== .*?([A-Za-z0-9_.-]+)\.bin")
HEADER2 = re.compile(r"=== scenario=(\S+) impl=(\S+)")
GEN = re.compile(r"mode=(\S+) states=(\d+) alpha=(\d+)")
IMPL = re.compile(
    r"impl=(\S+) scenario=(\S+) states_in=(\d+) (?:run=(\d+) )?"
    r"states_out=(-?\d+) wall_ms=([\d.]+) cpu_ms=([\d.]+) "
    r"heap_before_bytes=(\d+) heap_after_bytes=(\d+) "
    r"peak_heap_bytes=(-?\d+) peak_extra_bytes=(-?\d+) rss_peak_extra_kb=(\d+)")

def human(n):
    if n < 0:
        return "n/a"
    for unit in ("B", "KiB", "MiB", "GiB"):
        if n < 1024 or unit == "GiB":
            return f"{n:.1f} {unit}" if unit != "B" else f"{n} B"
        n /= 1024

def main(paths):
    rows = {}
    order = []
    header_scen = None
    gen = None
    for path in paths:
        for line in open(path, encoding="utf-8", errors="replace"):
            h = HEADER.search(line) or HEADER2.search(line)
            if h:
                header_scen = h.group(1)
                gen = None
                continue
            g = GEN.search(line)
            if g:
                gen = f"{g.group(1)}-{g.group(2)}-a{g.group(3)}"
                header_scen = None
                continue
            m = IMPL.search(line)
            if not m:
                continue
            impl = m.group(1)
            scen = header_scen or gen or f"{m.group(3)}-states"
            key = (scen, impl)
            if key not in rows:
                order.append(scen)
                rows[key] = {"in": int(m.group(3)), "out": int(m.group(5)),
                             "wall": float(m.group(6)), "cpu": float(m.group(7)),
                             "peak": -1}
            r = rows[key]
            r["wall"] = min(r["wall"], float(m.group(6)))
            r["cpu"] = min(r["cpu"], float(m.group(7)))
            r["peak"] = max(r["peak"], int(m.group(11)))

    print("| scenario | states in | states out | impl | wall ms | CPU ms | peak heap (extra) |")
    print("|---|---:|---:|---|---:|---:|---:|")
    impls = ("ark", "ark-adfa", "openfst", "hyperscan", "libfsm")
    seen = set()
    for scen in order:
        if scen in seen:
            continue
        seen.add(scen)
        for impl in impls:
            r = rows.get((scen, impl))
            if not r:
                continue
            print(f"| {scen} | {r['in']} | {r['out']} | {impl} | "
                  f"{r['wall']:.1f} | {r['cpu']:.1f} | {human(r['peak'])} |")
        base = "ark-adfa" if (scen, "ark-adfa") in rows else "ark"
        a = rows.get((scen, base))
        if not a or a["wall"] <= 0:
            continue
        for impl in impls:
            if impl == base:
                continue
            r = rows.get((scen, impl))
            if not r:
                continue
            ratio = r["wall"] / a["wall"]
            heap = f"{r['peak'] / a['peak']:.1f}x" if a["peak"] > 0 and r["peak"] > 0 else "n/a"
            print(f"| {scen} | | | {impl} / {base} | **{ratio:.1f}x** | "
                  f"{r['cpu'] / max(a['cpu'], 1e-9):.1f}x | {heap} |")

if __name__ == "__main__":
    main(sys.argv[1:] or ["logs/raw.log"])
