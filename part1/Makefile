NASM  = nasm
LD    = ld
SEED ?= 0x1234ABCD
NFLAGS = -f elf64 -g -F dwarf -DSEED=$(SEED)
LFLAGS = -static -no-pie -z noexecstack -z noseparate-code --fatal-warnings

all: lab1 lab1_self

lab1.o: lab1.asm
	$(NASM) $(NFLAGS) $< -o $@
lab1_self.o: lab1.asm
	$(NASM) $(NFLAGS) -DSELFTEST $< -o $@
lab1: lab1.o
	$(LD) $(LFLAGS) $< -o $@
lab1_self: lab1_self.o
	$(LD) $(LFLAGS) $< -o $@

# обычный запуск и самопроверка: результат определяется кодом возврата
test: all
	./lab1 && echo "normal run: OK"
	./lab1_self && echo "selftest: mismatches = 0"

# внешняя проверка через gdb (без пересборки подставляет входные данные)
check: lab1
	python3 check_gdb.py ./lab1

# метрики: размер кода и число выполненных инструкций
metrics: lab1
	python3 metrics.py ./lab1 solve_base solve_mod

# сравнение с GCC и Clang
cc:
	./cc_compare.sh

evidence:
	./opt_evidence.sh

results: lab1
	./results.sh

clean:
	rm -rf *.o lab1 lab1_self ref_* listings results

.PHONY: all test check metrics cc evidence results clean
