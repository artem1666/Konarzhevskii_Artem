/* Бенчмарк транспонирования: asm / inline / ref-manual / ref-vla. Вывод CSV: impl,n,rep,ns.
 * Транспонирование дважды дает исходную матрицу, поэтому матрицу между повторами не перезаполняем.
 * Прогрев: WARM запусков не учитываются. Таймер: CLOCK_MONOTONIC. Колбэк = NULL. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "lab.h"
#include "matrix.h"
#include "rng.h"

static double now_ns(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e9 + t.tv_nsec; }
typedef lab_result_t (*fn_t)(const lab_matrix_t *, lab_progress_fn, void *);
static lab_result_t f_asm(const lab_matrix_t *m, lab_progress_fn cb, void *c)    { return lab_transpose(m, cb, c); }
static lab_result_t f_inl(const lab_matrix_t *m, lab_progress_fn cb, void *c)    { return lab_transpose_inline(m, cb, c); }
static lab_result_t f_man(const lab_matrix_t *m, lab_progress_fn cb, void *c)    { (void)cb; (void)c; return lab_ref_transpose_manual(m); }
static lab_result_t f_vla(const lab_matrix_t *m, lab_progress_fn cb, void *c)    { (void)cb; (void)c; return lab_ref_transpose_vla(m); }

int main(int argc, char **argv)
{
    size_t reps = 15, warm = 3;
    if (argc < 2) { fprintf(stderr, "usage: bench N [reps]\n"); return 2; }
    size_t n = strtoull(argv[1], 0, 10);
    if (argc > 2) reps = strtoull(argv[2], 0, 10);
    if (argc > 3) warm = strtoull(argv[3], 0, 10);
    struct { const char *name; fn_t f; } impls[] = {{"asm", f_asm}, {"inline", f_inl}, {"ref-manual", f_man}, {"ref-vla", f_vla}};
    int32_t *a;
    if (matrix_alloc(n, &a) != 0) { fprintf(stderr, "alloc failed\n"); return 4; }
    lab_rng_t r; rng_seed(&r, 13);
    matrix_fill(a, n, &r, INT32_MIN, INT32_MAX);
    lab_matrix_t m = { .tag = LAB_TAG, .rows = n, .cols = n, .data = a };
    uint64_t c0 = matrix_checksum(a, n);
    for (size_t k = 0; k < 4; k++) {
        for (size_t w = 0; w < warm; w++) impls[k].f(&m, 0, 0);
        for (size_t i = 0; i < reps; i++) {
            double t0 = now_ns();
            lab_result_t res = impls[k].f(&m, 0, 0);
            double t1 = now_ns();
            if (res.status != LAB_OK) { fprintf(stderr, "bad status\n"); return 1; }
            printf("%s,%zu,%zu,%.0f\n", impls[k].name, n, i, t1 - t0);
        }
    }
    /* число транспонирований на реализацию четно => матрица должна совпасть с исходной */
    if ((warm + reps) % 2 == 0 && matrix_checksum(a, n) != c0) { fprintf(stderr, "checksum mismatch\n"); return 1; }
    return 0;
}
