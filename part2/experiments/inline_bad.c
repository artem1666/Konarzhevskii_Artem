/*
 * Эксперимент п. 6: намеренно неверные ограничения / clobber в расширенной ассемблерной вставке,
 * которые ломают программу ТОЛЬКО с оптимизацией. Синтаксис Intel (-masm=intel), как во всем репозитории.
 *
 * Сборка: cc -O0|-O2 -masm=intel -DVARIANT=<...> inline_bad.c
 *   VARIANT = 1  правильно: "memory" в clobber
 *   VARIANT = 2  ОШИБКА 1: нет "memory" — компилятор считает, что вставка не трогает память
 *   VARIANT = 3  правильно: выход "=&r" (early clobber)
 *   VARIANT = 4  ОШИБКА 2: выход "=r" без & — компилятор может отдать ему регистр входного операнда
 */
#include <stdio.h>
#include <stdint.h>

#ifndef VARIANT
#define VARIANT 1
#endif

/* ---------- Часть A: "memory" ---------- */
/* Вставка меняет местами a[0] и a[1] через регистр-указатель. Память a[] в операндах не названа,
 * поэтому единственная защита — "memory" в списке clobber. Асм без volatile и с используемыми выходами:
 * компилятор вправе считать его чистой функцией от входных регистров. */
#if VARIANT == 2
#define MEMCLOBBER
#else
#define MEMCLOBBER , "memory"
#endif

typedef struct { int sum; int old0; } pm_t;

__attribute__((noinline)) pm_t probe_memory(int *a)
{
    int t1, t2;
    int before = a[1];                 /* компилятор может запомнить это значение в регистре */
    __asm__(
        "mov    %[t1], dword ptr [%[p]]\n\t"
        "mov    %[t2], dword ptr [%[p] + 4]\n\t"
        "mov    dword ptr [%[p]], %[t2]\n\t"
        "mov    dword ptr [%[p] + 4], %[t1]"
        : [t1] "=&r"(t1), [t2] "=&r"(t2)
        : [p] "r"(a)
        : "cc" MEMCLOBBER);
    pm_t r = { before * 1000 + a[1], t1 };  /* верно: a[1] после обмена == прежний a[0] */
    return r;
}

/* ---------- Часть B: early clobber ---------- */
/* out = x + y: сначала out = x, потом out += y. Выход пишется РАНЬШЕ, чем прочитан вход y.
 * y вычисляется прямо перед вставкой и умирает в ней: компилятор может разместить out в том же регистре. */
#if VARIANT == 4
#define OUTC "=r"
#else
#define OUTC "=&r"
#endif

__attribute__((noinline)) int probe_early(int x, int z)
{
    int y = z * 3 + 1;
    int out;
    __asm__("mov    %0, %1\n\t"
            "add    %0, %2"
            : OUTC(out) : "r"(x), "r"(y) : "cc");
    return out;
}

int main(void)
{
    int a[2] = { 7, 100 };
    pm_t m = probe_memory(a);          /* ожидается 100*1000 + 7 = 100007, old0 = 7 */
    int e = probe_early(30, 4);        /* y = 13, ожидается 30 + 13 = 43 */
    int e2 = probe_early(5, 8);        /* y = 25, ожидается 5 + 25 = 30 */
    printf("memory part: got %d (old0=%d), expected 100007 -> %s\n", m.sum, m.old0, m.sum == 100007 ? "OK" : "WRONG");
    printf("early  part: got %d and %d, expected 43 and 30 -> %s\n", e, e2, (e == 43 && e2 == 30) ? "OK" : "WRONG");
    return 0;
}
