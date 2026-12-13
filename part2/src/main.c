/*
 * main.c — только оркестровка: разбор аргументов, выделение, заполнение, вызов, печать.
 * Вычислений здесь нет: транспонирование — в lab_transpose.asm (или в эталоне/вставке при --impl),
 * ГПСЧ — rng.c, разбор — cli.c, размеры и память — matrix.c.
 */
#include <stdio.h>
#include <stdlib.h>
#include "lab.h"
#include "cli.h"
#include "matrix.h"
#include "run.h"

int main(int argc, char **argv)
{
    cli_opts_t o;
    char err[160];
    if (cli_parse(argc, argv, &o, err, sizeof err) != 0) {
        fprintf(stderr, "lab2: %s\n", err);
        cli_usage(stderr);
        return 2;
    }
    if (o.help) {
        cli_usage(stdout);
        return 0;
    }

    uint64_t seed = o.has_seed ? o.seed : seed_from_time();
    printf("seed: %llu%s\n", (unsigned long long)seed, o.has_seed ? "" : " (from time)");
    printf("n: %zu  range: [%d, %d]  impl: %s\n", o.n, o.min, o.max, impl_name(o.impl));

    int32_t *a;
    int st = matrix_alloc(o.n, &a);
    if (st == MAT_OVERFLOW) {
        fprintf(stderr, "lab2: matrix %zu x %zu: size in bytes overflows size_t\n", o.n, o.n);
        return 3;
    }
    if (st == MAT_NOMEM) {
        fprintf(stderr, "lab2: out of memory for %zu x %zu matrix\n", o.n, o.n);
        return 4;
    }

    lab_rng_t rng;
    rng_seed(&rng, seed);
    matrix_fill(a, o.n, &rng, o.min, o.max);
    if (!o.quiet) {
        printf("input:\n");
        matrix_print(stdout, a, o.n);
    }

    lab_matrix_t m = { LAB_TAG, o.n, o.n, a };
    lab_result_t r = run_impl(o.impl, &m, o.progress ? print_progress : NULL, stdout);

    if (!o.quiet && r.status == LAB_OK) {
        printf("output:\n");
        matrix_print(stdout, a, o.n);
    }
    printf("status: %s  swaps: %zu  checksum: 0x%016llx\n", lab_status_name(r.status), r.swaps,
           (unsigned long long)matrix_checksum(a, o.n));
    free(a);
    return r.status == LAB_OK ? 0 : 1;
}
