/* test_abi.c — проверки ABI в обе стороны (п. 3 и 4 задания):
 *   C -> asm:  abi_call (обертка на ассемблере) проверяет, что lab_transpose не нарушает правила ABI;
 *   asm -> C:  hostile_progress (враждебный обратный вызов) проверяет гарантии ABI на входе
 *              и портит всё, что ABI разрешает портить; lab_transpose обязана продолжать работать верно.
 * Оба инструмента проверяются «тестом тестов»: заведомо неправильные функции должны ловиться. */
#include <stdlib.h>
#include <string.h>
#include "testlib.h"

static void ctx_init(hostile_ctx_t *c, size_t cap)
{
    memset(c, 0, sizeof *c);
    c->self = (uint64_t)(uintptr_t)c;
    c->cap = cap;
    c->done_log = calloc(cap, 8);
    c->total_log = calloc(cap, 8);
}

static void ctx_free(hostile_ctx_t *c)
{
    free(c->done_log);
    free(c->total_log);
}

static void run_hostile(const char *name, lab_fn_t fn, size_t n)
{
    t_begin("abi: %s, n = %zu: враждебный callback, обертка проверяет callee-saved/RSP/DF/MXCSR/x87", name, n);
    size_t cnt = n ? n * n : 1;
    int32_t *in = malloc(cnt * 4), *a = malloc(cnt * 4), *exp = malloc(cnt * 4);
    lab_rng_t g;
    rng_seed(&g, g_cfg.seed ^ n);
    for (size_t k = 0; k < n * n; k++)
        in[k] = a[k] = (int32_t)rng_next(&g);
    oracle_transpose(in, exp, n);

    hostile_ctx_t c;
    ctx_init(&c, 1024);
    abi_report_t rep = { 0xFFFF, 0, 0 };
    lab_matrix_t m = make_mat(LAB_TAG, n, n, n ? a : NULL);
    lab_result_t r = abi_call(fn, &m, hostile_progress, &c, &rep);

    CHECK_EQ_U(r.status, LAB_OK);
    CHECK_EQ_U(r.swaps, n * (n ? n - 1 : 0) / 2);
    CHECK(n == 0 || memcmp(a, exp, n * n * 4) == 0);         /* ответ верен, несмотря на порчу регистров в callback */
    CHECK_EQ_U(rep.violations, 0);                            /* ничего из callee-saved/RSP/DF/MXCSR/x87 не нарушено */
    CHECK_EQ_U(rep.rsp_before, rep.rsp_after);
    CHECK_EQ_U(c.violations, 0);                              /* на входе callback выполнены гарантии ABI */
    check_progress_log(c.done_log, c.total_log, c.calls, c.cap, n);
    ctx_free(&c);
    free(in); free(a); free(exp);
    t_end();
}

static void test_wrapper_and_hostile(void)
{
    static const size_t sizes[] = { 0, 1, 2, 3, 5, 64, 65, 90, 91, 200, 301 };
    for (int f = 0; f < 2; f++) {
        lab_fn_t fn = f == 0 ? lab_transpose : lab_transpose_inline;
        const char *nm = f == 0 ? "lab_transpose (asm)" : "lab_transpose_inline";
        for (size_t s = 0; s < sizeof sizes / sizeof sizes[0]; s++)
            run_hostile(nm, fn, sizes[s]);
    }

    t_begin("abi: cb == NULL и ошибочные аргументы через обертку: нарушений нет, callback не вызывается");
    int32_t a[9] = {1, 2, 3, 4, 5, 6, 7, 8, 9};
    hostile_ctx_t c;
    ctx_init(&c, 16);
    abi_report_t rep;
    lab_matrix_t m = make_mat(LAB_TAG, 3, 3, a);
    lab_result_t r = abi_call(lab_transpose, &m, NULL, NULL, &rep);
    CHECK_EQ_U(r.status, LAB_OK);
    CHECK_EQ_U(rep.violations, 0);
    lab_matrix_t bad = make_mat(LAB_TAG + 1, 3, 3, a);
    r = abi_call(lab_transpose, &bad, hostile_progress, &c, &rep);
    CHECK_EQ_U(r.status, LAB_EBADARG);
    CHECK_EQ_U(c.calls, 0);
    CHECK_EQ_U(rep.violations, 0);
    lab_matrix_t ovf = make_mat(LAB_TAG, (size_t)1 << 31, (size_t)1 << 31, a);
    r = abi_call(lab_transpose, &ovf, hostile_progress, &c, &rep);
    CHECK_EQ_U(r.status, LAB_EOVERFLOW);
    CHECK_EQ_U(c.calls, 0);
    ctx_free(&c);
    t_end();
}

static void expect_bad(const char *what, lab_fn_t fn, uint32_t bit)
{
    t_begin("abi: тест тестов — обертка ловит нарушение: %s", what);
    int32_t a[4] = {1, 2, 3, 4};
    lab_matrix_t m = make_mat(LAB_TAG, 2, 2, a);
    abi_report_t rep = { 0, 0, 0 };
    abi_call(fn, &m, NULL, NULL, &rep);
    if (!(rep.violations & bit))
        t_fail("violations = 0x%llx, bit 0x%x not set", (unsigned long long)rep.violations, bit);
    t_end();
}

static void test_mutations(void)
{
    expect_bad("функция портит RBX", bad_clobber_rbx, AV_RBX);
    expect_bad("функция портит R12", bad_clobber_r12, AV_R12);
    expect_bad("функция оставляет DF = 1", bad_set_df, AV_DF);
    expect_bad("функция меняет управляющие биты MXCSR", bad_change_mxcsr, AV_MXCSR);
    expect_bad("функция меняет управляющее слово x87", bad_change_fpucw, AV_FPUCW);

    t_begin("abi: тест тестов — враждебный callback ловит вызов с невыровненным стеком");
    int32_t a[4] = {1, 2, 3, 4};
    lab_matrix_t m = make_mat(LAB_TAG, 2, 2, a);
    hostile_ctx_t c;
    ctx_init(&c, 4);
    abi_report_t rep;
    abi_call(bad_misaligned_call, &m, hostile_progress, &c, &rep);
    CHECK_EQ_U(c.calls, 1);
    CHECK(c.violations & HV_STACK_ALIGN);
    ctx_free(&c);
    t_end();

    t_begin("abi: тест тестов — враждебный callback ловит неверно переданный ctx");
    hostile_ctx_t c2;
    ctx_init(&c2, 4);
    c2.self = 0x1234;                       /* самоссылка нарушена: ctx != ctx->self */
    abi_call(lab_transpose, &m, hostile_progress, &c2, &rep);
    CHECK(c2.violations & HV_CTX_BAD);
    ctx_free(&c2);
    t_end();
}

void run_abi_tests(void)
{
    test_wrapper_and_hostile();
    test_mutations();
}
