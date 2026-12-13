#!/bin/bash
# run_bench.sh OUTDIR  — сборка бенчмарка для каждой пары (компилятор, -O) и замеры на малом и большом n.
# Малый n=256 (1 МиБ, помещается в кэш), большой n=4096 (64 МиБ; на машине с LLC меньше 64 МиБ — вне кэша).
OUT=${1:-results/bench}; mkdir -p $OUT; B=build
SRC="bench/bench.c src/matrix.c src/rng.c src/ref.c src/status.c src/transpose_inline.c"
echo "cfg,impl,n,rep,ns" > $OUT/bench.csv
for CC in gcc clang; do command -v $CC >/dev/null || continue
  for O in O2 O3; do
    CFG=${CC}_$O
    $CC -std=gnu11 -D_GNU_SOURCE -masm=intel -$O -Iinclude -Isrc $SRC $B/liblabtr.a -Wl,-z,noexecstack -o $OUT/bench_$CFG || continue
    for N in 256 1024 4096; do
      REPS=15; WARM=3; [ $N -ge 4096 ] && { REPS=5; WARM=1; }
      taskset -c 0 $OUT/bench_$CFG $N $REPS $WARM 2>>$OUT/bench.err | awk -F, -v c=$CFG '{print c","$0}' >> $OUT/bench.csv
    done
  done
done
python3 bench/summarize.py $OUT/bench.csv | tee $OUT/bench_summary.txt
