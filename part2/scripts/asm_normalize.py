#!/usr/bin/env python3
"""Выделяет функцию из листинга .s (GCC/Clang, синтаксис Intel), убирает директивы и комментарии,
переименовывает метки по порядку появления (L1, L2, ...), имя функции заменяет на F.
Использование: asm_normalize.py FILE.s FUNC [--stats]
Печатает нормализованный текст. С --stats — строку вида 'instrs=N loads=.. stores=.. ...'."""
import re, sys

def extract(path, func):
    txt = open(path, encoding="utf-8", errors="replace").read().splitlines()
    out, on = [], False
    for ln in txt:
        if re.match(rf"^{re.escape(func)}:", ln):
            on = True
            continue
        if on and re.match(r"^\s*\.size\s+" + re.escape(func), ln):
            break
        if on and re.match(r"^\.Lfunc_end", ln):
            break
        if on:
            out.append(ln)
    return out

def normalize(lines, func):
    body = []
    for ln in lines:
        ln = re.sub(r"\s*[#;].*$", "", ln).rstrip()
        if not ln.strip():
            continue
        if re.match(r"^\s*\.(cfi|p2align|align|loc|file|type|globl|size|section|text|ident|addrsig)", ln):
            continue
        if re.match(r"^\s*endbr64", ln):
            continue
        body.append(ln)
    labels = {}
    for ln in body:
        m = re.match(r"^([.\w$]+):\s*$", ln)
        if m and m.group(1) not in labels:
            labels[m.group(1)] = f"L{len(labels) + 1}"
    res = []
    for ln in body:
        for k in sorted(labels, key=len, reverse=True):
            ln = re.sub(rf"(?<![\w.]){re.escape(k)}(?![\w])", labels[k], ln)
        ln = ln.replace(func, "F")
        ln = re.sub(r"\s+", " ", ln.strip())
        ln = ln.replace("DWORD PTR ", "dword ptr ").replace("QWORD PTR ", "qword ptr ")
        ln = re.sub(r"\[([^\]]*)\]", lambda m: "[" + m.group(1).replace(" ", "") + "]", ln)
        res.append(ln)
    return res

def stats(lines):
    ins = [l for l in lines if not re.match(r"^L\d+:$", l)]
    mnem = [l.split()[0] for l in ins]
    mem = [l for l in ins if "[" in l]
    return (f"instrs={len(ins)} mem_operands={len(mem)} "
            f"jcc/jmp={sum(1 for m in mnem if m.startswith('j'))} "
            f"cmov={sum(1 for m in mnem if m.startswith('cmov'))} "
            f"imul={sum(1 for m in mnem if m == 'imul')} "
            f"movsxd/cdqe={sum(1 for m in mnem if m in ('movsxd', 'movsx', 'cdqe', 'cdq'))} "
            f"stack_refs={sum(1 for l in ins if re.search(r'\[(rbp|rsp)', l))} "
            f"simd={sum(1 for l in ins if re.search(r'\b[xy]mm\d+', l))} "
            f"mov={sum(1 for m in mnem if m == 'mov')}")

if __name__ == "__main__":
    path, func = sys.argv[1], sys.argv[2]
    lines = normalize(extract(path, func), func)
    if "--stats" in sys.argv:
        print(stats(lines))
    else:
        print("\n".join(lines))
