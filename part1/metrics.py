#!/usr/bin/env python3
"""Метрики подпрограмм: размер кода (размер ELF-символа) и число ВЫПОЛНЕННЫХ
инструкций одной подпрограммы (пошаговое выполнение stepi в gdb от входа в
подпрограмму до выхода из диапазона [адрес, адрес+размер), включая ret).
Счетчики всего процесса не используются.
Запуск: python3 metrics.py EXE SYM [SYM...] [--arg 0xHEX]...
Вход передается в EDI/RDI (System V: первый аргумент; у asm-версий так же).
"""
import subprocess, sys, json

args = sys.argv[1:]
exe = args.pop(0)
syms, extra = [], []
while args:
    a = args.pop(0)
    if a == "--arg":
        extra.append(int(args.pop(0), 0))
    else:
        syms.append(a)

nm = {}
for line in subprocess.check_output(["nm", "-S", exe], text=True).splitlines():
    p = line.split()
    if len(p) == 4:
        nm[p[3]] = (int(p[0], 16), int(p[1], 16))

# вход «из секции данных»: значение input из ELF (если символ есть), иначе 0x00F0F00F
data_in = 0x00F0F00F
if "input" in nm:
    a, n = nm["input"]
    out = subprocess.check_output(["objdump", "-s", f"--start-address={a}", f"--stop-address={a+n}", exe], text=True)
    hexs = out.splitlines()[-1].split()[1]
    data_in = int.from_bytes(bytes.fromhex(hexs), "little")
inputs = [("data-section", data_in), ("worst(0x00000000)", 0), ("all-ones(0xFFFFFFFF)", 0xFFFFFFFF)]
inputs += [(f"arg(0x{v:08X})", v) for v in extra]

script = f"""
import gdb, json
gdb.execute("set confirm off"); gdb.execute("set pagination off")
nm = {nm!r}
res = []
for sym in {syms!r}:
    a, n = nm[sym]
    for label, x in {inputs!r}:
        gdb.execute("starti", to_string=True)
        gdb.execute("break *%d" % a, to_string=True)
        gdb.execute("continue", to_string=True)
        gdb.execute("set $rdi = %d" % x)
        cnt = 0
        while True:
            pc = int(gdb.parse_and_eval("$pc"))
            if not (a <= pc < a + n):
                break
            gdb.execute("stepi", to_string=True)
            cnt += 1
        res.append((sym, label, x, n, cnt))
        gdb.execute("delete", to_string=True); gdb.execute("kill", to_string=True)
print("RESULT " + json.dumps(res))
"""
open("/tmp/_metrics_gdb.py", "w").write(script)
p = subprocess.run(["gdb", "-batch", "-nx", "-x", "/tmp/_metrics_gdb.py", exe], capture_output=True, text=True)
line = [l for l in p.stdout.splitlines() if l.startswith("RESULT ")]
if not line:
    print(p.stdout, p.stderr); sys.exit("gdb failed")
print(f"{'exe':<22}{'symbol':<12}{'code bytes':>11}  {'input':<22}{'instructions':>13}")
for sym, label, x, n, cnt in json.loads(line[0][7:]):
    print(f"{exe:<22}{sym:<12}{n:>11}  {label:<22}{cnt:>13}")
