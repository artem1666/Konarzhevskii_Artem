/* Смещения полей hostile_ctx_t для tests/hostile_cb.asm — из того же объявления, что видит C. */
#include <stdio.h>
#include <stddef.h>
#include "../tests/hostile.h"

int main(void)
{
    printf("; Сгенерировано gen/gen_test_abi.c из tests/hostile.h. Не редактировать.\n");
    printf("%%define HC_SELF        %zu\n", offsetof(hostile_ctx_t, self));
    printf("%%define HC_VIOLATIONS  %zu\n", offsetof(hostile_ctx_t, violations));
    printf("%%define HC_CALLS       %zu\n", offsetof(hostile_ctx_t, calls));
    printf("%%define HC_CAP         %zu\n", offsetof(hostile_ctx_t, cap));
    printf("%%define HC_DONE_LOG    %zu\n", offsetof(hostile_ctx_t, done_log));
    printf("%%define HC_TOTAL_LOG   %zu\n", offsetof(hostile_ctx_t, total_log));
    printf("%%define HV_STACK_ALIGN %u\n", HV_STACK_ALIGN);
    printf("%%define HV_DF_SET      %u\n", HV_DF_SET);
    printf("%%define HV_CTX_BAD     %u\n", HV_CTX_BAD);
    printf("%%define HV_LOG_FULL    %u\n", HV_LOG_FULL);
    printf("%%define AR_VIOLATIONS  %zu\n", offsetof(abi_report_t, violations));
    printf("%%define AR_RSP_BEFORE  %zu\n", offsetof(abi_report_t, rsp_before));
    printf("%%define AR_RSP_AFTER   %zu\n", offsetof(abi_report_t, rsp_after));
    printf("%%define AV_RBX   %u\n", AV_RBX);
    printf("%%define AV_RBP   %u\n", AV_RBP);
    printf("%%define AV_R12   %u\n", AV_R12);
    printf("%%define AV_R13   %u\n", AV_R13);
    printf("%%define AV_R14   %u\n", AV_R14);
    printf("%%define AV_R15   %u\n", AV_R15);
    printf("%%define AV_RSP   %u\n", AV_RSP);
    printf("%%define AV_DF    %u\n", AV_DF);
    printf("%%define AV_MXCSR %u\n", AV_MXCSR);
    printf("%%define AV_FPUCW %u\n", AV_FPUCW);
    return 0;
}
