#!/bin/bash
# results.sh — собирает все данные для отчета в results/ (каталог part2). Запуск: make results
cd "$(dirname "$0")/.." || exit 1
R=results; rm -rf $R; mkdir -p $R/{libs,abs,inline,compiler,bench,abi}
run() { name=$1; shift; echo ">>> $name"; "$@" > $R/$name.log 2>&1; echo "    exit=$?" | tee -a $R/exit_codes.txt; }
{
  echo "date: $(date -Is)"; echo "host: $(uname -srvm)"; grep PRETTY /etc/os-release
  for t in nasm gcc clang ld gdb objdump readelf valgrind python3 make; do
    printf "%-9s" $t; (command -v $t >/dev/null && $t --version 2>&1 | head -n 1) || echo "НЕ УСТАНОВЛЕН"
  done
  lscpu | grep -E "Model name|^CPU\(s\)|L1d|L2|L3"
  grep -qi microsoft /proc/version && echo "среда: WSL (ядро: $(uname -r))"
} > $R/versions.txt 2>&1
cat $R/versions.txt
make -s all > $R/build.log 2>&1 || { echo "СБОРКА УПАЛА, см. $R/build.log"; exit 1; }
run test        make -s test
run check_style make -s check-style
command -v valgrind >/dev/null && run valgrind make -s valgrind || echo "valgrind не установлен — пропуск" | tee $R/valgrind.log
echo "int main(void){return 0;}" | gcc -fsanitize=address -x c - -o /dev/null 2>/dev/null \
  && run sanitizers make -s test-san || echo "sanitizers недоступны — пропуск" | tee $R/sanitizers.log
run libs        ./scripts/libs.sh $R/libs
run abs_addr    ./experiments/abs_addr.sh $R/abs
run inline_bad  ./experiments/inline_bad.sh $R/inline
run abi         ./scripts/abi_evidence.sh $R/abi
run compiler    ./scripts/analyze.sh $R/compiler
run bench       ./bench/run_bench.sh $R/bench
# демонстрация CLI
{
  for a in "-n 4 -s 1 -p" "-n 5 -s 7 --min -9 --max 9 -p -i asm" "-n 5 -s 7 --min -9 --max 9 -p -i inline" "-n 5 -s 7 --min -9 --max 9 -p -i ref-vla" "-n 0" "-n 1" "-n 100000 -q" "-n 2147483648" "-n abc" "-h"; do
    echo "\$ build/lab2 $a"; build/lab2 $a; echo "[exit=$?]"; echo
  done
} > $R/cli_demo.log 2>&1
rm -f $R/bench/bench_gcc_* $R/bench/bench_clang_*
echo; echo "Готово: каталог part2/$R"
