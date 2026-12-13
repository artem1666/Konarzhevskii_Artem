#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cli.h"

const char *impl_name(impl_t i)
{
    switch (i) {
    case IMPL_ASM:        return "asm";
    case IMPL_INLINE:     return "inline";
    case IMPL_REF_MANUAL: return "ref-manual";
    case IMPL_REF_VLA:    return "ref-vla";
    }
    return "?";
}

void cli_usage(void *file)
{
    fprintf((FILE *)file,
        "usage: lab2 [options]\n"
        "  -n, --size N       matrix order, decimal, N >= 0          (default 4)\n"
        "  -s, --seed S       PRNG seed, decimal or 0x-hex, u64      (default: from time, printed)\n"
        "      --min V        lower bound of values, int32           (default -100)\n"
        "      --max V        upper bound of values, int32, >= min   (default 100)\n"
        "  -i, --impl NAME    asm | inline | ref-manual | ref-vla    (default asm)\n"
        "  -q, --quiet        do not print matrices\n"
        "  -p, --progress     print every progress callback call (asm, inline only)\n"
        "  -h, --help         this text\n"
        "exit codes: 0 ok, 1 transpose failed/status != LAB_OK, 2 bad arguments,\n"
        "            3 matrix size overflows size_t, 4 out of memory\n");
}

static int parse_u64(const char *s, int allow_hex, uint64_t *out)
{
    if (s[0] < '0' || s[0] > '9')        /* пусто, пробел, '-', '+' запрещены */
        return -1;
    int base = 10;
    if (allow_hex && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        base = 16;
        s += 2;
        if (*s == '\0')
            return -1;
    }
    char *end;
    errno = 0;
    unsigned long long v = strtoull(s, &end, base);
    if (errno != 0 || *end != '\0')
        return -1;
    *out = v;
    return 0;
}

static int parse_i32(const char *s, int32_t *out)
{
    if (*s == '\0' || *s == ' ')
        return -1;
    char *end;
    errno = 0;
    long long v = strtoll(s, &end, 10);
    if (errno != 0 || *end != '\0' || v < INT32_MIN || v > INT32_MAX)
        return -1;
    *out = (int32_t)v;
    return 0;
}

/* Возвращает значение опции: из "--opt=value" либо из следующего аргумента. NULL, если его нет. */
static const char *opt_value(int argc, char **argv, int *i, const char *eq)
{
    if (eq != NULL)
        return eq + 1;
    if (*i + 1 < argc)
        return argv[++*i];
    return NULL;
}

int cli_parse(int argc, char **argv, cli_opts_t *o, char *err, size_t errsz)
{
    memset(o, 0, sizeof *o);
    o->n = 4;
    o->min = -100;
    o->max = 100;
    o->impl = IMPL_ASM;

    for (int i = 1; i < argc; i++) {
        char name[32];
        const char *a = argv[i];
        const char *eq = strchr(a, '=');
        size_t nl = eq ? (size_t)(eq - a) : strlen(a);
        if (nl >= sizeof name || a[0] != '-') {
            snprintf(err, errsz, "unexpected argument '%s'", a);
            return -1;
        }
        memcpy(name, a, nl);
        name[nl] = '\0';

        int is_flag = !strcmp(name, "-q") || !strcmp(name, "--quiet") ||
                      !strcmp(name, "-p") || !strcmp(name, "--progress") ||
                      !strcmp(name, "-h") || !strcmp(name, "--help");
        if (is_flag) {
            if (eq != NULL) {
                snprintf(err, errsz, "option '%s' takes no value", name);
                return -1;
            }
            if (name[1] == 'q' || name[2] == 'q') o->quiet = 1;
            else if (name[1] == 'p' || name[2] == 'p') o->progress = 1;
            else o->help = 1;
            continue;
        }

        int is_val = !strcmp(name, "-n") || !strcmp(name, "--size") ||
                     !strcmp(name, "-s") || !strcmp(name, "--seed") ||
                     !strcmp(name, "--min") || !strcmp(name, "--max") ||
                     !strcmp(name, "-i") || !strcmp(name, "--impl");
        if (!is_val) {
            snprintf(err, errsz, "unknown option '%s'", name);
            return -1;
        }
        const char *v = opt_value(argc, argv, &i, eq);
        if (v == NULL) {
            snprintf(err, errsz, "option '%s' requires a value", name);
            return -1;
        }
        if (!strcmp(name, "-n") || !strcmp(name, "--size")) {
            uint64_t x;
            if (parse_u64(v, 0, &x) != 0 || x > SIZE_MAX) {
                snprintf(err, errsz, "invalid size '%s' (expected decimal 0..%zu)", v, (size_t)SIZE_MAX);
                return -1;
            }
            o->n = (size_t)x;
        } else if (!strcmp(name, "-s") || !strcmp(name, "--seed")) {
            if (parse_u64(v, 1, &o->seed) != 0) {
                snprintf(err, errsz, "invalid seed '%s'", v);
                return -1;
            }
            o->has_seed = 1;
        } else if (!strcmp(name, "--min")) {
            if (parse_i32(v, &o->min) != 0) {
                snprintf(err, errsz, "invalid --min '%s' (int32 expected)", v);
                return -1;
            }
        } else if (!strcmp(name, "--max")) {
            if (parse_i32(v, &o->max) != 0) {
                snprintf(err, errsz, "invalid --max '%s' (int32 expected)", v);
                return -1;
            }
        } else { /* --impl */
            if (!strcmp(v, "asm")) o->impl = IMPL_ASM;
            else if (!strcmp(v, "inline")) o->impl = IMPL_INLINE;
            else if (!strcmp(v, "ref-manual")) o->impl = IMPL_REF_MANUAL;
            else if (!strcmp(v, "ref-vla")) o->impl = IMPL_REF_VLA;
            else {
                snprintf(err, errsz, "unknown implementation '%s'", v);
                return -1;
            }
        }
    }
    if (o->help)
        return 0;
    if (o->min > o->max) {
        snprintf(err, errsz, "--min (%d) is greater than --max (%d)", o->min, o->max);
        return -1;
    }
    if (o->progress && (o->impl == IMPL_REF_MANUAL || o->impl == IMPL_REF_VLA)) {
        snprintf(err, errsz, "--progress is supported only by --impl asm|inline");
        return -1;
    }
    return 0;
}
