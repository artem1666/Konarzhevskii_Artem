/*
 * Эксперимент 10.3 (обязательный): счетчик цикла int против unsigned и size_t.
 * Ядро — то же транспонирование (ручной индекс i*n + j), три варианта типа индексов и размера.
 *   int      : переполнение знакового типа — неопределенное поведение (UB): компилятор вправе считать,
 *              что i*n + j не переполняется, и вычислять индексы в 64 битах (расширение индукционной
 *              переменной, продвижение указателей на 4 и 4*n байт без повторных расширений).
 *   unsigned : переполнение определено (по модулю 2^32): компилятор обязан сохранить это поведение,
 *              поэтому индекс считается в 32 битах и каждый раз расширяется нулями до 64 бит.
 *   size_t   : 64 бита, расширять нечего.
 * Сборка и разбор — scripts/analyze.sh (листинги, счетчики инструкций).
 */
#include <stddef.h>
#include <stdint.h>

void tr_int(int32_t *a, int n)
{
    for (int i = 0; i < n; i++)
        for (int j = i + 1; j < n; j++) {
            int32_t t = a[i * n + j];
            a[i * n + j] = a[j * n + i];
            a[j * n + i] = t;
        }
}

void tr_uns(int32_t *a, unsigned n)
{
    for (unsigned i = 0; i < n; i++)
        for (unsigned j = i + 1; j < n; j++) {
            int32_t t = a[i * n + j];
            a[i * n + j] = a[j * n + i];
            a[j * n + i] = t;
        }
}

void tr_siz(int32_t *a, size_t n)
{
    for (size_t i = 0; i < n; i++)
        for (size_t j = i + 1; j < n; j++) {
            int32_t t = a[i * n + j];
            a[i * n + j] = a[j * n + i];
            a[j * n + i] = t;
        }
}

/* Минимальный пример, где расширение индукционной переменной видно особенно ясно: сумма a[i] для int i. */
int sum_int(const int32_t *a, int n)       { int s = 0; for (int i = 0; i < n; i++) s += a[i]; return s; }
int sum_uns(const int32_t *a, unsigned n)  { int s = 0; for (unsigned i = 0; i < n; i++) s += a[i]; return s; }
int sum_siz(const int32_t *a, size_t n)    { int s = 0; for (size_t i = 0; i < n; i++) s += a[i]; return s; }

/* Знаковое переполнение как UB: проверка i + 1 > i для int удаляется при оптимизации. */
int always_greater_int(int i)      { return i + 1 > i; }
int always_greater_uns(unsigned i) { return i + 1 > i; }
