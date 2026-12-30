/* Proves why prime M = 4099 beats power-of-two M = 4096 on strided IDs.
 * Build: gcc -O2 test_hash_prime.c -o test_hash_prime */
#include <stdio.h>
#include <stdlib.h>

static void test_mod(int M, int n, int stride) {
    int *counts = (int *)calloc((size_t)M, sizeof(int));
    int used = 0, max_chain = 0;

    for (int i = 0; i < n; i++) {
        int id = 100000 + i * stride;
        int idx = id % M;
        if (counts[idx] == 0) used++;
        counts[idx]++;
        if (counts[idx] > max_chain) max_chain = counts[idx];
    }
    printf("M = %4d | Stride = %d | Buckets Used = %4d | Max Chain = %d\n",
           M, stride, used, max_chain);
    free(counts);
}

int main(void) {
    puts("Inserting 2,000 player IDs with stride 8:");
    test_mod(4096, 2000, 8);
    test_mod(4099, 2000, 8);
    return 0;
}