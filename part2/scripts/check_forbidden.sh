#!/bin/bash
# Проверка запрещенных инструкций по дизассемблеру объектных файлов (objdump).
# Запрещены везде: POPCNT, LZCNT, TZCNT, BMI1/BMI2. В части 1 запрещен также любой SIMD.
# Часть 2: допустим базовый x86-64 (включая SSE/SSE2); AVX запрещен.
# Использование: check_forbidden.sh [--no-simd] FILE.o [FILE.o ...]
NOSIMD=0
if [ "$1" = "--no-simd" ]; then NOSIMD=1; shift; fi
rc=0
BMI='popcnt|lzcnt|tzcnt|andn|bextr|blsi|blsmsk|blsr|bzhi|mulx|pdep|pext|rorx|sarx|shlx|shrx'
for f in "$@"; do
  dis=$(objdump -d -M intel --no-show-raw-insn "$f" | awk -F'\t' 'NF>=2 {print $2}' | sed 's/^ *//' | awk '{print $1}')
  bad=$(echo "$dis" | grep -wE "$BMI")
  avx=$(echo "$dis" | grep -E '^v[a-z0-9]+$' | grep -vE '^(verr|verw)$')
  simd=""
  if [ $NOSIMD = 1 ]; then
    simd=$(objdump -d -M intel --no-show-raw-insn "$f" | grep -E '\b(xmm|ymm|zmm|mm)[0-9]+\b')
  fi
  if [ -n "$bad$avx$simd" ]; then
    echo "FORBIDDEN in $f:"; echo "$bad"; echo "$avx"; echo "$simd"; rc=1
  else
    echo "OK: $f — запрещенных инструкций нет$([ $NOSIMD = 1 ] && echo ', SIMD нет') ($(echo "$dis" | grep -c .) инструкций проверено)"
  fi
done
exit $rc
