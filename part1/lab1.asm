; Практическая работа №1, часть 1. Вариант 13, модификатор A (branchless).
; Задача: дано двойное слово; найти максимальное число идущих подряд нулей
; в его 32-битной записи (ведущие нули тоже считаются: 0 -> 32, 0xFFFFFFFF -> 0).
; NASM, синтаксис Intel, Linux x86-64, без libc, статическая компоновка без PIE.
;
; Соглашение для solve_base / solve_mod (внутреннее, не System V):
;   вход:  EDI = двойное слово
;   выход: AL  = ответ (0..32)
;   портятся: RAX, RCX, RDX (solve_mod ещё R8). EDI и остальные регистры сохраняются.
; Режим самопроверки: nasm -DSELFTEST. Зерно ГПСЧ: nasm -DSEED=число (не 0).

%ifndef SEED
  %define SEED 0x1234ABCD
%endif
%if SEED == 0
  %error "SEED must not be 0"
%endif

default rel

global _start
global input:data 4
global res_base:data 1
global res_mod:data 1
global ok:data 1
global mismatches:data 8
global seed:data 4
global done
global solve_base:function (solve_base.end - solve_base)
global solve_mod:function (solve_mod.end - solve_mod)

section .data
input:      dd 0x00F0F00F          ; входные данные (на защите могут попросить изменить)
seed:       dd SEED
mismatches: dq 0

section .bss
res_base:   resb 1                 ; ответ <= 32 -> хватает 1 байта
res_mod:    resb 1
ok:         resb 1

section .text

; ---------- базовая реализация: прямой перебор 32 бит ----------
solve_base:
    xor eax, eax            ; best = 0
    xor edx, edx            ; cur  = 0
    xor ecx, ecx            ; i    = 0
.next:
    bt  edi, ecx            ; CF = бит номер i
    jc  .one
    inc edx                 ; ноль: cur++
    cmp edx, eax
    jbe .cont
    mov eax, edx            ; best = max(best, cur)
    jmp .cont
.one:
    xor edx, edx            ; единица: cur = 0
.cont:
    inc ecx
    cmp ecx, 32
    jb  .next
    ret
.end:

; ---------- модифицированная: branchless (модификатор A) ----------
; y = ~x: нули x стали единицами. Серия единиц длины L исчезает ровно за L
; шагов y &= y<<1 (каждый шаг укорачивает каждую серию на 1). Значит ответ =
; число шагов, на которых y != 0. Цикл всегда 32 итерации (не зависит от данных),
; условных переходов по данным нет: признак y != 0 берём из флага CF.
solve_mod:
    mov edx, edi
    not edx                 ; y = ~x
    xor eax, eax            ; r = 0
    mov ecx, 32             ; фиксированное число итераций
.loop:
    cmp edx, 1              ; CF = 1  <=>  y == 0 (беззнаково y < 1)
    cmc                     ; CF = 1  <=>  y != 0
    adc eax, 0              ; r += (y != 0)
    mov r8d, edx
    add r8d, r8d            ; y << 1 (старший бит уходит)
    and edx, r8d            ; y &= y << 1
    loop .loop              ; счетчик ECX, флаги не трогает
    ret
.end:

%ifdef SELFTEST
; ---------- ГПСЧ xorshift32 (зерно в seed, не 0) ----------
; выход: EAX; портит EDX
rng:
    mov eax, [seed]
    mov edx, eax
    shl edx, 13
    xor eax, edx
    mov edx, eax
    shr edx, 17
    xor eax, edx
    mov edx, eax
    shl edx, 5
    xor eax, edx
    mov [seed], eax
    ret

; сравнить обе реализации на EDI, при расхождении mismatches++
check_one:
    push rbx
    call solve_base
    mov  bl, al
    call solve_mod
    cmp  al, bl
    je   .same
    inc  qword [mismatches]
.same:
    pop  rbx
    ret

; граничные значения, генерируются макросами ассемблера
section .rodata
boundary:
    dd 0, 0xFFFFFFFF, 0x55555555, 0xAAAAAAAA, 0x0F0F0F0F, 0xF0F0F0F0
    dd 0x00FF00FF, 0xFF00FF00, 0x80000001, 0x7FFFFFFF, 0x80000000, 0x00000001
%assign i 0
%rep 32
    dd 1 << i                           ; ровно один бит
    dd (~(1 << i)) & 0xFFFFFFFF         ; все, кроме одного бита
%assign i i + 1
%endrep
%assign i 1
%rep 31
    dd (1 << i) - 1                     ; серия из i единиц снизу
    dd (~((1 << i) - 1)) & 0xFFFFFFFF   ; серия из i нулей снизу
%assign i i + 1
%endrep
boundary_end:

section .text
run_selftest:
    lea  rsi, [rel boundary]
.b:
    mov  edi, [rsi]
    push rsi
    call check_one
    pop  rsi
    add  rsi, 4
    lea  rax, [rel boundary_end]
    cmp  rsi, rax
    jb   .b
    mov  r12d, 1000000      ; 10^6 псевдослучайных входов
.r:
    call rng
    mov  edi, eax
    call check_one
    dec  r12d
    jnz  .r
    ret
%endif

_start:
    mov  edi, [input]
    call solve_base
    mov  [res_base], al
    mov  edi, [input]
    call solve_mod
    mov  [res_mod], al
    cmp  al, [res_base]
    sete byte [ok]
%ifdef SELFTEST
    call run_selftest
    xor  edi, edi
    cmp  qword [mismatches], 0
    setne dil               ; код 0 <=> mismatches == 0
%else
    xor  edi, edi
    cmp  byte [ok], 1
    setne dil               ; код 0 <=> ok == 1
%endif
    mov  eax, 60            ; sys_exit
done:
    syscall

section .note.GNU-stack noalloc noexec nowrite progbits
