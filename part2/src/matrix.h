#ifndef LAB_MATRIX_H
#define LAB_MATRIX_H
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include "rng.h"

enum { MAT_OK = 0, MAT_OVERFLOW = -1, MAT_NOMEM = -2 };

/* Выделяет n*n int32_t. Размер в байтах считается в size_t с проверкой переполнения;
 * при переполнении память НЕ выделяется. n = 0 -> *out = NULL, MAT_OK. */
int      matrix_alloc(size_t n, int32_t **out);
void     matrix_fill(int32_t *a, size_t n, lab_rng_t *rng, int32_t lo, int32_t hi);
void     matrix_print(FILE *f, const int32_t *a, size_t n);
uint64_t matrix_checksum(const int32_t *a, size_t n); /* FNV-1a 64 по байтам */
#endif
