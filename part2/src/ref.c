/* ref.c — эталон на C: две формы одного и того же цикла (задание варианта 13). */
#include "lab.h"

int lab_validate_c(const lab_matrix_t *m, size_t *n_out)
{
    if (m == NULL || m->tag != LAB_TAG || m->rows != m->cols)
        return LAB_EBADARG;
    size_t n = m->rows;
    if (n != 0) {
        if (m->data == NULL)
            return LAB_EBADARG;
        size_t nn, bytes;
        if (__builtin_mul_overflow(n, n, &nn) || __builtin_mul_overflow(nn, (size_t)4, &bytes))
            return LAB_EOVERFLOW;
    }
    if (n_out != NULL)
        *n_out = n;
    return LAB_OK;
}

/* Форма 1: ручное вычисление индекса i*n + j. */
void lab_ref_kernel_manual(size_t n, int32_t *a)
{
    for (size_t i = 0; i < n; i++) {
        for (size_t j = i + 1; j < n; j++) {
            int32_t t = a[i * n + j];
            a[i * n + j] = a[j * n + i];
            a[j * n + i] = t;
        }
    }
}

/* Форма 2: указатель на массив переменной длины (VLA). */
void lab_ref_kernel_vla(size_t n, int32_t (*a)[n])
{
    for (size_t i = 0; i < n; i++) {
        for (size_t j = i + 1; j < n; j++) {
            int32_t t = a[i][j];
            a[i][j] = a[j][i];
            a[j][i] = t;
        }
    }
}

static lab_result_t finish(size_t n, int status)
{
    lab_result_t r = { status, 0 };
    if (status == LAB_OK)
        r.swaps = n * (n - 1) / 2; /* n(n-1) < 2^62, не переполняется; при n = 0 даёт 0 */
    return r;
}

lab_result_t lab_ref_transpose_manual(const lab_matrix_t *m)
{
    size_t n = 0;
    int st = lab_validate_c(m, &n);
    if (st == LAB_OK)
        lab_ref_kernel_manual(n, m->data);
    return finish(n, st);
}

lab_result_t lab_ref_transpose_vla(const lab_matrix_t *m)
{
    size_t n = 0;
    int st = lab_validate_c(m, &n);
    if (st == LAB_OK && n != 0)
        lab_ref_kernel_vla(n, (int32_t (*)[n])m->data);
    return finish(n, st);
}
