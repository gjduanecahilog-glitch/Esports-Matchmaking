/// MEMBER 3
#include <stdlib.h>
#include <time.h>
#include "catalog_internal.h"

/* Ceiling for the exact solver: memory and time grow exponentially past this */
#define BALANCE_MAX_M 30

/* ============================================================
 * Internal Helpers
 * ============================================================ */

static long long abs_ll(long long x) {
    return (x < 0) ? -x : x;
}

/* Comparator for qsort: descending int (used by Greedy) */
static int cmp_int_desc(const void *a, const void *b) {
    int va = *(const int *)a;
    int vb = *(const int *)b;
    if (va < vb) return 1;
    if (va > vb) return -1;
    return 0;
}

/* Comparator for qsort: ascending long long (used by D&C Combine) */
static int cmp_ll_asc(const void *a, const void *b) {
    long long va = *(const long long *)a;
    long long vb = *(const long long *)b;
    if (va < vb) return -1;
    if (va > vb) return 1;
    return 0;
}

/* ============================================================
 * 1. Greedy Team Balancer — O(m log m)
 *    Always assigns the next highest-MMR player to the weaker team.
 * ============================================================ */

BalanceResult balance_greedy(LobbyCatalog *cat) {
    BalanceResult res = {0, 0, 0, 0.0};
    if (cat == NULL || cat->size <= 0) {
        return res;
    }

    int m = cat->size;
    int *mmrs = (int *)malloc((size_t)m * sizeof(int));
    if (mmrs == NULL) {
        return res;
    }

    for (int i = 0; i < m; i++) {
        mmrs[i] = cat->data[i].mmr_rating;
    }

    clock_t start = clock();

    /* Sort descending so the strongest players are placed first */
    qsort(mmrs, (size_t)m, sizeof(int), cmp_int_desc);

    long long team_a = 0;
    long long team_b = 0;
    int size_a = 0;
    int size_b = 0;

    for (int i = 0; i < m; i++) {
        /* weaker team picks, unless its roster is already full */
        if (size_b >= m - m / 2 || (size_a < m / 2 && team_a <= team_b)) {
            team_a += mmrs[i];
            size_a++;
        } else {
            team_b += mmrs[i];
            size_b++;
        }
    }

    clock_t end = clock();
    free(mmrs);

    res.team_a_mmr = team_a;
    res.team_b_mmr = team_b;
    res.mmr_gap = abs_ll(team_a - team_b);
    res.time_ms = ((double)(end - start) * 1000.0) / CLOCKS_PER_SEC;
    return res;
}

/* ============================================================
 * 2. Divide-and-Conquer Team Balancer (Meet-in-the-Middle)
 *    Time: O(m * 2^(m/2)) | Guarantees minimum possible MMR gap
 * ============================================================ */

/* Recursively lists every subset of mmrs[idx .. end-1], grouped by team size:
 * row c of out[] holds the sums of the subsets that have exactly c players. */
static void generate_sums(const int *mmrs, int idx, int end, int picked,
                          long long sum, long long *out, int width, int *count) {
    if (idx == end) {
        out[(size_t)picked * width + count[picked]++] = sum;
        return;
    }
    generate_sums(mmrs, idx + 1, end, picked, sum, out, width, count);
    generate_sums(mmrs, idx + 1, end, picked + 1, sum + mmrs[idx], out, width, count);
}

/* Binary search for the index of the first value >= target */
static int lower_bound_ll(const long long *arr, int n, long long target) {
    int low = 0;
    int high = n;
    while (low < high) {
        int mid = low + (high - low) / 2;
        if (arr[mid] < target) {
            low = mid + 1;
        } else {
            high = mid;
        }
    }
    return low;
}

BalanceResult balance_divide_conquer(LobbyCatalog *cat) {
    BalanceResult res = {0, 0, -1, 0.0};   /* mmr_gap = -1 means "not solved" */
    if (cat == NULL || cat->size <= 0 || cat->size > BALANCE_MAX_M) {
        return res;
    }

    int m = cat->size;
    int mid = m / 2;                /* DIVIDE: two halves          */
    int team = m / 2;               /* Team A gets exactly m/2     */
    int width = 1 << (m - mid);     /* room for one row of sums    */
    int mmrs[BALANCE_MAX_M];
    int left_count[BALANCE_MAX_M + 1] = {0};
    int right_count[BALANCE_MAX_M + 1] = {0};
    long long total = 0;

    for (int i = 0; i < m; i++) {
        mmrs[i] = cat->data[i].mmr_rating;
        total += mmrs[i];
    }

    long long *left  = malloc((size_t)(mid + 1) * width * sizeof *left);
    long long *right = malloc((size_t)(m - mid + 1) * width * sizeof *right);
    if (left == NULL || right == NULL) {
        free(left);
        free(right);
        return res;
    }

    clock_t start = clock();

    /* CONQUER */
    generate_sums(mmrs, 0, mid, 0, 0, left, width, left_count);
    generate_sums(mmrs, mid, m, 0, 0, right, width, right_count);
    for (int c = 0; c <= m - mid; c++) {
        qsort(right + (size_t)c * width, (size_t)right_count[c], sizeof *right, cmp_ll_asc);
    }

    /* COMBINE: c players from the left need team - c from the right */
    long long best_a = 0, best_gap = total + 1;
    for (int c = 0; c <= mid && c <= team; c++) {
        int need = team - c;
        if (need > m - mid) continue;
        const long long *row = right + (size_t)need * width;
        for (int i = 0; i < left_count[c]; i++) {
            long long x = left[(size_t)c * width + i];
            int pos = lower_bound_ll(row, right_count[need], total / 2 - x);
            for (int p = pos - 1; p <= pos; p++) {
                if (p < 0 || p >= right_count[need]) continue;
                long long a = x + row[p];
                long long gap = abs_ll(total - 2 * a);
                if (gap < best_gap) {
                    best_gap = gap;
                    best_a = a;
                }
            }
        }
    }

    clock_t end = clock();
    free(left);
    free(right);

    res.team_a_mmr = best_a;
    res.team_b_mmr = total - best_a;
    res.mmr_gap = best_gap;
    res.time_ms = ((double)(end - start) * 1000.0) / CLOCKS_PER_SEC;
    return res;
}
