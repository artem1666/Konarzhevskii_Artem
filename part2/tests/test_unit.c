/* test_unit.c — корректность, граничные случаи, недопустимые параметры, переполнение,
 * обратный вызов, случайное дифференциальное тестирование (asm = вставка = эталон). */
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "testlib.h"

/* ---------- ГПСЧ ---------- */
static void test_rng(void)
{
    t_begin("rng: splitmix64, векторы для seed = 0");
    lab_rng_t r;
    rng_seed(&r, 0);
    CHECK_EQ_U(rng_next(&r), 0xE220A8397B1DCDAFull);
    CHECK_EQ_U(rng_next(&r), 0x6E789E6AA1B965F4ull);
    CHECK_EQ_U(rng_next(&r), 0x06C45D188009454Full);
    t_end();

    t_begin("rng: воспроизводимость (одно зерно -> одна последовательность)");
    lab_rng_t a, b;
    rng_seed(&a, 12345);
    rng_seed(&b, 12345);
    for (int i = 0; i < 1000; i++)
        CHECK_EQ_U(rng_next(&a), rng_next(&b));
    t_end();

    t_begin("rng: диапазон [lo, hi] включительно, граничные случаи, нет деления на ноль");
    rng_seed(&a, g_cfg.seed);
    CHECK(rng_range_i32(&a, 7, 7) == 7);
    CHECK(rng_range_i32(&a, INT32_MIN, INT32_MIN) == INT32_MIN);
    CHECK(rng_range_i32(&a, INT32_MAX, INT32_MAX) == INT32_MAX);
    int seen_lo = 0, seen_hi = 0, neg = 0, pos = 0;
    for (int i = 0; i < 100000; i++) {
        int32_t v = rng_range_i32(&a, INT32_MIN, INT32_MAX);   /* range = 2^32 */
        neg += v < 0;
        pos += v > 0;
    }
    CHECK(neg > 49000 && pos > 49000);                         /* оба знака, примерно поровну */
    for (int i = 0; i < 2000; i++) {
        int32_t v = rng_range_i32(&a, -1, 1);
        CHECK(v >= -1 && v <= 1);
        seen_lo |= v == -1;
        seen_hi |= v == 1;
    }
    CHECK(seen_lo && seen_hi);                                 /* обе границы достижимы */
    t_end();

    t_begin("rng: равномерность (хи-квадрат по 10 корзинам, 10^6 значений)");
    rng_seed(&a, 777);
    unsigned long cnt[10] = {0};
    for (int i = 0; i < 1000000; i++)
        cnt[rng_range_i32(&a, 0, 9)]++;
    double chi = 0;
    for (int k = 0; k < 10; k++) {
        double d = (double)cnt[k] - 100000.0;
        chi += d * d / 100000.0;
    }
    if (!(chi < 27.88))                                        /* порог для 9 степеней свободы, p = 0.001 */
        t_fail("chi2 = %.2f", chi);
    t_end();
}

/* ---------- раскладка структур ---------- */
static void test_layout(void)
{
    t_begin("layout: LAB_TAG = 13, смещения и размеры структур (совпадают с ожиданием ABI)");
    CHECK_EQ_U(LAB_TAG, 13);
    CHECK_EQ_U(sizeof(lab_matrix_t), 32);
    CHECK_EQ_U(offsetof(lab_matrix_t, tag), 0);
    CHECK_EQ_U(offsetof(lab_matrix_t, rows), 8);    /* между tag и rows 4 байта выравнивания */
    CHECK_EQ_U(offsetof(lab_matrix_t, cols), 16);
    CHECK_EQ_U(offsetof(lab_matrix_t, data), 24);
    CHECK_EQ_U(sizeof(lab_result_t), 16);
    CHECK_EQ_U(offsetof(lab_result_t, swaps), 8);
    t_end();

    t_begin("layout: байты выравнивания не читаются (padding = 0x00 / 0xFF / 0xA5)");
    int32_t buf[4] = {1, 2, 3, 4};
    static const unsigned char pads[3] = {0x00, 0xFF, 0xA5};
    for (int p = 0; p < 3; p++) {
        lab_matrix_t m;
        memset(&m, pads[p], sizeof m);
        m.tag = LAB_TAG; m.rows = 2; m.cols = 2; m.data = buf;
        int32_t exp[4] = {1, 3, 2, 4};
        lab_result_t r = lab_transpose(&m, NULL, NULL);
        CHECK_EQ_U(r.status, LAB_OK);
        CHECK(memcmp(buf, exp, sizeof buf) == 0);
        buf[0] = 1; buf[1] = 2; buf[2] = 3; buf[3] = 4;
    }
    t_end();
}

/* ---------- граничные случаи и транспонирование ---------- */
static int32_t special(size_t k)
{
    static const int32_t pool[] = { INT32_MIN, INT32_MAX, 0, -1, 1, INT32_MIN + 1, INT32_MAX - 1, 0x7F, -128 };
    return pool[k % (sizeof pool / sizeof pool[0])];
}

static void test_edges(void)
{
    static const size_t sizes[] = { 0, 1, 2, 3, 4, 5, 16, 33 };
    for (size_t ii = 0; ii < g_nimpls; ii++) {
        for (size_t si = 0; si < sizeof sizes / sizeof sizes[0]; si++) {
            size_t n = sizes[si];
            t_begin("edge: n = %zu, значения на границах типа (INT32_MIN/MAX, 0, -1), impl = %s", n, g_impls[ii].name);
            size_t cnt = n ? n * n : 1;
            int32_t *in = malloc(cnt * 4), *a = malloc(cnt * 4), *exp = malloc(cnt * 4);
            for (size_t k = 0; k < n * n; k++)
                in[k] = a[k] = special(k * 7 + (k / (n ? n : 1)));
            oracle_transpose(in, exp, n);
            lab_matrix_t m = make_mat(LAB_TAG, n, n, n ? a : NULL);
            lab_result_t r = g_impls[ii].fn(&m, NULL, NULL);
            CHECK_EQ_U(r.status, LAB_OK);
            CHECK_EQ_U(r.swaps, n * (n ? n - 1 : 0) / 2);
            CHECK(n == 0 || memcmp(a, exp, n * n * 4) == 0);
            free(in); free(a); free(exp);
            t_end();
        }
    }

    /* Матрица, заполненная только крайними значениями: транспонирование — перестановка, значения не меняются. */
    for (size_t ii = 0; ii < g_nimpls; ii++) {
        t_begin("edge: двойное транспонирование возвращает исходную матрицу (7x7), impl = %s", g_impls[ii].name);
        int32_t a[49], orig[49];
        for (size_t k = 0; k < 49; k++)
            a[k] = orig[k] = special(k);
        lab_matrix_t m = make_mat(LAB_TAG, 7, 7, a);
        CHECK_EQ_U(g_impls[ii].fn(&m, NULL, NULL).status, LAB_OK);
        CHECK(memcmp(a, orig, sizeof a) != 0);
        CHECK_EQ_U(g_impls[ii].fn(&m, NULL, NULL).status, LAB_OK);
        CHECK(memcmp(a, orig, sizeof a) == 0);
        t_end();
    }
}

/* ---------- недопустимые параметры: LAB_EBADARG, данные не читаются и не меняются ---------- */
static void test_badargs(void)
{
    for (size_t ii = 0; ii < g_nimpls; ii++) {
        const char *nm = g_impls[ii].name;
        int32_t buf[12];
        int32_t orig[12];
        for (int k = 0; k < 12; k++)
            buf[k] = orig[k] = 100 + k;

        static const size_t shapes[][2] = { {0, 1}, {1, 0}, {0, 5}, {5, 0}, {1, 4}, {4, 1}, {2, 3}, {3, 2}, {3, 4} };
        for (size_t s = 0; s < sizeof shapes / sizeof shapes[0]; s++) {
            t_begin("badarg: неквадратная %zux%zu -> LAB_EBADARG, данные не изменены, impl = %s", shapes[s][0], shapes[s][1], nm);
            lab_matrix_t m = make_mat(LAB_TAG, shapes[s][0], shapes[s][1], buf);
            lab_result_t r = g_impls[ii].fn(&m, NULL, NULL);
            CHECK_EQ_U(r.status, LAB_EBADARG);
            CHECK_EQ_U(r.swaps, 0);
            CHECK(memcmp(buf, orig, sizeof buf) == 0);
            t_end();
        }

        t_begin("badarg: нулевой указатель на структуру -> LAB_EBADARG, impl = %s", nm);
        CHECK_EQ_U(g_impls[ii].fn(NULL, NULL, NULL).status, LAB_EBADARG);
        t_end();

        t_begin("badarg: неверный tag (0, 1, 12, 14, 0xFFFFFFFF, 13<<16) -> LAB_EBADARG, impl = %s", nm);
        static const uint32_t bad[] = { 0, 1, 12, 14, 0xFFFFFFFFu, 13u << 16 };
        for (size_t k = 0; k < sizeof bad / sizeof bad[0]; k++) {
            lab_matrix_t m = make_mat(bad[k], 3, 3, buf);
            CHECK_EQ_U(g_impls[ii].fn(&m, NULL, NULL).status, LAB_EBADARG);
            CHECK(memcmp(buf, orig, sizeof buf) == 0);
        }
        t_end();

        t_begin("badarg: data == NULL при n > 0 -> LAB_EBADARG; при n = 0 допустимо (LAB_OK), impl = %s", nm);
        lab_matrix_t m1 = make_mat(LAB_TAG, 3, 3, NULL);
        CHECK_EQ_U(g_impls[ii].fn(&m1, NULL, NULL).status, LAB_EBADARG);
        lab_matrix_t m0 = make_mat(LAB_TAG, 0, 0, NULL);
        CHECK_EQ_U(g_impls[ii].fn(&m0, NULL, NULL).status, LAB_OK);
        t_end();
    }
}

/* ---------- переполнение размера: LAB_EOVERFLOW до любого обращения к данным ---------- */
static int g_cb_calls;
static void count_cb(void *ctx, size_t done, size_t total) { (void)ctx; (void)done; (void)total; g_cb_calls++; }

static void test_overflow(void)
{
    static const size_t big[] = { (size_t)1 << 31, ((size_t)1 << 31) + 5, (size_t)1 << 32, ((size_t)1 << 32) + 1,
                                  (size_t)1 << 40, (size_t)1 << 63, SIZE_MAX };
    for (size_t ii = 0; ii < g_nimpls; ii++) {
        t_begin("overflow: n >= 2^31 (n*n*4 не помещается в 64 бита) -> LAB_EOVERFLOW без обращения к данным, impl = %s", g_impls[ii].name);
        int32_t buf[4] = {9, 8, 7, 6};
        for (size_t k = 0; k < sizeof big / sizeof big[0]; k++) {
            lab_matrix_t m = make_mat(LAB_TAG, big[k], big[k], buf);
            g_cb_calls = 0;
            lab_result_t r = g_impls[ii].fn(&m, g_impls[ii].has_cb ? count_cb : NULL, NULL);
            CHECK_EQ_U(r.status, LAB_EOVERFLOW);
            CHECK_EQ_U(r.swaps, 0);
            CHECK_EQ_U(g_cb_calls, 0);
            CHECK(buf[0] == 9 && buf[1] == 8 && buf[2] == 7 && buf[3] == 6);
        }
        t_end();
    }

    t_begin("validate: сетка (tag x rows x cols x data) — asm = C = независимый эталон; *n_out не трогается при ошибке");
    static const uint32_t tags[] = { 13, 0, 12, 14, 0xFFFFFFFFu };
    static const size_t dims[] = { 0, 1, 2, 3, ((size_t)1 << 31) - 1, (size_t)1 << 31, (size_t)1 << 32, 1u << 20, SIZE_MAX };
    int32_t dummy[1] = {0};
    int checked = 0;
    for (size_t t = 0; t < sizeof tags / sizeof tags[0]; t++)
        for (size_t r = 0; r < sizeof dims / sizeof dims[0]; r++)
            for (size_t c = 0; c < sizeof dims / sizeof dims[0]; c++)
                for (int nul = 0; nul < 2; nul++) {
                    lab_matrix_t m = make_mat(tags[t], dims[r], dims[c], nul ? NULL : dummy);
                    int exp = oracle_status(&m);
                    size_t n1 = 0xDEAD, n2 = 0xDEAD;
                    int a = lab_validate(&m, &n1);
                    int b = lab_validate_c(&m, &n2);
                    if (a != exp || b != exp)
                        t_fail("tag=%u rows=%zu cols=%zu null=%d: asm=%d c=%d expected=%d", tags[t], dims[r], dims[c], nul, a, b, exp);
                    if (exp == LAB_OK ? (n1 != dims[r] || n2 != dims[r]) : (n1 != 0xDEAD || n2 != 0xDEAD))
                        t_fail("n_out wrong for tag=%u rows=%zu cols=%zu null=%d", tags[t], dims[r], dims[c], nul);
                    CHECK_EQ_U(lab_validate(&m, NULL) == exp, 1);   /* n_out == NULL допустим */
                    checked++;
                }
    CHECK(lab_validate(NULL, NULL) == LAB_EBADARG);
    /* граница: n = 2^31 - 1 допустим, n = 2^31 — нет (n*n*4 = 2^64) */
    lab_matrix_t mb = make_mat(LAB_TAG, ((size_t)1 << 31) - 1, ((size_t)1 << 31) - 1, dummy);
    CHECK_EQ_U(lab_validate(&mb, NULL), LAB_OK);
    mb.rows = mb.cols = (size_t)1 << 31;
    CHECK_EQ_U(lab_validate(&mb, NULL), LAB_EOVERFLOW);
    if (checked != 5 * 9 * 9 * 2)
        t_fail("checked = %d", checked);
    t_end();
}

/* ---------- обратный вызов прогресса ---------- */
typedef struct rec {
    uint64_t *done, *total;
    size_t    n, cap;
} rec_t;

static void rec_cb(void *ctx, size_t done, size_t total)
{
    rec_t *r = ctx;
    if (r->n < r->cap) {
        r->done[r->n] = done;
        r->total[r->n] = total;
    }
    r->n++;
}

void check_progress_log(const uint64_t *done, const uint64_t *total_log, size_t calls, size_t cap, size_t n)
{
    const uint64_t total = (uint64_t)n * (n ? n - 1 : 0);
    const uint64_t pairs = total / 2;
    const uint64_t expect_calls = pairs / (LAB_P / 2) + 1;
    CHECK_EQ_U(calls, expect_calls);
    if (calls != expect_calls || calls > cap)
        return;
    uint64_t prev = 0;
    for (size_t k = 0; k < calls; k++) {
        CHECK_EQ_U(total_log[k], total);
        CHECK(done[k] >= prev);                 /* done не убывает */
        CHECK(done[k] - prev <= LAB_P);         /* между соседними вызовами (и до первого) не больше P */
        prev = done[k];
    }
    CHECK_EQ_U(done[calls - 1], total);         /* последний вызов сообщает о завершении */
}

static void check_sequence(const rec_t *r, size_t n)
{
    check_progress_log(r->done, r->total, r->n, r->cap, n);
}

static void test_progress(void)
{
    static const size_t sizes[] = { 0, 1, 2, 3, 63, 64, 65, 90, 91, 128, 200, 301 };
    for (size_t ii = 0; ii < 2; ii++) {            /* asm и вставка */
        for (size_t si = 0; si < sizeof sizes / sizeof sizes[0]; si++) {
            size_t n = sizes[si];
            t_begin("progress: n = %zu, done монотонен, шаг <= P = %u, последний вызов done == total, impl = %s", n, LAB_P, g_impls[ii].name);
            size_t cnt = n ? n * n : 1;
            int32_t *a = calloc(cnt, 4);
            rec_t r = { malloc(1024 * 8), malloc(1024 * 8), 0, 1024 };
            lab_matrix_t m = make_mat(LAB_TAG, n, n, n ? a : NULL);
            lab_result_t res = g_impls[ii].fn(&m, rec_cb, &r);
            CHECK_EQ_U(res.status, LAB_OK);
            check_sequence(&r, n);
            free(a); free(r.done); free(r.total);
            t_end();
        }
    }

    t_begin("progress: ctx передается как есть, cb == NULL допустим, при ошибке cb не вызывается");
    int32_t a[9] = {1,2,3,4,5,6,7,8,9};
    lab_matrix_t m = make_mat(LAB_TAG, 3, 3, a);
    g_cb_calls = 0;
    CHECK_EQ_U(lab_transpose(&m, count_cb, (void *)0x1234).status, LAB_OK);
    CHECK_EQ_U(g_cb_calls, 1);
    CHECK_EQ_U(lab_transpose(&m, NULL, NULL).status, LAB_OK);
    lab_matrix_t bad = make_mat(LAB_TAG + 1, 3, 3, a);
    g_cb_calls = 0;
    CHECK_EQ_U(lab_transpose(&bad, count_cb, NULL).status, LAB_EBADARG);
    CHECK_EQ_U(lab_transpose_inline(&bad, count_cb, NULL).status, LAB_EBADARG);
    CHECK_EQ_U(g_cb_calls, 0);
    t_end();

    t_begin("progress: asm и вставка дают одинаковую последовательность вызовов (n = 301)");
    size_t n = 301;
    int32_t *b1 = calloc(n * n, 4), *b2 = calloc(n * n, 4);
    rec_t r1 = { malloc(4096 * 8), malloc(4096 * 8), 0, 4096 }, r2 = { malloc(4096 * 8), malloc(4096 * 8), 0, 4096 };
    lab_matrix_t m1 = make_mat(LAB_TAG, n, n, b1), m2 = make_mat(LAB_TAG, n, n, b2);
    lab_transpose(&m1, rec_cb, &r1);
    lab_transpose_inline(&m2, rec_cb, &r2);
    CHECK_EQ_U(r1.n, r2.n);
    CHECK(r1.n == r2.n && memcmp(r1.done, r2.done, r1.n * 8) == 0);
    free(b1); free(b2); free(r1.done); free(r1.total); free(r2.done); free(r2.total);
    t_end();
}

/* ---------- случайное дифференциальное тестирование ---------- */
static void random_range(lab_rng_t *g, int32_t *lo, int32_t *hi)
{
    switch (rng_next(g) % 5) {
    case 0:  *lo = INT32_MIN; *hi = INT32_MAX; break;
    case 1:  *lo = -3;        *hi = 3;         break;
    case 2:  *lo = 0;         *hi = 1;         break;
    case 3:  *lo = INT32_MIN; *hi = INT32_MIN + 2; break;
    default: *lo = INT32_MAX - 2; *hi = INT32_MAX;  break;
    }
}

static void test_random(void)
{
    const size_t iters = g_cfg.quick ? 5000 : 100000;      /* 3 сравнения на итерацию: >= 3*10^5 */
    const size_t big_iters = g_cfg.quick ? 20 : 400;
    t_begin("random: %zu+%zu наборов, asm = вставка = эталон (manual, vla = oracle), seed = %llu",
            iters, big_iters, (unsigned long long)g_cfg.seed);
    lab_rng_t g;
    rng_seed(&g, g_cfg.seed);
    const size_t maxn = 300;
    int32_t *in = malloc(maxn * maxn * 4), *o = malloc(maxn * maxn * 4);
    int32_t *b[4];
    for (int k = 0; k < 4; k++)
        b[k] = malloc(maxn * maxn * 4);
    size_t comparisons = 0, bad = 0;
    for (size_t it = 0; it < iters + big_iters; it++) {
        size_t n = it < iters ? rng_next(&g) % 41 : 60 + rng_next(&g) % 241;
        int32_t lo, hi;
        random_range(&g, &lo, &hi);
        for (size_t k = 0; k < n * n; k++)
            in[k] = rng_range_i32(&g, lo, hi);
        oracle_transpose(in, o, n);
        lab_result_t r[4];
        for (int k = 0; k < 4; k++) {
            memcpy(b[k], in, n * n * 4);
            lab_matrix_t m = make_mat(LAB_TAG, n, n, n ? b[k] : NULL);
            r[k] = g_impls[k].fn(&m, NULL, NULL);
        }
        for (int k = 0; k < 4; k++) {
            int ok = r[k].status == LAB_OK && r[k].swaps == n * (n ? n - 1 : 0) / 2 &&
                     (n == 0 || memcmp(b[k], o, n * n * 4) == 0);
            if (k < 2)
                comparisons++;
            if (!ok && bad++ < 3)
                t_fail("n=%zu range=[%d,%d] impl=%s differs from oracle (iteration %zu)", n, lo, hi, g_impls[k].name, it);
        }
        if (n > 0 && memcmp(b[0], b[1], n * n * 4) != 0)
            bad++;
        comparisons++;
    }
    printf("         comparisons (asm=ref, inline=ref, asm=inline): %zu\n", comparisons);
    CHECK(comparisons >= (g_cfg.quick ? 10000u : 100000u));
    free(in); free(o);
    for (int k = 0; k < 4; k++)
        free(b[k]);
    t_end();
}

void run_unit_tests(void)
{
    test_rng();
    test_layout();
    test_edges();
    test_badargs();
    test_overflow();
    test_progress();
    test_random();
}
