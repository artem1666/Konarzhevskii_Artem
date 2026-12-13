; abi_wrapper.asm — тестовая обертка для проверки правил ABI вызываемой функции (C -> asm).
;
;   lab_result_t abi_call(lab_fn_t fn /*rdi*/, const lab_matrix_t *m /*rsi*/,
;                         lab_progress_fn cb /*rdx*/, void *ctx /*rcx*/, abi_report_t *rep /*r8*/);
;
; Обертка создает условия, в которых нарушения правил проявляются:
;   * кладет различные «часовые» в RBX, RBP, R12-R15 (callee-saved);
;   * ставит нестандартные управляющие слова MXCSR (округление) и x87 (округление);
;   * сбрасывает DF и выравнивает RSP на 16 перед call.
; После возврата сравнивает все это и записывает маску нарушений в rep (AV_*).
; Результат fn (RAX:RDX — структура lab_result_t) возвращается без изменений.

%include "lab_abi.inc"
%include "test_abi.inc"

bits 64
default rel

global abi_call:function (abi_call.end - abi_call)
global bad_clobber_rbx:function (bad_clobber_rbx.end - bad_clobber_rbx)
global bad_clobber_r12:function (bad_clobber_r12.end - bad_clobber_r12)
global bad_set_df:function (bad_set_df.end - bad_set_df)
global bad_change_mxcsr:function (bad_change_mxcsr.end - bad_change_mxcsr)
global bad_change_fpucw:function (bad_change_fpucw.end - bad_change_fpucw)
global bad_misaligned_call:function (bad_misaligned_call.end - bad_misaligned_call)

section .text

; Кадр обертки (после 6 push и sub 40): [rsp+0] mxcsr до, [rsp+4] fpucw до,
; [rsp+8] rep, [rsp+16] rsp перед call, [rsp+24] mxcsr/fpucw после, [rsp+32] резерв.
align 16
abi_call:
    push    rbp
    push    rbx
    push    r12
    push    r13
    push    r14
    push    r15
    sub     rsp, 40                     ; RSP кратен 16 (8 + 48 + 40 = 96)

    mov     [rsp + 8], r8               ; rep
    mov     rax, rdi                    ; fn
    mov     rdi, rsi                    ; аргументы fn: m, cb, ctx
    mov     rsi, rdx
    mov     rdx, rcx

    ; нестандартные управляющие слова: округление к нулю (SSE) и округление вниз (x87)
    stmxcsr [rsp + 24]
    mov     ecx, [rsp + 24]
    and     ecx, ~0x6000
    or      ecx, 0x6000                 ; RC = 11 (к нулю)
    mov     [rsp + 0], ecx
    ldmxcsr [rsp + 0]
    fnstcw  [rsp + 28]
    movzx   ecx, word [rsp + 28]
    and     ecx, ~0x0C00
    or      ecx, 0x0400                 ; RC = 01 (вниз); биты точности PC valgrind не эмулирует
    mov     [rsp + 4], cx
    fldcw   [rsp + 4]

    ; «часовые»
    mov     rbx, 0x1111111111111111
    mov     rbp, 0x2222222222222222
    mov     r12, 0x3333333333333333
    mov     r13, 0x4444444444444444
    mov     r14, 0x5555555555555555
    mov     r15, 0x6666666666666666
    cld
    mov     [rsp + 16], rsp
    call    rax
    ; ---- сразу сохраняем результат fn, потом проверяем ----
    mov     rcx, [rsp + 8]              ; rep (в памяти кадра, RSP не менялся при корректном возврате)
    xor     r8d, r8d                    ; маска нарушений
    mov     r9, 0x1111111111111111
    cmp     rbx, r9
    je      .c1
    or      r8d, AV_RBX
.c1:
    mov     r9, 0x2222222222222222
    cmp     rbp, r9
    je      .c2
    or      r8d, AV_RBP
.c2:
    mov     r9, 0x3333333333333333
    cmp     r12, r9
    je      .c3
    or      r8d, AV_R12
.c3:
    mov     r9, 0x4444444444444444
    cmp     r13, r9
    je      .c4
    or      r8d, AV_R13
.c4:
    mov     r9, 0x5555555555555555
    cmp     r14, r9
    je      .c5
    or      r8d, AV_R14
.c5:
    mov     r9, 0x6666666666666666
    cmp     r15, r9
    je      .c6
    or      r8d, AV_R15
.c6:
    mov     r9, rsp
    cmp     r9, [rsp + 16]
    je      .c7
    or      r8d, AV_RSP
.c7:
    pushfq
    pop     r9
    bt      r9, 10                      ; DF
    jnc     .c8
    or      r8d, AV_DF
.c8:
    stmxcsr [rsp + 24]
    mov     r9d, [rsp + 24]
    xor     r9d, [rsp + 0]
    test    r9d, 0xFFC0                 ; управляющие биты (маски, RC, FTZ): липкие 0-5 игнорируем
    jz      .c9
    or      r8d, AV_MXCSR
.c9:
    fnstcw  [rsp + 28]
    movzx   r9d, word [rsp + 28]
    cmp     r9w, [rsp + 4]
    je      .c10
    or      r8d, AV_FPUCW
.c10:
    cld                                 ; bad_set_df оставляет DF = 1: не отдаём его в C
    mov     [rcx + AR_VIOLATIONS], r8
    mov     r9, [rsp + 16]
    mov     [rcx + AR_RSP_BEFORE], r9
    mov     [rcx + AR_RSP_AFTER], rsp

    ; восстановить стандартные управляющие слова, чтобы не влиять на остальные тесты
    mov     dword [rsp + 24], 0x1F80
    ldmxcsr [rsp + 24]
    mov     word [rsp + 28], 0x037F
    fldcw   [rsp + 28]

    add     rsp, 40
    pop     r15
    pop     r14
    pop     r13
    pop     r12
    pop     rbx
    pop     rbp
    ret
.end:

; ---------- заведомо неправильные «вызываемые» функции ----------
bad_clobber_rbx:
    mov     rbx, 0
    xor     eax, eax
    xor     edx, edx
    ret
.end:
bad_clobber_r12:
    mov     r12, 0
    xor     eax, eax
    xor     edx, edx
    ret
.end:
bad_set_df:
    std
    xor     eax, eax
    xor     edx, edx
    ret
.end:
bad_change_mxcsr:
    sub     rsp, 8
    stmxcsr [rsp]
    xor     dword [rsp], 0x2000         ; меняем бит округления
    ldmxcsr [rsp]
    add     rsp, 8
    xor     eax, eax
    xor     edx, edx
    ret
.end:
bad_change_fpucw:
    sub     rsp, 8
    fnstcw  [rsp]
    xor     word [rsp], 0x0400          ; меняем бит округления x87
    fldcw   [rsp]
    add     rsp, 8
    xor     eax, eax
    xor     edx, edx
    ret
.end:
; Вызывает cb (RSI) с невыровненным стеком: на входе RSP = 16k+8, call без sub rsp,8 -> в cb RSP = 16k.
bad_misaligned_call:
    mov     rax, rsi
    mov     rdi, rdx                    ; ctx
    xor     esi, esi
    xor     edx, edx
    call    rax
    xor     eax, eax
    xor     edx, edx
    ret
.end:

section .note.GNU-stack noalloc noexec nowrite progbits
