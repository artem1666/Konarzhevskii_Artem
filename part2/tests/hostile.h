#ifndef HOSTILE_H
#define HOSTILE_H
#include <stddef.h>
#include <stdint.h>
#include "lab.h"

/* Контекст «враждебного» обратного вызова (читается и пишется из ассемблера:
 * смещения генерируются gen/gen_test_abi.c из этого объявления). */
typedef struct hostile_ctx {
    uint64_t  self;        /* должно равняться адресу самой структуры: проверка передачи ctx */
    uint64_t  violations;  /* битовая маска нарушений гарантий ABI на входе */
    uint64_t  calls;       /* число вызовов */
    uint64_t  cap;         /* ёмкость массивов лога */
    uint64_t *done_log;
    uint64_t *total_log;
} hostile_ctx_t;

enum {
    HV_STACK_ALIGN = 1u << 0, /* на входе (RSP + 8) не кратен 16 */
    HV_DF_SET      = 1u << 1, /* флаг направления DF не сброшен */
    HV_CTX_BAD     = 1u << 2, /* первый аргумент не равен ctx, переданному вызывающим */
    HV_LOG_FULL    = 1u << 3  /* лог переполнен */
};

/* Нарушения, которые находит ассемблерная обертка после возврата из вызываемой функции. */
enum {
    AV_RBX = 1u << 0, AV_RBP = 1u << 1, AV_R12 = 1u << 2, AV_R13 = 1u << 3,
    AV_R14 = 1u << 4, AV_R15 = 1u << 5, AV_RSP = 1u << 6, AV_DF = 1u << 7,
    AV_MXCSR = 1u << 8, AV_FPUCW = 1u << 9
};

typedef struct abi_report {
    uint64_t violations;   /* маска AV_* */
    uint64_t rsp_before;
    uint64_t rsp_after;
} abi_report_t;

/* Враждебный обратный вызов: портит всё, что ABI разрешает портить вызываемой функции. */
void hostile_progress(void *ctx, size_t done, size_t total);

typedef lab_result_t (*lab_fn_t)(const lab_matrix_t *, lab_progress_fn, void *);
/* Обертка: заполняет callee-saved регистры «часовыми», меняет управляющие слова MXCSR и x87,
 * вызывает fn(m, cb, ctx), потом проверяет, что всё сохранилось, и возвращает результат fn как есть. */
lab_result_t abi_call(lab_fn_t fn, const lab_matrix_t *m, lab_progress_fn cb, void *ctx, abi_report_t *rep);

/* Заведомо неправильные «вызываемые» функции: проверяют, что обертка и враждебный вызов
 * действительно обнаруживают нарушения (тесты самих тестов). */
lab_result_t bad_clobber_rbx(const lab_matrix_t *, lab_progress_fn, void *);
lab_result_t bad_clobber_r12(const lab_matrix_t *, lab_progress_fn, void *);
lab_result_t bad_set_df(const lab_matrix_t *, lab_progress_fn, void *);
lab_result_t bad_change_mxcsr(const lab_matrix_t *, lab_progress_fn, void *);
lab_result_t bad_change_fpucw(const lab_matrix_t *, lab_progress_fn, void *);
lab_result_t bad_misaligned_call(const lab_matrix_t *, lab_progress_fn, void *);
#endif
