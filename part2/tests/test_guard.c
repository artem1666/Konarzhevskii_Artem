/* test_guard.c — защитные страницы: буфер размещается вплотную к недоступной странице
 * (по очереди у правой и у левой границы). Любой выход за границы массива в ассемблерном коде
 * дает SIGSEGV; каждый прогон выполняется в дочернем процессе, чтобы падение было замечено и названо. */
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#include "testlib.h"

typedef enum { SIDE_RIGHT, SIDE_LEFT } side_t;

typedef struct guarded {
    void   *base;
    size_t  len;
    int32_t *data;      /* начало матрицы */
    void   *guard;      /* адрес недоступной страницы у выбранной границы */
} guarded_t;

static guarded_t guarded_alloc(size_t bytes, side_t side)
{
    size_t pg = (size_t)sysconf(_SC_PAGESIZE);
    size_t npages = (bytes + pg - 1) / pg;
    if (npages == 0)
        npages = 1;
    guarded_t g;
    g.len = (npages + 2) * pg;
    g.base = mmap(NULL, g.len, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (g.base == MAP_FAILED)
        abort();
    mprotect((char *)g.base + pg, npages * pg, PROT_READ | PROT_WRITE);
    if (side == SIDE_RIGHT) {
        g.guard = (char *)g.base + (npages + 1) * pg;
        g.data = (int32_t *)((char *)g.guard - bytes);        /* последний байт матрицы — последний байт доступной страницы */
    } else {
        g.guard = g.base;
        g.data = (int32_t *)((char *)g.base + pg);            /* первый байт матрицы — первый байт доступной страницы */
    }
    return g;
}

__attribute__((unused)) static void guarded_free(guarded_t *g) { munmap(g->base, g->len); }

/* ---- «ошибочные» реализации для проверки самих защитных страниц ---- */
static lab_result_t buggy_over(const lab_matrix_t *m, lab_progress_fn cb, void *ctx)
{
    (void)cb; (void)ctx;
    volatile int32_t *a = m->data;
    a[m->rows * m->cols] = 0;                 /* запись на 1 элемент за правую границу */
    lab_result_t r = { LAB_OK, 0 };
    return r;
}
static lab_result_t buggy_under(const lab_matrix_t *m, lab_progress_fn cb, void *ctx)
{
    (void)cb; (void)ctx;
    volatile int32_t *a = m->data;
    a[-1] = 0;                                /* запись на 1 элемент перед левой границей */
    lab_result_t r = { LAB_OK, 0 };
    return r;
}

/* Выполнить f(n) в дочернем процессе. Возврат: 0 — штатное завершение с кодом 0; иначе номер сигнала
 * или 1000 + код выхода. */
static int in_child(int (*f)(void *), void *arg)
{
    fflush(stdout);
    pid_t pid = fork();
    if (pid == 0) {
        alarm(20);
        _exit(f(arg));
    }
    int st;
    waitpid(pid, &st, 0);
    if (WIFSIGNALED(st))
        return WTERMSIG(st);
    return WEXITSTATUS(st) == 0 ? 0 : 1000 + WEXITSTATUS(st);
}

typedef struct job { impl_fn fn; size_t n; side_t side; int with_cb; } job_t;

static void noop_cb(void *ctx, size_t d, size_t t) { (void)ctx; (void)d; (void)t; }

static int job_run(void *p)
{
    job_t *j = p;
    size_t n = j->n;
    guarded_t g = guarded_alloc(n * n * 4, j->side);
    int32_t *in = malloc(n * n * 4 + 4), *exp = malloc(n * n * 4 + 4);
    lab_rng_t r;
    rng_seed(&r, 99 + n);
    for (size_t k = 0; k < n * n; k++)
        in[k] = g.data[k] = (int32_t)rng_next(&r);
    oracle_transpose(in, exp, n);
    /* n = 0: указатель data — адрес недоступной страницы, разыменовывать его нельзя */
    int32_t *dp = n ? g.data : (int32_t *)g.guard;
    lab_matrix_t m = make_mat(LAB_TAG, n, n, dp);
    lab_result_t res = j->fn(&m, j->with_cb ? noop_cb : NULL, NULL);
    if (res.status != LAB_OK)
        return 2;
    if (n && memcmp(g.data, exp, n * n * 4) != 0)
        return 3;
    return 0;
}

static const char *side_name(side_t s) { return s == SIDE_RIGHT ? "правая граница" : "левая граница"; }

static void test_guard_impl(size_t ii, side_t side)
{
    static const size_t sizes[] = { 0, 1, 2, 3, 4, 7, 16, 31, 32, 33, 63, 64, 65, 100, 129, 257 };
    t_begin("guard: %s, impl = %s (n = 0..257, вплотную к PROT_NONE)", side_name(side), g_impls[ii].name);
    for (size_t k = 0; k < sizeof sizes / sizeof sizes[0]; k++)
        for (int cb = 0; cb < 2; cb++) {
            if (cb && !g_impls[ii].has_cb)
                continue;
            job_t j = { g_impls[ii].fn, sizes[k], side, cb };
            int rc = in_child(job_run, &j);
            if (rc != 0)
                t_fail("n=%zu cb=%d: %s", sizes[k], cb, rc < 1000 ? (rc == SIGSEGV ? "SIGSEGV (выход за границу)" : "сигнал") : "неверный результат");
        }
    t_end();
}

/* Некорректные входы не должны трогать данные: data указывает на недоступную страницу. */
static int job_bad(void *p)
{
    impl_fn fn = ((job_t *)p)->fn;
    guarded_t g = guarded_alloc(4096, SIDE_RIGHT);
    int32_t *prot = (int32_t *)g.guard;
    lab_matrix_t a = make_mat(LAB_TAG + 1, 5, 5, prot);               /* неверный tag */
    lab_matrix_t b = make_mat(LAB_TAG, 5, 6, prot);                   /* неквадратная */
    lab_matrix_t c = make_mat(LAB_TAG, (size_t)1 << 31, (size_t)1 << 31, prot); /* переполнение */
    lab_matrix_t d = make_mat(LAB_TAG, 0, 0, prot);                   /* пустая */
    if (fn(&a, NULL, NULL).status != LAB_EBADARG) return 2;
    if (fn(&b, NULL, NULL).status != LAB_EBADARG) return 3;
    if (fn(&c, NULL, NULL).status != LAB_EOVERFLOW) return 4;
    if (fn(&d, NULL, NULL).status != LAB_OK) return 5;
    return 0;
}

void run_guard_tests(void)
{
    for (size_t ii = 0; ii < g_nimpls; ii++) {
        test_guard_impl(ii, SIDE_RIGHT);
        test_guard_impl(ii, SIDE_LEFT);
        t_begin("guard: недопустимые входы (tag, неквадратная, переполнение, n = 0) не читают data, impl = %s", g_impls[ii].name);
        job_t j = { g_impls[ii].fn, 0, SIDE_RIGHT, 0 };
        int rc = in_child(job_bad, &j);
        if (rc != 0)
            t_fail("rc = %d (%s)", rc, rc == SIGSEGV ? "SIGSEGV: чтение/запись data" : "ошибка");
        t_end();
    }

    t_begin("guard: тест тестов — запись на 1 элемент за правую границу ловится (SIGSEGV)");
    job_t j1 = { buggy_over, 4, SIDE_RIGHT, 0 };
    CHECK(in_child(job_run, &j1) != 0);   /* SIGSEGV; под ASan — аварийный выход с кодом 1 */
    t_end();
    t_begin("guard: тест тестов — запись на 1 элемент перед левой границей ловится (SIGSEGV)");
    job_t j2 = { buggy_under, 4, SIDE_LEFT, 0 };
    CHECK(in_child(job_run, &j2) != 0);
    t_end();
}
