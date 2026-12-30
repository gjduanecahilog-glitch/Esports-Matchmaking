/* Finds the linear/binary crossover on YOUR PC. No clock() inside the loops.
 * Build: gcc -O2 breakeven.c -o breakeven */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#define QUERIES 20000000
static int lin(const int *a, int n, int t) {
    for (int i = 0; i < n; i++) if (a[i] == t) return i;
    return -1;
}
static int bin(const int *a, int n, int t) {   /* same lowest-index logic as search.c */
    int lo = 0, hi = n - 1, res = -1;
    while (lo <= hi) {
        int mid = lo + (hi - lo) / 2;
        if (a[mid] == t) { res = mid; hi = mid - 1; }
        else if (a[mid] < t) lo = mid + 1;
        else hi = mid - 1;
    }
    return res;
}
static double run(int (*f)(const int *, int, int), const int *a, int n, const int *keys) {
    volatile long long sink = 0;
    clock_t s = clock();
    for (int q = 0; q < QUERIES; q++) sink += f(a, n, keys[q & 4095]);
    return (double)(clock() - s) * 1e9 / CLOCKS_PER_SEC / QUERIES;
}
int main(void) {
    int sizes[] = {4, 8, 12, 16, 24, 32, 48, 64, 96, 128, 256};
    static int a[256], keys[4096];
    srand(42);
    puts("N,LinearNs,BinaryNs");
    for (int s = 0; s < 11; s++) {
        int n = sizes[s];
        for (int i = 0; i < n; i++) a[i] = 500 + i * 4500 / (n - 1);
        for (int k = 0; k < 4096; k++) keys[k] = a[rand() % n];
        printf("%d,%.2f,%.2f\n", n, run(lin, a, n, keys), run(bin, a, n, keys));
    }
    return 0;
}
