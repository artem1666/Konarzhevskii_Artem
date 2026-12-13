#ifndef TESTLIB_H
#define TESTLIB_H
#include <stddef.h>
#include <stdint.h>
#include "lab.h"
#include "rng.h"

/* --- мини-фреймворк: каждый тест печатает [ OK ] / [FAIL] --- */
void t_begin(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
void t_fail(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
void t_end(void);
int  t_failed_total(void);
int  t_count_total(void);

#define CHECK(c) do { if (!(c)) t_fail("%s:%d: CHECK(%s)", __FILE__, __LINE__, #c); } while (0)
#define CHECK_EQ_U(a, b) do { unsigned long long _a = (a), _b = (b); if (_a != _b) \
    t_fail("%s:%d: %s == %llu, expected %s == %llu", __FILE__, __LINE__, #a, _a, #b, _b); } while (0)

/* --- параметры запуска --- */
typedef struct test_cfg {
    uint64_t    seed;
    int         quick;      /* сократить объем случайных тестов (для valgrind) */
    int         run_prog;   /* тесты программы целиком */
    int         run_guard;  /* защитные страницы */
    int         skip_oom;   /* не запускать тест нехватки памяти (RLIMIT_AS несовместим с ASan) */
    const char *prog;       /* путь к собранной программе lab2 */
} test_cfg_t;
extern test_cfg_t g_cfg;

/* --- общие помощники --- */
typedef lab_result_t (*impl_fn)(const lab_matrix_t *, lab_progress_fn, void *);
typedef struct impl { const char *name; impl_fn fn; int has_cb; } impl_t_;
extern const impl_t_ g_impls[];
extern const size_t  g_nimpls;

/* Структура с мусором в байтах выравнивания (tag — 4 байта, дальше 4 байта выравнивания). */
lab_matrix_t make_mat(uint32_t tag, size_t rows, size_t cols, int32_t *data);
/* Независимый эталон: out[j*n+i] = in[i*n+j]. */
void oracle_transpose(const int32_t *in, int32_t *out, size_t n);
/* Независимый расчет ожидаемого статуса (через unsigned __int128). */
int  oracle_status(const lab_matrix_t *m);

/* Проверка журнала вызовов прогресса: монотонность, шаг <= P, последний done == total, число вызовов. */
void check_progress_log(const uint64_t *done, const uint64_t *total, size_t calls, size_t cap, size_t n);

void run_unit_tests(void);
void run_abi_tests(void);
void run_guard_tests(void);
void run_prog_tests(void);

/* --- ассемблерные помощники (tests/abi_wrapper.asm, tests/hostile_cb.asm) --- */
#include "hostile.h"
#endif
