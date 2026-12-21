/// MEMBER 3
#include <stdlib.h>
#include <time.h>
#include "catalog_internal.h"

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

    for (int i = 0; i < m; i++) {
        if (team_a <= team_b) {
            team_a += mmrs[i];
        } else {
            team_b += mmrs[i];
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

/* Recursively generates all subset sums for mmrs[idx .. end-1] */
static void generate_sums(const int *mmrs, int idx, int end,
                          long long current_sum, long long *out, int *out_count) {
    if (idx == end) {
        out[*out_count] = current_sum;
        (*out_count)++;
        return;
    }
    /* Branch 1: put player on Team B (do not add to Team A sum) */
    generate_sums(mmrs, idx + 1, end, current_sum, out, out_count);
    /* Branch 2: put player on Team A (add to Team A sum) */
    generate_sums(mmrs, idx + 1, end, current_sum + mmrs[idx], out, out_count);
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
    BalanceResult res = {0, 0, 0, 0.0};
    if (cat == NULL || cat->size <= 0) {
        return res;
    }

    int m = cat->size;

    /* Safety cap: m > 36 would need huge RAM (> 4 million subset sums per half) */
    if (m > 36) {
        return res;
    }

    int *mmrs = (int *)malloc((size_t)m * sizeof(int));
    if (mmrs == NULL) {
        return res;
    }

    long long total_mmr = 0;
    for (int i = 0; i < m; i++) {
        mmrs[i] = cat->data[i].mmr_rating;
        total_mmr += mmrs[i];
    }

    /* DIVIDE: split lobby into Left Half and Right Half */
    int mid = m / 2;
    int left_n = mid;
    int right_n = m - mid;

    int left_cap  = 1 << left_n;   /* 2^(left_n) */
    int right_cap = 1 << right_n;  /* 2^(right_n) */

    long long *left_sums  = (long long *)malloc((size_t)left_cap * sizeof(long long));
    long long *right_sums = (long long *)malloc((size_t)right_cap * sizeof(long long));
    if (left_sums == NULL || right_sums == NULL) {
        free(mmrs);
        free(left_sums);
        free(right_sums);
        return res;
    }

    clock_t start = clock();

    /* CONQUER: recursively compute all possible Team A totals per half */
    int left_count = 0;
    int right_count = 0;
    generate_sums(mmrs, 0, mid, 0, left_sums, &left_count);
    generate_sums(mmrs, mid, m, 0, right_sums, &right_count);

    /* COMBINE: sort right sums, then binary search best match for each left sum */
    qsort(right_sums, (size_t)right_count, sizeof(long long), cmp_ll_asc);

    long long target = total_mmr / 2;
    long long best_team_a = 0;
    long long best_gap = total_mmr + 1;

    for (int i = 0; i < left_count; i++) {
        long long needed = target - left_sums[i];
        int pos = lower_bound_ll(right_sums, right_count, needed);

        /* Check the candidate at pos (first >= needed) */
        if (pos < right_count) {
            long long team_a = left_sums[i] + right_sums[pos];
            long long gap = abs_ll(total_mmr - 2 * team_a);
            if (gap < best_gap) {
                best_gap = gap;
                best_team_a = team_a;
            }
        }

        /* Also check the candidate right before pos (largest < needed) */
        if (pos > 0) {
            long long team_a = left_sums[i] + right_sums[pos - 1];
            long long gap = abs_ll(total_mmr - 2 * team_a);
            if (gap < best_gap) {
                best_gap = gap;
                best_team_a = team_a;
            }
        }

        if (best_gap == 0) {
            break; /* Cannot beat a perfect 0-MMR gap */
        }
    }

    clock_t end = clock();

    free(mmrs);
    free(left_sums);
    free(right_sums);

    res.team_a_mmr = best_team_a;
    res.team_b_mmr = total_mmr - best_team_a;
    res.mmr_gap = best_gap;
    res.time_ms = ((double)(end - start) * 1000.0) / CLOCKS_PER_SEC;
    return res;
}
