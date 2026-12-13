/* test_prog.c — тесты программы целиком: запуск собранного lab2 с разными аргументами.
 * Каждый запуск ограничен по времени; зависание и завершение по сигналу считаются провалом.
 * Для корректных запусков: код 0 и верный вывод; для некорректных: сообщение в stderr и ненулевой код. */
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>
#include "testlib.h"

#define OUTCAP (1u << 22)

typedef struct run_res {
    int    exit_code;     /* -1, если не вышел сам */
    int    term_sig;      /* номер сигнала или 0 */
    int    timed_out;
    char  *out, *err;
    size_t outlen, errlen;
} run_res_t;

static void run_free(run_res_t *r) { free(r->out); free(r->err); }

static int run_prog(char *const argv[], unsigned timeout_ms, rlim_t as_limit, run_res_t *r)
{
    memset(r, 0, sizeof *r);
    r->out = calloc(1, OUTCAP);
    r->err = calloc(1, OUTCAP);
    int po[2], pe[2];
    if (pipe(po) || pipe(pe))
        return -1;
    fflush(stdout);
    pid_t pid = fork();
    if (pid == 0) {
        dup2(po[1], 1);
        dup2(pe[1], 2);
        close(po[0]); close(po[1]); close(pe[0]); close(pe[1]);
        if (as_limit) {
            struct rlimit rl = { as_limit, as_limit };
            setrlimit(RLIMIT_AS, &rl);
        }
        execv(argv[0], argv);
        _exit(127);
    }
    close(po[1]); close(pe[1]);
    struct pollfd fds[2] = { { po[0], POLLIN, 0 }, { pe[0], POLLIN, 0 } };
    int open_fds = 2;
    unsigned waited = 0;
    while (open_fds > 0) {
        int pr = poll(fds, 2, 100);
        if (pr == 0) {
            waited += 100;
            if (waited >= timeout_ms) {
                r->timed_out = 1;
                kill(pid, SIGKILL);
                break;
            }
            continue;
        }
        for (int k = 0; k < 2; k++) {
            if (fds[k].fd < 0 || !(fds[k].revents & (POLLIN | POLLHUP)))
                continue;
            char *buf = k == 0 ? r->out : r->err;
            size_t *len = k == 0 ? &r->outlen : &r->errlen;
            ssize_t m = read(fds[k].fd, buf + *len, OUTCAP - 1 - *len);
            if (m <= 0) {
                close(fds[k].fd);
                fds[k].fd = -1;
                open_fds--;
            } else {
                *len += (size_t)m;
            }
        }
    }
    int st;
    waitpid(pid, &st, 0);
    r->exit_code = WIFEXITED(st) ? WEXITSTATUS(st) : -1;
    r->term_sig = WIFSIGNALED(st) ? WTERMSIG(st) : 0;
    for (int k = 0; k < 2; k++)
        if (fds[k].fd >= 0)
            close(fds[k].fd);
    return 0;
}

#define MAXARGS 16
static int run(unsigned ms, rlim_t lim, run_res_t *r, ...)
{
    char *argv[MAXARGS];
    int n = 0;
    argv[n++] = (char *)g_cfg.prog;
    va_list ap;
    va_start(ap, r);
    const char *a;
    while ((a = va_arg(ap, const char *)) != NULL && n < MAXARGS - 1)
        argv[n++] = (char *)a;
    va_end(ap);
    argv[n] = NULL;
    int rc = run_prog(argv, ms, lim, r);
    if (r->timed_out)
        t_fail("timeout (hang)");
    if (r->term_sig)
        t_fail("killed by signal %d", r->term_sig);
    return rc;
}
#define RUN(r, ...) run(10000, 0, r, __VA_ARGS__, (const char *)NULL)

/* Разбор блока "label:\n" + n строк по n чисел. Возврат 0 — успех. */
static int parse_block(const char *out, const char *label, size_t n, int32_t *m)
{
    char key[32];
    snprintf(key, sizeof key, "%s:\n", label);
    const char *p = strstr(out, key);
    if (p == NULL)
        return -1;
    p += strlen(key);
    for (size_t k = 0; k < n * n; k++) {
        char *end;
        errno = 0;
        long v = strtol(p, &end, 10);
        if (end == p || errno)
            return -1;
        m[k] = (int32_t)v;
        p = end;
    }
    return 0;
}

static int has(const char *hay, const char *needle) { return strstr(hay, needle) != NULL; }

static void check_transposed_run(const char *out, size_t n, int32_t lo, int32_t hi)
{
    size_t cnt = n ? n * n : 1;
    int32_t *in = malloc(cnt * 4), *o = malloc(cnt * 4), *exp = malloc(cnt * 4);
    if (n > 0) {
        CHECK(parse_block(out, "input", n, in) == 0);
        CHECK(parse_block(out, "output", n, o) == 0);
        oracle_transpose(in, exp, n);
        CHECK(memcmp(o, exp, n * n * 4) == 0);
        for (size_t k = 0; k < n * n; k++)
            CHECK(in[k] >= lo && in[k] <= hi);
    }
    char want[64];
    snprintf(want, sizeof want, "status: LAB_OK  swaps: %zu ", n * (n ? n - 1 : 0) / 2);
    CHECK(has(out, want));
    free(in); free(o); free(exp);
}

/* строка вывода без строки "impl:" — для сравнения реализаций между собой */
static void strip_impl(char *s)
{
    char *p = strstr(s, "impl: ");
    if (!p) return;
    char *e = strchr(p, '\n');
    memmove(p, e, strlen(e) + 1);
}

static void test_valid_sizes(void)
{
    static const char *impls[] = { "asm", "inline", "ref-manual", "ref-vla" };
    static const char *sizes[] = { "0", "1", "2", "3", "5", "16" };
    for (size_t s = 0; s < 6; s++) {
        size_t n = (size_t)atoi(sizes[s]);
        t_begin("prog: n = %s, все реализации -> код 0, верное транспонирование, одинаковый вывод при одном seed", sizes[s]);
        char *ref_out = NULL;
        for (size_t k = 0; k < 4; k++) {
            run_res_t r;
            RUN(&r, "-n", sizes[s], "-s", "42", "-i", impls[k]);
            CHECK(r.exit_code == 0);
            check_transposed_run(r.out, n, -100, 100);
            strip_impl(r.out);
            if (k == 0) {
                ref_out = strdup(r.out);
            } else {
                CHECK(strcmp(ref_out, r.out) == 0);
            }
            run_free(&r);
        }
        free(ref_out);
        t_end();
    }

    t_begin("prog: воспроизводимость (одно зерно -> тот же вывод) и разные зерна -> разные матрицы");
    run_res_t a, b, c;
    RUN(&a, "-n", "6", "-s", "7");
    RUN(&b, "-n", "6", "--seed=7");
    RUN(&c, "-n", "6", "-s", "8");
    CHECK(a.exit_code == 0 && b.exit_code == 0 && c.exit_code == 0);
    CHECK(strcmp(a.out, b.out) == 0);
    CHECK(strcmp(a.out, c.out) != 0);
    run_free(&a); run_free(&b); run_free(&c);
    t_end();

    t_begin("prog: seed не задан -> берется из времени, печатается, и по нему результат воспроизводится");
    run_res_t t1, t2;
    RUN(&t1, "-n", "5");
    CHECK(t1.exit_code == 0 && has(t1.out, "(from time)"));
    unsigned long long sd = 0;
    CHECK(sscanf(t1.out, "seed: %llu", &sd) == 1);
    char sbuf[32];
    snprintf(sbuf, sizeof sbuf, "%llu", sd);
    RUN(&t2, "-n", "5", "-s", sbuf);
    CHECK(t2.exit_code == 0);
    int32_t m1[25], m2[25];
    CHECK(parse_block(t1.out, "input", 5, m1) == 0 && parse_block(t2.out, "input", 5, m2) == 0);
    CHECK(memcmp(m1, m2, sizeof m1) == 0);
    run_free(&t1); run_free(&t2);
    t_end();

    t_begin("prog: seed в шестнадцатеричном виде (0x10 == 16)");
    RUN(&a, "-n", "4", "-s", "0x10");
    RUN(&b, "-n", "4", "-s", "16");
    CHECK(a.exit_code == 0 && b.exit_code == 0);
    char *x = strchr(a.out, '\n'), *y = strchr(b.out, '\n');
    CHECK(x && y && strcmp(x, y) == 0);
    run_free(&a); run_free(&b);
    t_end();
}

static void test_ranges(void)
{
    t_begin("prog: диапазон на границах int32 (--min -2147483648 --max 2147483647)");
    run_res_t r;
    RUN(&r, "-n", "8", "-s", "3", "--min", "-2147483648", "--max", "2147483647");
    CHECK(r.exit_code == 0);
    check_transposed_run(r.out, 8, INT32_MIN, INT32_MAX);
    run_free(&r);
    t_end();

    t_begin("prog: min == max (одно значение), в том числе INT32_MIN и INT32_MAX; форма --opt=value");
    static const char *vals[] = { "7", "-2147483648", "2147483647", "0", "-1" };
    for (int k = 0; k < 5; k++) {
        char amin[40], amax[40];
        snprintf(amin, sizeof amin, "--min=%s", vals[k]);
        snprintf(amax, sizeof amax, "--max=%s", vals[k]);
        RUN(&r, "-n", "4", amin, amax);
        CHECK(r.exit_code == 0);
        check_transposed_run(r.out, 4, (int32_t)atoll(vals[k]), (int32_t)atoll(vals[k]));
        run_free(&r);
    }
    t_end();

    t_begin("prog: min > max -> код 2, сообщение в stderr, матрица не печатается");
    RUN(&r, "--min", "5", "--max", "1");
    CHECK(r.exit_code == 2);
    CHECK(r.errlen > 0 && has(r.err, "greater"));
    CHECK(!has(r.out, "input:"));
    run_free(&r);
    RUN(&r, "--min", "-1", "--max", "-2147483648");
    CHECK(r.exit_code == 2);
    run_free(&r);
    t_end();
}

static void test_bad_args(void)
{
    static const char *const bad[][4] = {
        { "--bogus" }, { "-n" }, { "-n", "abc" }, { "-n", "12x" }, { "-n", "" }, { "-n", "-1" },
        { "-n", "+1" }, { "-n", " 5" }, { "-n", "18446744073709551616" }, { "--seed", "-5" },
        { "--seed", "0x" }, { "--seed", "zz" }, { "--min", "2147483648" }, { "--min", "-2147483649" },
        { "--max", "foo" }, { "--min" }, { "--impl", "bogus" }, { "--impl" }, { "extra" },
        { "-q=1" }, { "--progress", "--impl", "ref-vla" }, { "-p", "-i", "ref-manual" },
        { "-n", "3", "-n" }, { "--size=" }, { "-n", "0x10" },
    };
    t_begin("prog: некорректные аргументы (%zu вариантов) -> код 2, сообщение в stderr, без молчаливого продолжения",
            sizeof bad / sizeof bad[0]);
    for (size_t k = 0; k < sizeof bad / sizeof bad[0]; k++) {
        char *argv[8];
        int n = 0;
        argv[n++] = (char *)g_cfg.prog;
        for (int i = 0; i < 4 && bad[k][i]; i++)
            argv[n++] = (char *)bad[k][i];
        argv[n] = NULL;
        run_res_t r;
        run_prog(argv, 10000, 0, &r);
        if (r.exit_code != 2 || r.errlen == 0 || has(r.out, "input:") || r.term_sig || r.timed_out)
            t_fail("args #%zu (%s%s%s): exit=%d sig=%d err_len=%zu", k, bad[k][0], bad[k][1] ? " " : "",
                   bad[k][1] ? bad[k][1] : "", r.exit_code, r.term_sig, r.errlen);
        run_free(&r);
    }
    t_end();
}

static void test_overflow_oom(void)
{
    t_begin("prog: размер, при котором n*n*4 переполняет size_t (n = 2^31, 2^32, SIZE_MAX) -> код 3, память не выделяется");
    static const char *big[] = { "2147483648", "4294967296", "18446744073709551615" };
    for (int k = 0; k < 3; k++) {
        run_res_t r;
        RUN(&r, "-n", big[k], "-q");
        CHECK(r.exit_code == 3);
        CHECK(has(r.err, "overflow"));
        CHECK(!has(r.out, "status:"));
        run_free(&r);
    }
    t_end();

    if (g_cfg.skip_oom)
        return;
    t_begin("prog: нехватка памяти (n = 100000 = 40 ГБ при лимите адресного пространства 512 МБ) -> код 4");
    run_res_t r;
    run(20000, (rlim_t)512 << 20, &r, "-n", "100000", "-q", (const char *)NULL);
    CHECK(r.exit_code == 4);
    CHECK(has(r.err, "out of memory"));
    run_free(&r);
    t_end();
}

static void test_flags(void)
{
    t_begin("prog: --quiet не печатает матрицы; --help -> код 0");
    run_res_t r;
    RUN(&r, "-n", "30", "-s", "1", "-q");
    CHECK(r.exit_code == 0 && !has(r.out, "input:") && !has(r.out, "output:") && has(r.out, "status: LAB_OK"));
    run_free(&r);
    RUN(&r, "--help");
    CHECK(r.exit_code == 0 && has(r.out, "usage:"));
    run_free(&r);
    t_end();

    static const char *impls[] = { "asm", "inline" };
    for (int k = 0; k < 2; k++) {
        t_begin("prog: --progress (%s), n = 90 -> число вызовов, последний done == total, шаг <= P", impls[k]);
        RUN(&r, "-n", "90", "-s", "1", "-q", "-p", "-i", impls[k]);
        CHECK(r.exit_code == 0);
        unsigned long long d, t, prev = 0;
        int calls = 0;
        const char *p = r.out;
        while ((p = strstr(p, "progress: ")) != NULL) {
            CHECK(sscanf(p, "progress: %llu/%llu", &d, &t) == 2);
            CHECK(t == 90ull * 89);
            CHECK(d >= prev && d - prev <= LAB_P);
            prev = d;
            calls++;
            p++;
        }
        CHECK(calls == 2);                    /* 4005 пар: один вызов по 2048 пар и финальный */
        CHECK(prev == 90ull * 89);
        run_free(&r);
        t_end();
    }

    t_begin("prog: большая матрица n = 700 (-q) укладывается в лимит времени, все реализации дают один checksum");
    char *sums[4] = { 0 };
    static const char *all[] = { "asm", "inline", "ref-manual", "ref-vla" };
    for (int k = 0; k < 4; k++) {
        RUN(&r, "-n", "700", "-s", "5", "-q", "-i", all[k]);
        CHECK(r.exit_code == 0);
        char *c = strstr(r.out, "checksum:");
        sums[k] = c ? strdup(c) : strdup("?");
        run_free(&r);
    }
    for (int k = 1; k < 4; k++)
        CHECK(strcmp(sums[0], sums[k]) == 0);
    for (int k = 0; k < 4; k++)
        free(sums[k]);
    t_end();
}

void run_prog_tests(void)
{
    test_valid_sizes();
    test_ranges();
    test_bad_args();
    test_overflow_oom();
    test_flags();
}
