#!/bin/bash
# Анализ связывания (п. 7 задания): символы и релокации объекта, статическая и разделяемая библиотеки,
# PLT/GOT, ленивое и немедленное связывание, видимость символов и вызов одной глобальной функции другой.
# Использование: scripts/libs.sh OUTDIR   (запускать из каталога part2 после make all)
OUT=${1:-results/libs}; mkdir -p $OUT; B=build; W=$OUT; ABSB=$(cd $B && pwd)
NASM=${NASM:-nasm}; CC=${CC:-gcc}
run() { echo "\$ $*"; "$@" 2>&1; echo "[exit code: $?]"; echo; }
{
echo "##### версии: $($NASM -v | head -n 1); $($CC --version | head -n 1); $(ld --version | head -n 1)"
echo
echo "##### 1. Символы объектного файла: nm -S build/lab_transpose.o  (T/t: код, глобальный/локальный)"
nm -S $B/lab_transpose.o
echo
echo "##### 2. Релокации объекта: readelf -rW build/lab_transpose.o (только секции кода)"
readelf -rW $B/lab_transpose.o | sed -n '/\.rela\.text/,/^$/p'
echo "##### 2a. Дизассемблер с релокациями: objdump -dr -M intel (фрагмент вызова lab_validate)"
objdump -dr -M intel --no-show-raw-insn $B/lab_transpose.o | grep -B3 -A3 "lab_validate"
echo
echo "##### 3. Библиотеки: статическая (ar) и разделяемая (PIC, -shared)"
run ar t $B/liblabtr.a
run file $B/liblabtr.so
echo "--- readelf -dW (динамическая секция .so; BIND_NOW/FLAGS):"
readelf -dW $B/liblabtr.so | grep -E "NEEDED|SONAME|FLAGS|BIND_NOW|TEXTREL"
echo "--- экспортируемые символы .so:"
nm -D --defined-only $B/liblabtr.so
echo "--- релокации .so (readelf -rW): вызов lab_validate из lab_transpose"
readelf -rW $B/liblabtr.so
echo
echo "##### 4. Вызов из программы: статическая библиотека — прямой call; разделяемая — через PLT/GOT"
echo "--- lab2 (статическая): объектный вызов lab_transpose в run_impl"
objdump -d -M intel --no-show-raw-insn $B/lab2 | awk '/^[0-9a-f]+ <run_impl>:/{f=1;next} /^[0-9a-f]+ </{f=0} f' | grep -E "call|jmp.*lab_transpose"
echo "--- lab2_shared (разделяемая): тот же участок"
objdump -d -M intel --no-show-raw-insn $B/lab2_shared | awk '/^[0-9a-f]+ <run_impl>:/{f=1;next} /^[0-9a-f]+ </{f=0} f' | grep -E "call|jmp.*lab_transpose"
echo "--- PLT lab2_shared:"
objdump -d -M intel --no-show-raw-insn -j .plt -j .plt.sec $B/lab2_shared | head -40
echo "--- релокации lab2_shared (JUMP_SLOT/GLOB_DAT для lab_transpose):"
readelf -rW $B/lab2_shared | grep -E "lab_transpose|Relocation section"
echo
echo "##### 5. Ленивое и немедленное связывание (непозиционно-независимые исполняемые файлы: адреса фиксированы)"
for mode in lazy now; do
  $CC -no-pie -Wl,-z,$mode -Wl,-z,noexecstack -o $W/lab2_$mode $B/main.o $B/cli.o $B/matrix.o $B/ref.o $B/rng.o $B/run.o $B/status.o $B/transpose_inline.o -L$B -llabtr -Wl,-rpath,$ABSB 2>&1
  echo "--- режим -z $mode: readelf -dW | grep FLAGS/BIND_NOW"
  readelf -dW $W/lab2_$mode | grep -E "FLAGS|BIND_NOW" || echo "(флагов BIND_NOW нет: ленивое связывание)"
  slot=$(readelf -rW $W/lab2_$mode | awk '/lab_transpose/ {print $1}')
  echo "GOT-слот lab_transpose: 0x$slot"
  echo "--- gdb: содержимое слота в точке main (до первого вызова)"
  gdb -batch -nx -ex "set disassembly-flavor intel" -ex "break main" -ex "run -n 2 -q > /dev/null" -ex "x/gx 0x$slot" -ex "x/i *(long*)0x$slot" $W/lab2_$mode 2>&1 | grep -E "^0x|=>|plt|lab_transpose"
  echo "--- gdb: содержимое слота после работы программы (после первого вызова)"
  gdb -batch -nx -ex "set disassembly-flavor intel" -ex "break lab_status_name" -ex "run -n 2 -q > /dev/null" -ex "x/gx 0x$slot" -ex "x/i *(long*)0x$slot" $W/lab2_$mode 2>&1 | grep -E "^0x|=>|plt|lab_transpose"
  echo
done
echo
echo "##### 6. Вызов одной глобальной функции модуля другой внутри .so и видимость символов"
$NASM -f elf64 -g -F dwarf -DVALIDATE_HIDDEN -I$B/ src/lab_transpose.asm -o $W/lab_transpose_hidden.o
$CC -shared -Wl,-z,noexecstack -Wl,-soname,liblabtr.so -o $W/liblabtr_hidden.so $W/lab_transpose_hidden.o
for v in default hidden; do
  if [ $v = default ]; then so=$B/liblabtr.so; else so=$W/liblabtr_hidden.so; fi
  echo "--- видимость lab_validate = $v: nm -D (экспортируется ли lab_validate)"
  nm -D --defined-only $so | grep -E "lab_" 
  echo "--- readelf -rW: есть ли JUMP_SLOT на lab_validate"
  readelf -rW $so | grep -E "lab_validate|Relocation section"
  echo "--- как lab_transpose вызывает lab_validate (objdump):"
  objdump -d -M intel --no-show-raw-insn $so | awk '/<lab_transpose>:/,/ret/' | grep -E "call"
  echo
done
echo "--- интерпозиция: LD_PRELOAD с собственной lab_validate (возвращает LAB_EBADARG)"
$CC -shared -fPIC -Iinclude -o $W/libinterpose.so experiments/interpose.c
echo "(a) default: вызов идет через PLT -> подменяется"
LD_PRELOAD=$W/libinterpose.so $B/lab2_shared -n 3 -s 1 -q | tail -n 1
echo "(b) без подмены:"
$B/lab2_shared -n 3 -s 1 -q | tail -n 1
echo "(c) hidden: lab_validate не экспортируется, вызов прямой -> подмена не действует"
mkdir -p $W/hiddenrun && cp $W/liblabtr_hidden.so $W/hiddenrun/liblabtr.so
$CC -Wl,-z,noexecstack -o $W/hiddenrun/lab2_hidden $B/main.o $B/cli.o $B/matrix.o $B/ref.o $B/rng.o $B/run.o $B/status.o $B/transpose_inline.o -L$W/hiddenrun -llabtr -Wl,-rpath,'$ORIGIN'
LD_PRELOAD=$W/libinterpose.so $W/hiddenrun/lab2_hidden -n 3 -s 1 -q | tail -n 1
} > $OUT/libs.txt 2>&1
echo "written $OUT/libs.txt"
