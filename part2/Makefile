# Часть 2, вариант 13. Цели: all, test, clean (+ test-san, valgrind, test-all, results, check-style).
CC      = gcc
NASM    ?= nasm
AR      ?= ar
BUILD   := build
CFLAGS  ?= -O2 -g
CSTD    := -std=gnu11 -D_GNU_SOURCE -masm=intel -Wall -Wextra -Iinclude -Isrc
NFLAGS  := -f elf64 -g -F dwarf -I$(BUILD)/
LIBSRC  := src/lab_transpose.asm
CSRC    := src/cli.c src/matrix.c src/ref.c src/rng.c src/run.c src/status.c src/transpose_inline.c
COBJ    := $(CSRC:src/%.c=$(BUILD)/%.o)

all: $(BUILD)/lab2 $(BUILD)/lab2_shared $(BUILD)/test_static $(BUILD)/test_shared

# --- генерация смещений для ассемблера из lab.h ---
$(BUILD)/gen_abi: gen/gen_abi.c include/lab.h | $(BUILD)
	$(CC) $(CSTD) $< -o $@
$(BUILD)/lab_abi.inc: $(BUILD)/gen_abi
	$< > $@

# --- ассемблерный модуль: объект, статическая и разделяемая библиотеки (PIC) ---
$(BUILD)/lab_transpose.o: $(LIBSRC) $(BUILD)/lab_abi.inc
	$(NASM) $(NFLAGS) $< -o $@
$(BUILD)/liblabtr.a: $(BUILD)/lab_transpose.o
	rm -f $@ && $(AR) rcs $@ $<
$(BUILD)/liblabtr.so: $(BUILD)/lab_transpose.o
	$(CC) -shared -Wl,-z,noexecstack -Wl,-z,relro -Wl,-z,now -Wl,-soname,liblabtr.so -o $@ $<

# --- C-часть ---
$(BUILD)/%.o: src/%.c $(wildcard include/*.h src/*.h) | $(BUILD)
	$(CC) $(CSTD) $(CFLAGS) -c $< -o $@

# --- программа: со статической и с разделяемой библиотекой ---
$(BUILD)/lab2: $(BUILD)/main.o $(COBJ) $(BUILD)/liblabtr.a
	$(CC) -Wl,-z,noexecstack -o $@ $(BUILD)/main.o $(COBJ) $(BUILD)/liblabtr.a
$(BUILD)/lab2_shared: $(BUILD)/main.o $(COBJ) $(BUILD)/liblabtr.so
	$(CC) -Wl,-z,noexecstack -o $@ $(BUILD)/main.o $(COBJ) -L$(BUILD) -llabtr -Wl,-rpath,'$$ORIGIN'

# --- тесты ---
TESTSRC := $(wildcard tests/*.c)
TESTASM := tests/abi_wrapper.asm tests/hostile_cb.asm
TESTOBJ := $(TESTSRC:tests/%.c=$(BUILD)/t_%.o) $(TESTASM:tests/%.asm=$(BUILD)/ta_%.o)
$(BUILD)/t_%.o: tests/%.c $(wildcard include/*.h src/*.h tests/*.h) | $(BUILD)
	$(CC) $(CSTD) $(CFLAGS) -c $< -o $@
$(BUILD)/gen_test_abi: gen/gen_test_abi.c tests/hostile.h include/lab.h | $(BUILD)
	$(CC) $(CSTD) $< -o $@
$(BUILD)/test_abi.inc: $(BUILD)/gen_test_abi
	$< > $@
$(BUILD)/ta_%.o: tests/%.asm $(BUILD)/lab_abi.inc $(BUILD)/test_abi.inc
	$(NASM) $(NFLAGS) $< -o $@
TESTCOMMON := $(filter-out $(BUILD)/cli.o,$(COBJ)) $(BUILD)/cli.o $(TESTOBJ)
$(BUILD)/test_static: $(TESTCOMMON) $(BUILD)/liblabtr.a
	$(CC) -Wl,-z,noexecstack -o $@ $(TESTCOMMON) $(BUILD)/liblabtr.a
$(BUILD)/test_shared: $(TESTCOMMON) $(BUILD)/liblabtr.so
	$(CC) -Wl,-z,noexecstack -o $@ $(TESTCOMMON) -L$(BUILD) -llabtr -Wl,-rpath,'$$ORIGIN'

test: all
	@echo "=== tests with STATIC library ==="
	$(BUILD)/test_static --prog $(BUILD)/lab2
	@echo "=== tests with SHARED library ==="
	$(BUILD)/test_shared --prog $(BUILD)/lab2_shared

# --- санитайзеры для C-части (ассемблерный модуль они не видят) ---
SANFLAGS := -fsanitize=address,undefined -fno-omit-frame-pointer -O1 -g
test-san: $(BUILD)/lab_transpose.o $(BUILD)/liblabtr.a
	mkdir -p $(BUILD)/san
	for f in $(CSRC) src/main.c $(TESTSRC); do \
	  $(CC) $(CSTD) $(SANFLAGS) -c $$f -o $(BUILD)/san/$$(basename $$f .c).o || exit 1; done
	for f in $(TESTASM); do $(NASM) $(NFLAGS) $$f -o $(BUILD)/san/$$(basename $$f .asm).o || exit 1; done
	$(CC) $(SANFLAGS) -Wl,-z,noexecstack -o $(BUILD)/san/lab2 $(BUILD)/san/main.o $(addprefix $(BUILD)/san/,$(notdir $(CSRC:.c=.o))) $(BUILD)/liblabtr.a
	$(CC) $(SANFLAGS) -Wl,-z,noexecstack -o $(BUILD)/san/test $$(ls $(BUILD)/san/*.o | grep -v '/main\.o$$') $(BUILD)/liblabtr.a
	ASAN_OPTIONS=handle_segv=0 $(BUILD)/san/test --prog $(BUILD)/san/lab2 --no-oom

# --- valgrind: ошибки памяти на уровне машинного кода (включая ассемблерный модуль) ---
valgrind: all
	valgrind -q --error-exitcode=99 --leak-check=full $(BUILD)/test_static --quick --no-prog --no-guard

test-all: test test-san valgrind

# --- проверка: запрещенные инструкции, неисполняемый стек ---
check-style: all
	./scripts/check_forbidden.sh $(BUILD)/lab_transpose.o
	./scripts/check_stack.sh $(BUILD)/lab2 $(BUILD)/lab2_shared $(BUILD)/liblabtr.so

results: all
	./scripts/results.sh

$(BUILD):
	mkdir -p $(BUILD)

clean:
	rm -rf $(BUILD) results

.PHONY: all test test-san valgrind test-all check-style results clean
