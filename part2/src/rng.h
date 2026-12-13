#ifndef LAB_RNG_H
#define LAB_RNG_H
#include <stdint.h>

/* splitmix64: воспроизводимая последовательность, одна и та же в программе и тестах. */
typedef struct lab_rng { uint64_t state; } lab_rng_t;

void     rng_seed(lab_rng_t *r, uint64_t seed);
uint64_t rng_next(lab_rng_t *r);
/* Равномерное int32 из [lo, hi], lo <= hi (иначе поведение не определено: вызывающий проверяет).
 * Метод отбраковки: смещения нет. Деления на ноль нет: range = hi - lo + 1 в [1, 2^32]. */
int32_t  rng_range_i32(lab_rng_t *r, int32_t lo, int32_t hi);
#endif
