#!/bin/bash
# Запускает эксперимент inline_bad.c для GCC и Clang, -O0 и -O2, вариантов 1..4; сохраняет листинги.
OUT=${1:-results/inline}
mkdir -p "$OUT"
OUT=$(cd "$OUT" && pwd)
cd "$(dirname "$0")" || exit 1
{
for CC in gcc clang; do
  echo "##### $($CC --version | head -n 1)"
  for V in 1 2 3 4; do
    for O in O0 O2; do
      FL="-$O -masm=intel -DVARIANT=$V"
      $CC $FL inline_bad.c -o $OUT/ib_${CC}_v${V}_$O 2>&1
      printf "%-6s VARIANT=%d -%s : " $CC $V $O
      $OUT/ib_${CC}_v${V}_$O | tr '\n' ' '; echo
      $CC $FL -S inline_bad.c -o $OUT/ib_${CC}_v${V}_$O.s 2>/dev/null
    done
  done
  echo
done
echo "##### Листинги probe_memory (-O2): правильный и неправильный вариант"
for CC in gcc clang; do
  for V in 1 2; do
    echo "--- $CC -O2 -masm=intel -DVARIANT=$V (probe_memory)"
    awk '/^probe_memory:/{f=1} f{print} /\.size[ \t]+probe_memory/{f=0}' $OUT/ib_${CC}_v${V}_O2.s | grep -vE '^\s*\.(cfi|p2align|loc|file|type|globl|size)'
  done
done
echo "##### Листинги probe_early (-O2): правильный и неправильный вариант"
for CC in gcc clang; do
  for V in 3 4; do
    echo "--- $CC -O2 -masm=intel -DVARIANT=$V (probe_early)"
    awk '/^probe_early:/{f=1} f{print} /\.size[ \t]+probe_early/{f=0}' $OUT/ib_${CC}_v${V}_O2.s | grep -vE '^\s*\.(cfi|p2align|loc|file|type|globl|size)'
  done
done
echo "##### Листинги probe_memory (-O0), вариант 2: без оптимизации ошибка не проявляется"
for CC in gcc clang; do
  echo "--- $CC -O0 -DVARIANT=2 (probe_memory)"
  awk '/^probe_memory:/{f=1} f{print} /\.size[ \t]+probe_memory/{f=0}' $OUT/ib_${CC}_v2_O0.s | grep -vE '^\s*\.(cfi|p2align|loc|file|type|globl|size)'
done
} > "$OUT/inline_bad.txt" 2>&1
echo "written $OUT/inline_bad.txt"
# Keep source listings and the combined text report, but remove probe executables.
rm -f "$OUT"/ib_gcc_v*_O0 "$OUT"/ib_gcc_v*_O2 "$OUT"/ib_clang_v*_O0 "$OUT"/ib_clang_v*_O2
