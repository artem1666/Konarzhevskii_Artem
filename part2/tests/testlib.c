#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "testlib.h"

test_cfg_t g_cfg;
static char cur_name[256];
static int  cur_failed, nfail_msgs;
static int  total, failed;

void t_begin(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(cur_name, sizeof cur_name, fmt, ap);
    va_end(ap);
    cur_failed = 0;
    nfail_msgs = 0;
}

void t_fail(const char *fmt, ...)
{
    if (nfail_msgs++ == 0)
        printf("[FAIL] %s\n", cur_name);
    cur_failed = 1;
    if (nfail_msgs <= 5) {
        va_list ap;
        va_start(ap, fmt);
        printf("         ");
        vprintf(fmt, ap);
        printf("\n");
        va_end(ap);
    }
}

void t_end(void)
{
    total++;
    if (cur_failed)
        failed++;
    else
        printf("[ OK ] %s\n", cur_name);
    fflush(stdout);
}

int t_failed_total(void) { return failed; }
int t_count_total(void) { return total; }

/* ---- общие помощники ---- */
static lab_result_t w_asm(const lab_matrix_t *m, lab_progress_fn cb, void *ctx) { return lab_transpose(m, cb, ctx); }
static lab_result_t w_inl(const lab_matrix_t *m, lab_progress_fn cb, void *ctx) { return lab_transpose_inline(m, cb, ctx); }
static lab_result_t w_man(const lab_matrix_t *m, lab_progress_fn cb, void *ctx) { (void)cb; (void)ctx; return lab_ref_transpose_manual(m); }
static lab_result_t w_vla(const lab_matrix_t *m, lab_progress_fn cb, void *ctx) { (void)cb; (void)ctx; return lab_ref_transpose_vla(m); }

const impl_t_ g_impls[] = {
    { "asm",        w_asm, 1 },
    { "inline",     w_inl, 1 },
    { "ref-manual", w_man, 0 },
    { "ref-vla",    w_vla, 0 },
};
const size_t g_nimpls = sizeof g_impls / sizeof g_impls[0];

lab_matrix_t make_mat(uint32_t tag, size_t rows, size_t cols, int32_t *data)
{
    lab_matrix_t m;
    memset(&m, 0xA5, sizeof m);      /* мусор в том числе в байтах выравнивания (+4..+7) */
    m.tag = tag;
    m.rows = rows;
    m.cols = cols;
    m.data = data;
    return m;
}

void oracle_transpose(const int32_t *in, int32_t *out, size_t n)
{
    for (size_t i = 0; i < n; i++)
        for (size_t j = 0; j < n; j++)
            out[j * n + i] = in[i * n + j];
}

int oracle_status(const lab_matrix_t *m)
{
    if (m == NULL || m->tag != 13u || m->rows != m->cols)
        return LAB_EBADARG;
    if (m->rows == 0)
        return LAB_OK;
    if (m->data == NULL)
        return LAB_EBADARG;
    unsigned __int128 bytes = (unsigned __int128)m->rows * m->rows * 4u;
    return bytes > (unsigned __int128)UINT64_MAX ? LAB_EOVERFLOW : LAB_OK;
}
