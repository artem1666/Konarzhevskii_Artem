#!/bin/bash
# Эксперимент п. 7: что происходит при сборке разделяемой библиотеки, PIE и обычного исполняемого файла
# с абсолютной адресацией данных, и почему.   Использование: abs_addr.sh OUTDIR
OUT=${1:-results/abs}
mkdir -p "$OUT"
OUT=$(cd "$OUT" && pwd)
cd "$(dirname "$0")" || exit 1
W=$OUT
run() { echo "\$ $*"; "$@" 2>&1; echo "[exit code: $?]"; echo; }
{
echo "=== версии: $(nasm -v), $(gcc --version | head -n 1), $(ld --version | head -n 1)"
echo
echo "##### 1. Абсолютная адресация: nasm -f elf64 abs_addr.asm"
run nasm -f elf64 abs_addr.asm -o $W/abs.o
echo "--- дизассемблер и релокации объекта (objdump -dr):"
objdump -dr -M intel $W/abs.o | sed -n '/<get_value>/,$p'
echo "--- readelf -rW (релокации в секции кода .rela.text):"
readelf -rW $W/abs.o | sed -n '/\.rela\.text/,/^$/p'
echo
echo "##### 2. То же в РАЗДЕЛЯЕМОЙ библиотеке (gcc -shared) — ожидается ошибка компоновки"
run gcc -shared -o $W/libabs.so $W/abs.o
echo "##### 3. То же в позиционно-независимом исполняемом файле (gcc -pie) — ожидается ошибка"
run gcc -pie -o $W/abs_pie abs_main.c $W/abs.o
echo "##### 4. То же в обычном исполняемом файле (gcc -no-pie) — собирается и работает"
run gcc -no-pie -o $W/abs_nopie abs_main.c $W/abs.o
run $W/abs_nopie
echo "##### 5. Релокация В КОДЕ в разделяемой библиотеке: 64-битный абсолютный адрес (movabs, R_X86_64_64) + -Wl,-z,notext -> TEXTREL"
echo "(32-битные R_X86_64_32/32S в .so запрещены вообще, их нельзя выразить динамической релокацией; 64-битную можно)"
run nasm -f elf64 -DABS64 abs_addr.asm -o $W/abs64.o
objdump -dr -M intel $W/abs64.o | sed -n '/<get_value>/,$p'
echo "--- без -z notext:"
run gcc -shared -o $W/libabs64_strict.so $W/abs64.o
echo "--- с -z notext:"
run gcc -shared -Wl,-z,notext -o $W/libabs_textrel.so $W/abs64.o
readelf -dW $W/libabs_textrel.so | grep -E "TEXTREL|FLAGS" 
echo "--- релокации .so (запись в .text правится загрузчиком при каждой загрузке):"
readelf -rW $W/libabs_textrel.so | grep -E "R_X86_64_RELATIVE|R_X86_64_64|Relocation section"
echo "--- права сегментов (LOAD с флагом W при TEXTREL: загрузчик временно делает код записываемым):"
readelf -lW $W/libabs_textrel.so | grep -E "LOAD|TEXTREL"
echo
echo "##### 6. Позиционно-независимая версия (rip-относительная адресация): nasm -DPIC_VERSION"
run nasm -f elf64 -DPIC_VERSION abs_addr.asm -o $W/pic.o
objdump -dr -M intel $W/pic.o | sed -n '/<get_value>/,$p'
readelf -rW $W/pic.o | sed -n '/\.rela\.text/,/^$/p'
run gcc -shared -o $W/libpic.so $W/pic.o
run gcc -pie -o $W/pic_pie abs_main.c $W/pic.o
run gcc -no-pie -o $W/pic_nopie abs_main.c $W/pic.o
run $W/pic_pie
run $W/pic_nopie
echo "--- у PIC-версии в .so TEXTREL нет:"
readelf -dW $W/libpic.so | grep -cE "TEXTREL" 
} > "$OUT/abs_addr.txt" 2>&1
echo "written $OUT/abs_addr.txt"
# Keep the textual evidence; remove transient object files and test binaries.
rm -f "$W"/*.o "$W"/*.so "$W"/abs_nopie "$W"/abs_pie "$W"/pic_nopie "$W"/pic_pie
