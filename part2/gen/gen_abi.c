/*
 * gen_abi.c — генерирует build/lab_abi.inc для ассемблера прямо из lab.h.
 * Так смещения полей структуры в NASM не задаются «руками»: они берутся из того же
 * объявления, которое видит компилятор C (offsetof/sizeof), и совпадают с ним по построению.
 */
#include <stdio.h>
#include <stddef.h>
#include "lab.h"

int main(void)
{
    printf("; Сгенерировано gen/gen_abi.c из include/lab.h. Не редактировать.\n");
    printf("%%define LAB_TAG        %u\n", LAB_TAG);
    printf("%%define LAB_P          %u\n", LAB_P);
    printf("%%define LAB_OK         %d\n", LAB_OK);
    printf("%%define LAB_EEMPTY     %d\n", LAB_EEMPTY);
    printf("%%define LAB_EOVERFLOW  %d\n", LAB_EOVERFLOW);
    printf("%%define LAB_EBADARG    %d\n", LAB_EBADARG);
    printf("%%define MAT_SIZEOF     %zu\n", sizeof(lab_matrix_t));
    printf("%%define MAT_TAG        %zu\n", offsetof(lab_matrix_t, tag));
    printf("%%define MAT_ROWS       %zu\n", offsetof(lab_matrix_t, rows));
    printf("%%define MAT_COLS       %zu\n", offsetof(lab_matrix_t, cols));
    printf("%%define MAT_DATA       %zu\n", offsetof(lab_matrix_t, data));
    printf("%%define RES_SIZEOF     %zu\n", sizeof(lab_result_t));
    printf("%%define RES_STATUS     %zu\n", offsetof(lab_result_t, status));
    printf("%%define RES_SWAPS      %zu\n", offsetof(lab_result_t, swaps));
    return 0;
}
