; Эксперимент п. 7: абсолютная адресация данных против позиционно-независимой.
; Сборка: nasm -f elf64 [-DPIC_VERSION | -DABS64] abs_addr.asm
bits 64
global get_value:function (get_value.end - get_value)
section .data
var: dd 42
section .text
get_value:
%ifdef ABS64
    default abs
    mov     rax, var                ; 64-битный абсолютный адрес прямо в команде (movabs): R_X86_64_64 в .text
    mov     eax, [rax]
%elifdef PIC_VERSION
    default rel
    mov     eax, [rel var]          ; rip-относительная адресация: адрес = RIP + смещение, релокации в коде нет
%else
    default abs
    mov     eax, [var]              ; абсолютный 32-битный адрес в команде: R_X86_64_32 (и ее нужно править при загрузке)
%endif
    ret
.end:
section .note.GNU-stack noalloc noexec nowrite progbits
