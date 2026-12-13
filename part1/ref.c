/* Эталон на C для сравнения с ассемблером (часть 1, п. 9): макс. серия нулей в 32 битах. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

__attribute__((noinline)) uint8_t solve_c(uint32_t x)
{
    uint8_t best = 0, cur = 0;
    for (int i = 0; i < 32; i++) {
        if ((x >> i) & 1)
            cur = 0;
        else {
            cur++;
            if (cur > best)
                best = cur;
        }
    }
    return best;
}

int main(int argc, char **argv)
{
    uint32_t x = argc > 1 ? (uint32_t)strtoul(argv[1], 0, 0) : 0x00F0F00Fu;
    printf("%u\n", solve_c(x));
    return 0;
}
