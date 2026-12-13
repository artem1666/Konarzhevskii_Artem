/*
 * lab.h — публичный интерфейс части 2 (вариант 13: транспонирование квадратной
 * матрицы int32_t на месте).
 *
 * Все подпрограммы следуют System V AMD64 ABI.
 */
#ifndef LAB_H
#define LAB_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Номер N студента в списке группы: в каждой структуре поле tag обязано быть равно LAB_TAG. */
#define LAB_TAG 13u

/* Предел P: между соседними вызовами обратного вызова (и до первого) обрабатывается
 * не больше LAB_P элементов матрицы. Один обмен пары (a[i][j], a[j][i]) двигает 2 элемента. */
#define LAB_P 4096u

/* Коды статуса. */
enum lab_status {
    LAB_OK        = 0,
    LAB_EEMPTY    = 1, /* результат при пустом входе не определен (для транспонирования не используется) */
    LAB_EOVERFLOW = 2, /* размер n*n*4 байт не помещается в size_t */
    LAB_EBADARG   = 3  /* неверный tag, NULL, неквадратная матрица, data == NULL при n > 0 */
};

/*
 * Описание матрицы. Раскладка на x86-64 (проверяется _Static_assert в lab.c и
 * тестом; смещения для ассемблера генерируются из этого файла программой gen/gen_abi.c):
 *
 *   смещение  размер  поле
 *      0        4     tag    (uint32_t)
 *      4        4     -- байты выравнивания (под size_t) --  в тестах заполняются мусором
 *      8        8     rows   (size_t)
 *     16        8     cols   (size_t)
 *     24        8     data   (int32_t *), матрица хранится по строкам, шаг строки = cols
 *   размер 32, выравнивание 8
 */
typedef struct lab_matrix {
    uint32_t tag;
    size_t   rows;
    size_t   cols;
    int32_t *data;
} lab_matrix_t;

/*
 * Результат по значению. 16 байт, оба восьмибайта класса INTEGER -> возвращается в RAX:RDX:
 *   RAX[31:0] = status (старшие 32 бита RAX — байты выравнивания, вызывающий их не читает),
 *   RDX       = swaps  (число обменянных пар = число элементов / 2).
 */
typedef struct lab_result {
    int32_t status;   /* enum lab_status */
    size_t  swaps;
} lab_result_t;

/*
 * Обратный вызов прогресса (вызывается из ассемблерного модуля).
 *   ctx   — пользовательский указатель, передается как есть;
 *   done  — сколько элементов уже перемещено (монотонно не убывает);
 *   total — сколько элементов будет перемещено всего: n*(n-1) (диагональ не двигается).
 * Между соседними вызовами (и до первого) перемещается не больше LAB_P элементов.
 * Последний вызов всегда имеет done == total (в том числе при n = 0 и n = 1: 0 == 0).
 * При статусе, отличном от LAB_OK, обратный вызов не вызывается ни разу.
 * Допускается cb == NULL.
 */
typedef void (*lab_progress_fn)(void *ctx, size_t done, size_t total);

/*
 * Проверка аргументов (экспортируется из ассемблерного модуля).
 * Порядок проверок: m == NULL -> EBADARG; tag != LAB_TAG -> EBADARG; rows != cols -> EBADARG;
 * n == 0 -> OK (data может быть NULL); data == NULL -> EBADARG; n*n*4 > SIZE_MAX -> EOVERFLOW.
 * Данные матрицы не читаются. При OK и n_out != NULL записывает *n_out = n. Иначе *n_out не меняется.
 */
int lab_validate(const lab_matrix_t *m, size_t *n_out);

/* Основная реализация (ассемблер, src/lab_transpose.asm): транспонирование на месте. */
lab_result_t lab_transpose(const lab_matrix_t *m, lab_progress_fn cb, void *ctx);

/* Та же проверка аргументов, написанная на C (используется эталоном и реализацией со вставкой). */
int lab_validate_c(const lab_matrix_t *m, size_t *n_out);

/* Реализация с расширенной ассемблерной вставкой (src/transpose_inline.c). Контракт тот же. */
lab_result_t lab_transpose_inline(const lab_matrix_t *m, lab_progress_fn cb, void *ctx);

/* Эталон на C (src/ref.c), без обратного вызова. Две формы одного и того же цикла. */
lab_result_t lab_ref_transpose_vla(const lab_matrix_t *m);    /* int32_t (*a)[n] */
lab_result_t lab_ref_transpose_manual(const lab_matrix_t *m); /* a[i*n + j] */

/* Чистые ядра эталона (без проверок) — их листинги сравниваются в п. 10 задания. */
void lab_ref_kernel_vla(size_t n, int32_t (*a)[n]);
void lab_ref_kernel_manual(size_t n, int32_t *a);

/* Для тестов и вывода. */
const char *lab_status_name(int status);

#ifdef __cplusplus
}
#endif

#endif /* LAB_H */
