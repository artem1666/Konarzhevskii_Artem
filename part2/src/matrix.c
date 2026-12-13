#include <stdlib.h>
#include "matrix.h"

int matrix_alloc(size_t n, int32_t **out)
{
    size_t nn, bytes;
    *out = NULL;
    if (__builtin_mul_overflow(n, n, &nn) || __builtin_mul_overflow(nn, sizeof(int32_t), &bytes))
        return MAT_OVERFLOW;
    if (bytes == 0)
        return MAT_OK;
    *out = malloc(bytes);
    return *out != NULL ? MAT_OK : MAT_NOMEM;
}

void matrix_fill(int32_t *a, size_t n, lab_rng_t *rng, int32_t lo, int32_t hi)
{
    size_t nn = n * n; /* уже проверено matrix_alloc */
    for (size_t k = 0; k < nn; k++)
        a[k] = rng_range_i32(rng, lo, hi);
}

void matrix_print(FILE *f, const int32_t *a, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        for (size_t j = 0; j < n; j++)
            fprintf(f, j ? " %d" : "%d", a[i * n + j]);
        fputc('\n', f);
    }
}

uint64_t matrix_checksum(const int32_t *a, size_t n)
{
    uint64_t h = 1469598103934665603ull;
    const unsigned char *p = (const unsigned char *)a;
    size_t bytes = n * n * sizeof(int32_t);
    for (size_t k = 0; k < bytes; k++) {
        h ^= p[k];
        h *= 1099511628211ull;
    }
    return h;
}
