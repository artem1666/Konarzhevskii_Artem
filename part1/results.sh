#!/bin/bash
# results.sh — данные для отчета по части 1 в results/ (каталог part1). Запуск: make results
cd "$(dirname "$0")" || exit 1
R=results
make clean >/dev/null 2>&1; rm -rf $R; mkdir -p $R
{ echo "date: $(date -Is)"; uname -srvm; for t in nasm ld gdb objdump gcc clang python3; do printf "%-8s" $t; (command -v $t >/dev/null && $t --version 2>&1 | head -n 1) || echo "НЕТ"; done; } > $R/versions.txt
make > $R/build.log 2>&1 || { echo "СБОРКА УПАЛА"; cat $R/build.log; exit 1; }
make test    > $R/test.log 2>&1;     echo "test exit=$?"
make check   > $R/check.log 2>&1;    echo "check exit=$?"
make metrics > $R/metrics.log 2>&1;  echo "metrics exit=$?"
make cc      > $R/cc.log 2>&1;       echo "cc exit=$?"
make evidence > $R/evidence.log 2>&1; echo "evidence exit=$?"
{ nm -S --size-sort lab1 | grep -E "solve_|input|res_|mismatch"; size lab1; readelf -lW lab1 | grep -E "GNU_STACK|LOAD"; } > $R/symbols.log 2>&1
(cd .. && part2/scripts/check_forbidden.sh --no-simd part1/lab1.o) > $R/forbidden.log 2>&1; echo "forbidden exit=$?"
objdump -d -M intel --no-show-raw-insn lab1 | awk '/<solve_base>:/,/ret/' > $R/disasm_solve_base.txt
objdump -d -M intel --no-show-raw-insn lab1 | awk '/<solve_mod>:/,/ret/' > $R/disasm_solve_mod.txt
[ -f compiler_evidence.txt ] && cp compiler_evidence.txt $R/
echo "Готово: part1/$R"
