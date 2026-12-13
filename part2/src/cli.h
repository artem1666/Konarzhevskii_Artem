#ifndef LAB_CLI_H
#define LAB_CLI_H
#include <stddef.h>
#include <stdint.h>

typedef enum { IMPL_ASM, IMPL_INLINE, IMPL_REF_MANUAL, IMPL_REF_VLA } impl_t;

typedef struct cli_opts {
    size_t   n;          /* порядок матрицы */
    int      has_seed;
    uint64_t seed;
    int32_t  min, max;   /* диапазон значений */
    impl_t   impl;
    int      quiet;      /* не печатать матрицы */
    int      progress;   /* печатать вызовы обратного вызова */
    int      help;
} cli_opts_t;

/* 0 — успех; иначе в err записано сообщение. */
int cli_parse(int argc, char **argv, cli_opts_t *o, char *err, size_t errsz);
void cli_usage(void *file /* FILE* */);
const char *impl_name(impl_t i);
#endif
