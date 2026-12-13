#!/bin/bash
# Анализ кодогенерации (п. 10 задания): эталон lab_ref_kernel_manual / lab_ref_kernel_vla,
# GCC и Clang, -O0 -O1 -O2 -O3 (и -Os), листинги, сравнение форм, отчеты оптимизатора, IR, эксперимент 10.3.
# Использование: scripts/analyze.sh OUTDIR   (из каталога part2)
OUT=${1:-results/compiler}; mkdir -p $OUT/listings $OUT/ir; N="python3 scripts/asm_normalize.py"
FLAGS_COMMON="-std=gnu11 -fno-pie -fno-stack-protector -fno-asynchronous-unwind-tables -fcf-protection=none -masm=intel -Iinclude"
{
for CC in gcc clang; do
  echo "################################################################"
  echo "# $($CC --version | head -n 1)"
  echo "# базовые флаги: $FLAGS_COMMON   (без -march=native: базовый x86-64)"
  echo "################################################################"
  for O in O0 O1 O2 O3 Os; do
    S=$OUT/listings/${CC}_$O.s
    $CC $FLAGS_COMMON -$O -S src/ref.c -o $S 2>&1
    for F in lab_ref_kernel_manual lab_ref_kernel_vla; do
      $N $S $F > $OUT/listings/${CC}_${O}_$F.txt
    done
    $N $S lab_ref_transpose_manual > $OUT/listings/${CC}_${O}_wrapper_manual.txt
    echo
    echo "=== $CC -$O: $CC $FLAGS_COMMON -$O -S src/ref.c"
    echo "manual : $($N $S lab_ref_kernel_manual --stats)"
    echo "vla    : $($N $S lab_ref_kernel_vla --stats)"
    if diff -q $OUT/listings/${CC}_${O}_lab_ref_kernel_manual.txt $OUT/listings/${CC}_${O}_lab_ref_kernel_vla.txt >/dev/null; then
      echo "manual vs vla: КОД ИДЕНТИЧЕН после нормализации меток и имени функции"
    else
      echo "manual vs vla: код РАЗЛИЧАЕТСЯ (diff -u):"
      diff -u $OUT/listings/${CC}_${O}_lab_ref_kernel_manual.txt $OUT/listings/${CC}_${O}_lab_ref_kernel_vla.txt | tail -n +3
    fi
  done
done

echo
echo "################################################################"
echo "# ПОЛНЫЕ ЛИСТИНГИ ЯДРА (форма manual): по компилятору и уровню"
echo "################################################################"
for CC in gcc clang; do for O in O0 O2 O3; do
  echo; echo "----- $CC -$O : lab_ref_kernel_manual"; cat $OUT/listings/${CC}_${O}_lab_ref_kernel_manual.txt
done; done
echo
echo "----- gcc -O2 / clang -O2 : lab_ref_kernel_vla (для сравнения форм)"
for CC in gcc clang; do echo "--- $CC"; cat $OUT/listings/${CC}_O2_lab_ref_kernel_vla.txt; done
echo
echo "----- обертка lab_ref_transpose_manual (деление n*(n-1)/2 на константу 2), -O2"
for CC in gcc clang; do echo "--- $CC"; cat $OUT/listings/${CC}_O2_wrapper_manual.txt; done

echo
echo "################################################################"
echo "# ОТЧЕТЫ ОПТИМИЗАТОРА (развертка, векторизация)"
echo "################################################################"
for O in O2 O3; do
  echo "\$ gcc $FLAGS_COMMON -$O -fopt-info-vec-all -fopt-info-loop-optimized -c src/ref.c -o /dev/null"
  gcc $FLAGS_COMMON -$O -fopt-info-vec-all -fopt-info-loop-optimized -c src/ref.c -o /dev/null 2>&1 | grep -E "ref.c:(2[0-9]|3[0-9]|4[0-9])" | head -30
done
for O in O2 O3; do
  echo "\$ clang $FLAGS_COMMON -$O -Rpass=loop-vectorize -Rpass-missed=loop-vectorize -Rpass-analysis=loop-vectorize -Rpass=loop-unroll -Rpass-missed=loop-unroll -c src/ref.c -o /dev/null"
  clang $FLAGS_COMMON -$O -Rpass=loop-vectorize -Rpass-missed=loop-vectorize -Rpass-analysis=loop-vectorize -Rpass=loop-unroll -Rpass-missed=loop-unroll -c src/ref.c -o /dev/null 2>&1 | grep -E "remark" | head -30
done

echo
echo "################################################################"
echo "# ДОКАЗАТЕЛЬСТВА ОПТИМИЗАЦИЙ (правило 10.2): промежуточное представление"
echo "################################################################"
echo "\$ gcc -O2 -fdump-tree-optimized=$OUT/ir/gcc_O2.gimple -c src/ref.c   (GIMPLE после всех tree-проходов: ivopts уже применен)"
gcc $FLAGS_COMMON -O2 -fdump-tree-optimized=$OUT/ir/gcc_O2.gimple -c src/ref.c -o /dev/null
awk '/lab_ref_kernel_manual/{f=1} f{print} /^}/{if(f){exit}}' $OUT/ir/gcc_O2.gimple | head -60
echo
echo "\$ gcc -O1 -fdump-tree-ivopts=$OUT/ir/gcc_O2.ivopts -c src/ref.c   (до/после: переход от индексов к указателям)"
gcc $FLAGS_COMMON -O2 -fdump-tree-ivopts-details=$OUT/ir/gcc_O2.ivopts -c src/ref.c -o /dev/null
grep -E "Selected IV set|Original cost|Final cost|ivtmp|candidate" $OUT/ir/gcc_O2.ivopts | head -20
echo
echo "\$ clang -O2 -S -emit-llvm src/ref.c  (LLVM IR: getelementptr и фи-узлы индукции)"
clang $FLAGS_COMMON -O2 -S -emit-llvm src/ref.c -o $OUT/ir/clang_O2.ll
awk '/^define .*@lab_ref_kernel_manual/{f=1} f{print} /^}/{if(f){exit}}' $OUT/ir/clang_O2.ll
echo
echo "\$ clang -O0 -S -emit-llvm src/ref.c  (до оптимизации: переменные в alloca = на стеке)"
clang $FLAGS_COMMON -O0 -S -emit-llvm src/ref.c -o $OUT/ir/clang_O0.ll
awk '/^define .*@lab_ref_kernel_manual/{f=1} f{print} /^}/{if(f){exit}}' $OUT/ir/clang_O0.ll | head -25
echo
echo "# Доказательство через отключение прохода: -fno-tree-loop-ivcanon -fno-ivopts (gcc -O2): число инструкций ядра"
for X in "" "-fno-ivopts" "-fno-ivopts -fno-tree-loop-ivcanon"; do
  gcc $FLAGS_COMMON -O2 $X -S src/ref.c -o $OUT/listings/gcc_O2_x.s
  echo "gcc -O2 $X : $($N $OUT/listings/gcc_O2_x.s lab_ref_kernel_manual --stats)"
done
for X in "" "-mllvm -disable-lsr"; do
  clang $FLAGS_COMMON -O2 $X -S src/ref.c -o $OUT/listings/clang_O2_x.s
  echo "clang -O2 $X : $($N $OUT/listings/clang_O2_x.s lab_ref_kernel_manual --stats)"
done

echo
echo "################################################################"
echo "# ЭКСПЕРИМЕНТ 10.3: int против unsigned против size_t (experiments/loopvar.c)"
echo "################################################################"
for CC in gcc clang; do
  echo "# $($CC --version | head -n 1)"
  for O in O1 O2 O3; do
    S=$OUT/listings/loopvar_${CC}_$O.s
    $CC $FLAGS_COMMON -$O -S experiments/loopvar.c -o $S 2>&1
    echo "=== $CC -$O"
    for F in tr_int tr_uns tr_siz sum_int sum_uns sum_siz always_greater_int always_greater_uns; do
      printf "%-18s %s\n" $F "$($N $S $F --stats)"
    done
  done
done
for CC in gcc clang; do
  echo; echo "----- $CC -O2: tr_int"; $N $OUT/listings/loopvar_${CC}_O2.s tr_int
  echo; echo "----- $CC -O2: tr_uns"; $N $OUT/listings/loopvar_${CC}_O2.s tr_uns
  echo; echo "----- $CC -O2: tr_siz"; $N $OUT/listings/loopvar_${CC}_O2.s tr_siz
  echo; echo "----- $CC -O2: sum_int / sum_uns / sum_siz"
  for F in sum_int sum_uns sum_siz; do echo "--- $F"; $N $OUT/listings/loopvar_${CC}_O2.s $F; done
  echo; echo "----- $CC -O2: always_greater_int / always_greater_uns (UB знакового переполнения: проверка i+1>i)"
  for F in always_greater_int always_greater_uns; do echo "--- $F"; $N $OUT/listings/loopvar_${CC}_O2.s $F; done
done
echo
echo "# Тот же эксперимент с -fwrapv (знаковое переполнение определено): int-вариант теряет преимущество"
for CC in gcc clang; do
  $CC $FLAGS_COMMON -O2 -fwrapv -S experiments/loopvar.c -o $OUT/listings/loopvar_${CC}_wrapv.s
  for F in tr_int sum_int always_greater_int; do
    printf "%-6s -O2 -fwrapv %-18s %s\n" $CC $F "$($N $OUT/listings/loopvar_${CC}_wrapv.s $F --stats)"
  done
done
} > $OUT/compiler_analysis.txt 2>&1
echo "written $OUT/compiler_analysis.txt ($(wc -l < $OUT/compiler_analysis.txt) lines)"
