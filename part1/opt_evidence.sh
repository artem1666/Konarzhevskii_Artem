#!/bin/bash
# Сбор доказательств оптимизаций (часть 1, п. 9; правило доказательства 10.2).
# Результат — один файл compiler_evidence.txt: версии, флаги, листинги solve_c,
# подсчет инструкций по классам и отчеты компиляторов об оптимизациях.
OUT=compiler_evidence.txt
: > $OUT
mkdir -p listings
for CC in gcc clang; do
  echo "##### $($CC --version | head -n 1)" >> $OUT
  for O in O0 O1 O2 O3; do
    S=listings/ref_${CC}_$O.s
    $CC -$O -fno-pie -fno-stack-protector -masm=intel -S ref.c -o $S
    echo "" >> $OUT
    echo "=== $CC -$O -fno-pie -fno-stack-protector -masm=intel -S ref.c  (функция solve_c)" >> $OUT
    awk '/^solve_c:/{f=1} f{print} /\.size[ \t]+solve_c/{f=0}' $S | grep -vE '^\s*\.(cfi|p2align|loc|file|section|text|type|globl|size|ident)' >> $OUT
    BODY=$(awk '/^solve_c:/{f=1} f{print} /\.size[ \t]+solve_c/{f=0}' $S)
    echo "--- счетчики в solve_c ($CC -$O):" >> $OUT
    echo "all instr (approx): $(echo "$BODY" | grep -cE '^\s+[a-z]')" >> $OUT
    echo "cmov: $(echo "$BODY" | grep -cE '^\s+cmov')   set*: $(echo "$BODY" | grep -cE '^\s+set')   jcc/jmp: $(echo "$BODY" | grep -cE '^\s+j[a-z]+')   stack refs (rbp/rsp): $(echo "$BODY" | grep -cE 'PTR \[r[bs]p')   bt: $(echo "$BODY" | grep -cE '^\s+bt\s')" >> $OUT
  done
  echo "" >> $OUT
  echo "=== отчеты об оптимизациях $CC (-O2 и -O3), команды ниже" >> $OUT
  for O in O2 O3; do
    if [ $CC = gcc ]; then
      echo "\$ gcc -$O -fopt-info-optimized -c ref.c -o /dev/null" >> $OUT
      gcc -$O -fopt-info-optimized -c ref.c -o /dev/null >> $OUT 2>&1
    else
      echo "\$ clang -$O -Rpass=loop-unroll -Rpass=loop-vectorize -Rpass-missed=loop-vectorize -c ref.c -o /dev/null" >> $OUT
      clang -$O -Rpass=loop-unroll -Rpass=loop-vectorize -Rpass-missed=loop-vectorize -c ref.c -o /dev/null >> $OUT 2>&1
    fi
  done
done
body() { awk '/^solve_c:/{f=1} f{print} /\.size[ \t]+solve_c/{f=0}' "$1"; }
echo "" >> $OUT
echo "=== доказательство происхождения cmov (GCC): отключаем проходы по одному, считаем cmov в solve_c" >> $OUT
echo "\$ gcc -O2 -fdump-tree-optimized=gcc_opt.dump -c ref.c   (промежуточное представление GIMPLE)" >> $OUT
gcc -O2 -fdump-tree-optimized=gcc_opt.dump -c ref.c -o /dev/null
grep -nE "MAX_EXPR|MIN_EXPR" gcc_opt.dump >> $OUT
for F in "" "-fno-ssa-phiopt" "-fno-ssa-phiopt -fno-if-conversion -fno-if-conversion2"; do
  gcc -O2 $F -fno-pie -masm=intel -S ref.c -o listings/ref_gcc_exp.s
  echo "\$ gcc -O2 $F -S ref.c  -> cmov: $(body listings/ref_gcc_exp.s | grep -cE '^\s+cmov')" >> $OUT
done
echo "" >> $OUT
echo "=== доказательство происхождения cmov (Clang): LLVM IR после -O2 (строки с umax/select/icmp) и счетчик cmov" >> $OUT
echo "\$ clang -O2 -S -emit-llvm ref.c" >> $OUT
clang -O2 -fno-pie -S -emit-llvm ref.c -o listings/ref_clang_O2.ll
awk '/define.*solve_c/{f=1} f{print} /^}/{f=0}' listings/ref_clang_O2.ll | grep -E "umax|select|icmp" >> $OUT
echo "готово: $OUT ($(wc -l < $OUT) строк)"
