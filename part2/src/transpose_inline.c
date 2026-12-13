/*
 * transpose_inline.c — реализация со ЗНАЧИТЕЛЬНОЙ ассемблерной вставкой.
 * Цикл по строкам/блокам и обратный вызов — на C. Вставка обменивает один отрезок
 * пар (k <= LAB_P/2 пар, то есть не больше LAB_P элементов) внутри одной строки.
 *
 * Синтаксис вставки — Intel (как во всём репозитории), сборка с -masm=intel.
 */
#include "lab.h"

/*
 * Обменять k пар: *p <-> *q, затем p += 4, q += stride_bytes, k раз. Требуется k >= 1.
 *
 * Ограничения:
 *   "+r"(p), "+r"(q), "+r"(k) — регистры читаются И меняются внутри вставки: без «+» компилятор
 *        считал бы, что после вставки p, q, k прежние (см. experiments/inline_bad.c);
 *   "=&r"(t1), "=&r"(t2)      — временные: «&» (early clobber), потому что запись в них
 *        происходит ДО того, как закончено чтение входов p, q, stride; без «&» компилятор
 *        может отдать t1 тот же регистр, что и stride, и вставка сломает шаг;
 *   "r"(stride_bytes)         — только чтение;
 *   "memory"                  — вставка читает и пишет память матрицы через p и q, которых нет в
 *        списке операндов как «m»: компилятор обязан сбросить закэшированные в регистрах
 *        значения элементов до вставки и перечитать после неё;
 *   "cc"                      — флаги меняются (add, dec).
 */
static inline void swap_segment(int32_t **p, int32_t **q, size_t k, size_t stride_bytes)
{
    int32_t *pp = *p, *qq = *q;
    int32_t t1, t2;
    __asm__ volatile(
        ".Lswap%=:\n\t"
        "mov    %k[t1], dword ptr [%[p]]\n\t"
        "mov    %k[t2], dword ptr [%[q]]\n\t"
        "mov    dword ptr [%[p]], %k[t2]\n\t"
        "mov    dword ptr [%[q]], %k[t1]\n\t"
        "add    %[p], 4\n\t"
        "add    %[q], %[stride]\n\t"
        "dec    %[k]\n\t"
        "jnz    .Lswap%="
        : [p] "+r"(pp), [q] "+r"(qq), [k] "+r"(k), [t1] "=&r"(t1), [t2] "=&r"(t2)
        : [stride] "r"(stride_bytes)
        : "memory", "cc");
    *p = pp;
    *q = qq;
}

lab_result_t lab_transpose_inline(const lab_matrix_t *m, lab_progress_fn cb, void *ctx)
{
    size_t n = 0;
    lab_result_t r = { lab_validate_c(m, &n), 0 };
    if (r.status != LAB_OK)
        return r;

    int32_t *a = m->data;
    const size_t total = n * (n - 1);   /* n = 0 даёт 0 */
    size_t budget = LAB_P / 2;
    size_t swaps = 0;

    for (size_t i = 0; i + 1 < n; i++) {
        int32_t *p = a + i * n + (i + 1);
        int32_t *q = a + (i + 1) * n + i;
        size_t rem = n - 1 - i;
        while (rem != 0) {
            size_t k = rem < budget ? rem : budget;
            swap_segment(&p, &q, k, n * sizeof(int32_t));
            rem -= k;
            budget -= k;
            swaps += k;
            if (budget == 0) {
                if (cb != NULL)
                    cb(ctx, 2 * swaps, total);
                budget = LAB_P / 2;
            }
        }
    }
    if (cb != NULL)
        cb(ctx, 2 * swaps, total);
    r.swaps = swaps;
    return r;
}
