#ifndef LAB_RUN_H
#define LAB_RUN_H
#include "lab.h"
#include "cli.h"
lab_result_t run_impl(impl_t impl, const lab_matrix_t *m, lab_progress_fn cb, void *ctx);
void         print_progress(void *ctx, size_t done, size_t total); /* ctx = FILE* */
uint64_t     seed_from_time(void);
#endif
