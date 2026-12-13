/* Подмена lab_validate через LD_PRELOAD: показывает, зачем вызов внутри .so идет через PLT. */
#include "lab.h"
int lab_validate(const lab_matrix_t *m, size_t *n_out)
{
    (void)m; (void)n_out;
    return LAB_EBADARG;   /* «чужая» реализация */
}
