; lab_transpose.asm — основной ассемблерный модуль части 2 (вариант 13).
; Транспонирование квадратной матрицы int32_t на месте.
; NASM, синтаксис Intel, x86-64, System V AMD64 ABI, позиционно-независимый код
; (все обращения к данным через регистры и rip-относительную адресацию, вызовы — wrt ..plt).
; Только инструкции базового x86-64.
;
;   int          lab_validate (const lab_matrix_t *m, size_t *n_out);
;   lab_result_t lab_transpose(const lab_matrix_t *m, lab_progress_fn cb, void *ctx);
;
; Смещения полей и константы берутся из build/lab_abi.inc, который генерируется из lab.h.

%include "lab_abi.inc"

bits 64
default rel

; Видимость lab_validate: по умолчанию экспортируется как default (вызов из lab_transpose в
; разделяемой библиотеке идёт через PLT). Для эксперимента из п. 7 собирается и вариант
; с hidden: nasm -DVALIDATE_HIDDEN (NASM игнорирует видимость, если рядом указан размер символа,
; поэтому в экспериментальной сборке размер символа не задается).
%ifdef VALIDATE_HIDDEN
global lab_validate:function hidden
%else
global lab_validate:function (lab_validate.end - lab_validate)
%endif
global lab_transpose:function (lab_transpose.end - lab_transpose)

; lab_validate лежит в отдельной секции (как при -ffunction-sections). Иначе NASM разрешает вызов
; внутри одной секции без релокации (прямой call) и вызова через PLT получить нельзя.
section .text.lab_validate progbits alloc exec nowrite align=16

; -----------------------------------------------------------------------------
; int lab_validate(const lab_matrix_t *m /*rdi*/, size_t *n_out /*rsi*/)
; Читает только поля структуры; данные матрицы не трогает. Портит RAX, RCX, RDX.
; tag читается ровно 4 байта: соседние байты выравнивания (+4..+7) не читаются.
; -----------------------------------------------------------------------------
lab_validate:
    test    rdi, rdi
    jz      .bad
    cmp     dword [rdi + MAT_TAG], LAB_TAG
    jne     .bad
    mov     rax, [rdi + MAT_ROWS]
    cmp     rax, [rdi + MAT_COLS]
    jne     .bad                    ; только квадратные матрицы
    test    rax, rax
    jz      .ok                     ; n = 0: допустимо, data может быть NULL
    cmp     qword [rdi + MAT_DATA], 0
    je      .bad
    mov     rcx, rax                ; rcx = n
    mul     rax                     ; rdx:rax = n*n; CF = OF = 1, если rdx != 0
    jc      .ovf
    shr     rax, 62                 ; n*n*4 помещается в 64 бита  <=>  n*n < 2^62
    jnz     .ovf
    mov     rax, rcx                ; rax = n
.ok:
    test    rsi, rsi
    jz      .done
    mov     [rsi], rax              ; *n_out = n
.done:
    xor     eax, eax                ; LAB_OK
    ret
.bad:
    mov     eax, LAB_EBADARG
    ret
.ovf:
    mov     eax, LAB_EOVERFLOW
    ret
.end:

; -----------------------------------------------------------------------------
; Вызов обратного вызова (макрос: используется в двух местах).
; cb(ctx, done = 2*swaps, total). Перед call RSP выровнен на 16.
; -----------------------------------------------------------------------------
section .text
%macro REPORT 0
    mov     rax, [rsp + 16]         ; cb
    test    rax, rax
    jz      %%skip                  ; cb == NULL допустим
    mov     rdi, [rsp + 24]         ; ctx
    lea     rsi, [rbx + rbx]        ; done = 2 * swaps (элементов перемещено)
    mov     rdx, [rsp + 32]         ; total = n*(n-1)
    call    rax
%%skip:
%endmacro

; -----------------------------------------------------------------------------
; lab_result_t lab_transpose(const lab_matrix_t *m /*rdi*/, cb /*rsi*/, ctx /*rdx*/)
; Возврат: RAX = status (EAX), RDX = swaps (структура 16 байт, два INTEGER-восьмибайта).
;
; Регистры между вызовами cb (все callee-saved, поэтому cb может портить остальные):
;   RBX = swaps (обменянных пар), RBP = budget (пар до следующего cb),
;   R12 = шаг столбца в байтах (4n), R13 = p = &a[i][j], R14 = q = &a[j][i],
;   R15 = rem (сколько пар осталось в строке i).
; Кадр (56 байт): [rsp+0] n, [rsp+8] i, [rsp+16] cb, [rsp+24] ctx,
;                 [rsp+32] total, [rsp+40] d = &a[i][i], [rsp+48] m.
; Выравнивание: на входе RSP = 16k+8; 6 push (48) и sub 56 дают RSP кратный 16.
; Красная зона не используется (внутри есть call).
; -----------------------------------------------------------------------------
align 16
lab_transpose:
    push    rbp
    push    rbx
    push    r12
    push    r13
    push    r14
    push    r15
    sub     rsp, 56

    mov     [rsp + 16], rsi         ; cb
    mov     [rsp + 24], rdx         ; ctx
    mov     [rsp + 48], rdi         ; m
    lea     rsi, [rsp + 0]          ; &n
    call    lab_validate wrt ..plt  ; rdi = m уже на месте
    test    eax, eax
    jnz     .fail                   ; статус ошибки уже в EAX, данные и cb не трогаем

    mov     rax, [rsp + 48]
    mov     rax, [rax + MAT_DATA]
    mov     [rsp + 40], rax         ; d = &a[0][0] (при n = 0 может быть NULL, не используется)
    mov     rcx, [rsp + 0]          ; n
    mov     rax, rcx
    dec     rax
    imul    rax, rcx                ; total = n*(n-1) (n < 2^31, не переполняется; n = 0 даёт 0)
    mov     [rsp + 32], rax
    xor     ebx, ebx                ; swaps = 0
    mov     ebp, LAB_P / 2          ; budget: LAB_P элементов = LAB_P/2 пар
    mov     r12, rcx
    shl     r12, 2                  ; stride = 4n байт
    mov     qword [rsp + 8], 0      ; i = 0

.row:
    mov     rax, [rsp + 0]          ; n
    mov     rcx, [rsp + 8]          ; i
    lea     rdx, [rcx + 1]
    cmp     rdx, rax                ; i+1 >= n (беззнаково) <=> i >= n-1: работа закончена
    jae     .finish                 ; (при n = 0 и n = 1 сюда же при i = 0)
    sub     rax, rdx
    mov     r15, rax                ; rem = n - 1 - i
    mov     r13, [rsp + 40]         ; d
    lea     r14, [r13 + r12]        ; q = &a[i+1][i]
    add     r13, 4                  ; p = &a[i][i+1]

.chunk:
    test    r15, r15
    jz      .next_row
    mov     rcx, r15
    cmp     rcx, rbp
    cmova   rcx, rbp                ; k = min(rem, budget)
    sub     r15, rcx
    sub     rbp, rcx
    add     rbx, rcx
.swap:
    mov     eax, [r13]              ; a[i][j]
    mov     edx, [r14]              ; a[j][i]
    mov     [r13], edx
    mov     [r14], eax
    add     r13, 4                  ; j++ : следующий элемент строки
    add     r14, r12                ;       следующий элемент столбца
    dec     rcx
    jnz     .swap
    test    rbp, rbp
    jnz     .chunk
    REPORT                          ; budget исчерпан
    mov     ebp, LAB_P / 2
    jmp     .chunk

.next_row:
    mov     rax, [rsp + 40]
    add     rax, r12
    add     rax, 4                  ; d += 4n + 4: &a[i+1][i+1]
    mov     [rsp + 40], rax
    inc     qword [rsp + 8]
    jmp     .row

.finish:
    REPORT                          ; последний вызов: done == total
    mov     rdx, rbx                ; swaps
    xor     eax, eax                ; LAB_OK
    jmp     .ret
.fail:
    xor     edx, edx                ; swaps = 0
.ret:
    add     rsp, 56
    pop     r15
    pop     r14
    pop     r13
    pop     r12
    pop     rbx
    pop     rbp
    ret
.end:

section .note.GNU-stack noalloc noexec nowrite progbits
