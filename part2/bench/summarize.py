#!/usr/bin/env python3
"""summarize.py bench.csv -> таблица: конфигурация, impl, n, min/median/stddev (мс), ns/элемент по медиане."""
import csv, sys, statistics as st, collections
d = collections.defaultdict(list)
for row in csv.DictReader(open(sys.argv[1])):
    d[(row["cfg"], row["impl"], int(row["n"]))].append(float(row["ns"]))
print(f"{'cfg':<10}{'impl':<12}{'n':>6}{'min,ms':>10}{'median,ms':>11}{'stdev,ms':>10}{'ns/elem':>9}")
for (cfg, impl, n), v in sorted(d.items(), key=lambda x: (x[0][2], x[0][0], x[0][1])):
    med = st.median(v)
    print(f"{cfg:<10}{impl:<12}{n:>6}{min(v)/1e6:>10.3f}{med/1e6:>11.3f}{(st.pstdev(v) if len(v)>1 else 0)/1e6:>10.3f}{med/(n*(n-1)):>9.3f}")
