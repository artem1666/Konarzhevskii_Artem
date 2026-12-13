/* test_main.c — запуск всех тестов части 2.
 *   test_static|test_shared --prog PATH [--seed S] [--quick] [--no-prog] [--no-guard] [--no-oom] [--only unit|abi|guard|prog] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "testlib.h"

int main(int argc, char **argv)
{
    g_cfg.run_prog = 1;
    g_cfg.run_guard = 1;
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    g_cfg.seed = ((uint64_t)ts.tv_sec << 20) ^ (uint64_t)ts.tv_nsec ^ (uint64_t)getpid();
    const char *only = NULL;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--prog") && i + 1 < argc) g_cfg.prog = argv[++i];
        else if (!strcmp(argv[i], "--seed") && i + 1 < argc) g_cfg.seed = strtoull(argv[++i], NULL, 0);
        else if (!strcmp(argv[i], "--only") && i + 1 < argc) only = argv[++i];
        else if (!strcmp(argv[i], "--quick")) g_cfg.quick = 1;
        else if (!strcmp(argv[i], "--no-prog")) g_cfg.run_prog = 0;
        else if (!strcmp(argv[i], "--no-guard")) g_cfg.run_guard = 0;
        else if (!strcmp(argv[i], "--no-oom")) g_cfg.skip_oom = 1;
        else { fprintf(stderr, "test: unknown argument '%s'\n", argv[i]); return 2; }
    }
    if (g_cfg.run_prog && g_cfg.prog == NULL) {
        fprintf(stderr, "test: --prog PATH is required (or --no-prog)\n");
        return 2;
    }
    printf("test seed: %llu  (reproduce: --seed %llu)%s\n", (unsigned long long)g_cfg.seed,
           (unsigned long long)g_cfg.seed, g_cfg.quick ? "  [quick]" : "");
    setvbuf(stdout, NULL, _IOLBF, 0);

#define SEL(name) (only == NULL || !strcmp(only, name))
    if (SEL("unit"))  run_unit_tests();
    if (SEL("abi"))   run_abi_tests();
    if (SEL("guard") && g_cfg.run_guard) run_guard_tests();
    if (SEL("prog") && g_cfg.run_prog)   run_prog_tests();

    printf("\n%d tests, %d failed\n", t_count_total(), t_failed_total());
    return t_failed_total() ? 1 : 0;
}
