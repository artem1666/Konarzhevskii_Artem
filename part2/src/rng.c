#include "rng.h"

void rng_seed(lab_rng_t *r, uint64_t seed) { r->state = seed; }

uint64_t rng_next(lab_rng_t *r)
{
    uint64_t z = (r->state += 0x9E3779B97F4A7C15ull);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}

int32_t rng_range_i32(lab_rng_t *r, int32_t lo, int32_t hi)
{
    /* Считаем в int64: hi - lo не переполняется. range лежит в [1, 2^32] и помещается в uint64. */
    uint64_t range = (uint64_t)((int64_t)hi - (int64_t)lo) + 1u;
    /* Метод отбраковки: отбрасываем младшие 2^64 mod range значений, остальные делятся поровну. */
    uint64_t limit = (0u - range) % range;   /* range >= 1: деления на ноль нет */
    uint64_t x;
    do {
        x = rng_next(r);
    } while (x < limit);
    return (int32_t)((int64_t)lo + (int64_t)(x % range));
}
