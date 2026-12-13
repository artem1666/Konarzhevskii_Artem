#!/usr/bin/env python3
"""Внешняя проверка части 1 (вариант 13: макс. серия нулей в 32 битах).
Запуск: python3 check_gdb.py ./lab1   (make check)
Без пересборки: gdb стартует программу, подставляет input по имени символа,
доходит до метки done, читает res_base, res_mod, ok. Ширина берется из
размера символа (nm -S). Эталон написан независимо: разбор строки из бит.
"""
import subprocess, sys, os, random

EXE = sys.argv[1] if len(sys.argv) > 1 else "./lab1"

def reference(x):
    # другой алгоритм: двоичная строка, режем по '1', берем самый длинный кусок нулей
    s = format(x, "032b")
    return max(len(p) for p in s.split("1"))

def symbols(exe):
    out = subprocess.check_output(["nm", "-S", exe], text=True)
    d = {}
    for line in out.splitlines():
        p = line.split()
        if len(p) == 4:
            d[p[3]] = (int(p[0], 16), int(p[1], 16))
        elif len(p) == 3:
            d[p[2]] = (int(p[0], 16), 0)
    return d

random.seed(13)
tests = [0, 0xFFFFFFFF, 1, 0x80000000, 0x80000001, 0x7FFFFFFF, 0x55555555, 0xAAAAAAAA,
         0x0000FFFF, 0xFFFF0000, 0x00F0F00F, 0xF0000000, 0x0000000F, 0xFF0000FF,
         0x01000000, 0x00000100, 0xFFFFFFFE, 0x7FFFFFFE, 0x0F0F0F0F, 0xF0F0F0F0]
tests += [1 << i for i in range(0, 32, 5)]
tests += [random.getrandbits(32) for _ in range(30)]

sym = symbols(EXE)
for need in ("input", "res_base", "res_mod", "ok", "done"):
    if need not in sym:
        sys.exit(f"symbol {need} not found")

gdbpy = f"""
import gdb, json
gdb.execute("set confirm off")
gdb.execute("set pagination off")
syms = {sym!r}
tests = {tests!r}
res = []
def rd(name):
    a, n = syms[name]
    return int.from_bytes(bytes(gdb.selected_inferior().read_memory(a, n)), "little")
for x in tests:
    gdb.execute("starti", to_string=True)
    a, n = syms["input"]
    gdb.selected_inferior().write_memory(a, x.to_bytes(n, "little"))
    gdb.execute("break *%d" % syms["done"][0], to_string=True)
    gdb.execute("continue", to_string=True)
    res.append((x, rd("res_base"), rd("res_mod"), rd("ok")))
    gdb.execute("delete", to_string=True)
    gdb.execute("kill", to_string=True)
print("RESULT " + json.dumps(res))
"""
tmp = "/tmp/_check_gdb_script.py"
open(tmp, "w").write(gdbpy)
p = subprocess.run(["gdb", "-batch", "-nx", "-x", tmp, EXE], capture_output=True, text=True)
line = [l for l in p.stdout.splitlines() if l.startswith("RESULT ")]
if not line:
    print(p.stdout, p.stderr)
    sys.exit("gdb run failed")
import json
res = json.loads(line[0][7:])
bad = 0
for x, rb, rm, ok in res:
    exp = reference(x)
    good = (rb == exp and rm == exp and ok == 1)
    print(f"{'PASS' if good else 'FAIL'}  input=0x{x:08X}  expected={exp:2d}  base={rb:2d}  mod={rm:2d}  ok={ok}")
    bad += not good
print(f"\n{len(res) - bad}/{len(res)} passed")
sys.exit(1 if bad else 0)
