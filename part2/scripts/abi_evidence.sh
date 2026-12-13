#!/bin/bash
# abi_evidence.sh OUTDIR — доказательства соглашения о вызовах и раскладки структур (из каталога part2).
B=build
{
echo "### 1. Раскладка структур (gdb ptype /o на отладочной информации C-программы)"
gdb -q -batch -ex "ptype /o lab_matrix_t" -ex "ptype /o lab_result_t" -ex "ptype lab_progress_fn" $B/lab2 2>&1
echo
echo "### 2. Смещения, сгенерированные из C-заголовка для ассемблера (build/lab_abi.inc)"
cat $B/lab_abi.inc
echo
echo "### 3. Вызывающая сторона (C, gcc -O1): lab_result_t читается из RAX (status) и RDX (swaps), матрица передается указателем в RDI"
cat > /tmp/_caller.c <<'EOT'
#include "lab.h"
size_t use(const lab_matrix_t *m) { lab_result_t r = lab_transpose(m, 0, 0); return r.status ? 0 : r.swaps; }
EOT
gcc -std=gnu11 -O1 -masm=intel -fcf-protection=none -fno-asynchronous-unwind-tables -Iinclude -S /tmp/_caller.c -o - | grep -vE '^\s*\.(file|text|globl|type|size|ident|section|p2align)'
echo
echo "### 4. Тот же вывод у компилятора: функция, возвращающая 16-байтовую структуру из двух полей (gcc -O2)"
cat > /tmp/_ret16.c <<'EOT'
#include "lab.h"
lab_result_t mk(int s, size_t w) { lab_result_t r = { s, w }; return r; }
EOT
gcc -std=gnu11 -O2 -masm=intel -fcf-protection=none -fno-asynchronous-unwind-tables -Iinclude -S /tmp/_ret16.c -o - | grep -vE '^\s*\.(file|text|globl|type|size|ident|section|p2align)'
echo
echo "### 5. Вход и выход ассемблерной функции (пролог/эпилог: сохранение callee-saved, выравнивание стека)"
objdump -d -M intel --no-show-raw-insn $B/lab_transpose.o | awk '/<lab_transpose>:/{f=1} f{print} /ret/{if(f) c++} c>=1&&/ret/{exit}' | head -45
} > $1/abi_evidence.txt 2>&1
echo "written $1/abi_evidence.txt"
