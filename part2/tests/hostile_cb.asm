; hostile_cb.asm — «враждебный» обратный вызов (тесты части 2, п. 4 задания).
;
; Проверяет всё, что System V ABI гарантирует вызываемой функции на входе:
;   * (RSP + 8) кратно 16 (стек выровнен вызывающим перед call);
;   * флаг направления DF сброшен;
;   * аргументы 64-битные и приходят в RDI, RSI, RDX (ctx проверяется по ctx->self).
; Затем портит всё, что ABI разрешает портить вызываемой функции:
;   RAX, RCX, RDX, RSI, RDI, R8-R11, XMM0-XMM15, флаги RFLAGS (кроме DF),
;   липкие биты состояния MXCSR, память ниже RSP (128 байт «красной зоны»).
; Callee-saved регистры (RBX, RBP, R12-R15), DF, управляющие биты MXCSR и x87 не трогает.

%include "lab_abi.inc"
%include "test_abi.inc"

bits 64
default rel

global hostile_progress:function (hostile_progress.end - hostile_progress)

section .text
align 16
hostile_progress:
    ; ---- проверки гарантий ABI на входе ----
    xor     r8d, r8d                    ; r8 = маска нарушений
    mov     rax, rsp
    and     eax, 15
    cmp     eax, 8                      ; на входе RSP = 16k + 8 (адрес возврата уже в стеке)
    je      .align_ok
    or      r8d, HV_STACK_ALIGN
.align_ok:
    pushfq
    pop     rax
    bt      rax, 10                     ; DF
    jnc     .df_ok
    or      r8d, HV_DF_SET
.df_ok:
    cmp     rdi, [rdi + HC_SELF]        ; ctx передан без изменений
    je      .ctx_ok
    or      r8d, HV_CTX_BAD
    or      [rdi + HC_VIOLATIONS], r8   ; ctx прочитан выше, значит запись в него допустима; лог не ведем
    jmp     .trash
.ctx_ok:
    or      [rdi + HC_VIOLATIONS], r8
    ; ---- лог вызова ----
    mov     rax, [rdi + HC_CALLS]
    cmp     rax, [rdi + HC_CAP]
    jb      .log
    or      qword [rdi + HC_VIOLATIONS], HV_LOG_FULL
    jmp     .count
.log:
    mov     rcx, [rdi + HC_DONE_LOG]
    mov     [rcx + rax*8], rsi          ; done
    mov     rcx, [rdi + HC_TOTAL_LOG]
    mov     [rcx + rax*8], rdx          ; total
.count:
    inc     qword [rdi + HC_CALLS]

    ; ---- порча всего, что разрешено ----
.trash:
    mov     rax, 0xBADC0FFEE0DDF00D
    mov     rcx, rax
    mov     rdx, rax
    mov     rsi, rax
    mov     rdi, rax
    mov     r8, rax
    mov     r9, rax
    mov     r10, rax
    mov     r11, rax
    movq    xmm0, rax
    punpcklqdq xmm0, xmm0
%assign i 1
%rep 15
    movdqa  xmm %+ i, xmm0
%assign i i + 1
%endrep
%assign i 1
%rep 16
    mov     [rsp - 8*i], rax            ; память ниже RSP — красная зона вызываемой функции
%assign i i + 1
%endrep
    stmxcsr [rsp - 16]
    or      dword [rsp - 16], 0x3F     ; липкие биты исключений SSE (разрешено портить)
    ldmxcsr [rsp - 16]
    stc                                 ; произвольные флаги
    sbb     rax, rax
    or      al, 0x81
    ret
.end:

section .note.GNU-stack noalloc noexec nowrite progbits
