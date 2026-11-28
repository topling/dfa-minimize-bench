#!/usr/bin/env python3
"""Summarize logs/real-*.log into one table per scenario."""
import glob, re, sys, os
os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
MIN = re.compile(r'impl=(\S+) scenario=(\S+) states_in=(\d+).*states_out=(-?\d+) wall_ms=([\d.]+) cpu_ms=([\d.]+).*peak_extra_bytes=(-?\d+)')
SIZE = re.compile(r'SIZE impl=(\S+) repr=(\S+) scenario=(\S+) states=(\d+) mem_bytes=(-?\d+) disk_bytes=(-?\d+)')
MATCH = re.compile(r'MATCH impl=(\S+) repr=(\S+) scenario=(\S+) keys=(\d+) bytes=(\d+) wall_ms=([\d.]+).*ns_per_key=([\d.]+).*accepted=(\d+)')
rows = {}
for path in sorted(glob.glob('logs/real-*.log')):
    scen = os.path.basename(path)[5:-4]
    for line in open(path, errors='replace'):
        m = MIN.search(line)
        if m: rows.setdefault((scen,m.group(1)), {})['min'] = (int(m.group(3)), int(m.group(4)), float(m.group(5)), int(m.group(7)))
        m = SIZE.search(line)
        if m: rows.setdefault((scen,m.group(1)), {})[('size',m.group(2))] = (int(m.group(4)), int(m.group(5)), int(m.group(6)))
        m = MATCH.search(line)
        if m: rows.setdefault((scen,m.group(1)), {})[('match',m.group(2))] = (float(m.group(7)), int(m.group(8)))
scens = []
for (s,i) in rows:
    if s not in scens: scens.append(s)
for s in scens:
    print(f'== {s}')
    for impl in ('ark','ark-adfa','openfst','hyperscan','libfsm'):
        r = rows.get((s,impl))
        if not r: continue
        mi = r.get('min')
        print(f'  {impl:8s} min={mi[2]:.1f} ms {mi[0]}->{mi[1]} peak={mi[3]/1048576 if mi[3]>=0 else -1:.1f} MiB' if mi else f'  {impl}: (no minimize line)')
        for k,v in sorted(r.items(), key=lambda x:str(x[0])):
            if isinstance(k, tuple) and k[0]=='size':
                print(f'      SIZE {k[1]:12s} states={v[0]} mem={v[1]} disk={v[2]}')
            elif isinstance(k, tuple) and k[0]=='match':
                print(f'      MATCH {k[1]:12s} ns/key={v[0]:.1f} accepted={v[1]}')
