#!/bin/bash
# Сравнение с компиляторами: сборка ref.c GCC и Clang на O0/O1/O2/O3, листинги, метрики.
# Флаги: базовый x86-64 (без -march=native), статическая сборка без PIE.
set -e
mkdir -p listings
for CC in gcc clang; do
  $CC --version | head -n 1
  for O in O0 O1 O2 O3; do
    FLAGS="-$O -fno-pie -static -fno-stack-protector -g"
    echo "== $CC -$O: $CC $FLAGS ref.c"
    $CC $FLAGS ref.c -o ref_${CC}_$O
    $CC -$O -fno-pie -fno-stack-protector -masm=intel -S ref.c -o listings/ref_${CC}_$O.s
    python3 metrics.py ./ref_${CC}_$O solve_c | tail -n +2
  done
done
