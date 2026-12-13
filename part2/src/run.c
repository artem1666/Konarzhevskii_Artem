#include <stdio.h>
#include <time.h>
#include <unistd.h>
#include "run.h"

lab_result_t run_impl(impl_t impl, const lab_matrix_t *m, lab_progress_fn cb, void *ctx)
{
    switch (impl) {
    case IMPL_ASM:        return lab_transpose(m, cb, ctx);
    case IMPL_INLINE:     return lab_transpose_inline(m, cb, ctx);
    case IMPL_REF_MANUAL: return lab_ref_transpose_manual(m);
    case IMPL_REF_VLA:    return lab_ref_transpose_vla(m);
    }
    lab_result_t r = { LAB_EBADARG, 0 };
    return r;
}

void print_progress(void *ctx, size_t done, size_t total)
{
    fprintf((FILE *)ctx, "progress: %zu/%zu\n", done, total);
}

uint64_t seed_from_time(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    return ((uint64_t)ts.tv_sec << 32) ^ (uint64_t)ts.tv_nsec ^ ((uint64_t)getpid() << 20);
}
