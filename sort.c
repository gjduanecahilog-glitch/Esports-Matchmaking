/// MEMBER 2
#include <stdlib.h>
#include <time.h>
#include "catalog_internal.h"

/* ============================================================
 * Internal Helpers (private to sort.c)
 * ============================================================ */

static void reset_ctx(CmpCtx *ctx) {
    if (ctx != NULL) {
        ctx->comparisons = 0;
        ctx->swaps = 0;
        ctx->time_ms = 0.0;
    }
}

static void swap_players(PlayerSession *a, PlayerSession *b, CmpCtx *ctx) {
    PlayerSession temp = *a;
    *a = *b;
    *b = temp;
    if (ctx != NULL) {
        ctx->swaps++;
    }
}

/* ============================================================
 * 1. Insertion Sort (Iterative, In-Place, Stable)
 *    Best: Omega(n) on sorted | Worst: O(n^2) on reverse
 * ============================================================ */

void sort_insertion(LobbyCatalog *cat, CmpCtx *ctx) {
    reset_ctx(ctx);
    if (cat == NULL || cat->size <= 1) {
        if (cat != NULL) cat->is_sorted = 1;
        return;
    }

    clock_t start = clock();
    PlayerSession *arr = cat->data;
    int n = cat->size;

    for (int i = 1; i < n; i++) {
        PlayerSession key = arr[i];
        int j = i - 1;

        while (j >= 0) {
            if (ctx != NULL) ctx->comparisons++;
            if (arr[j].mmr_rating > key.mmr_rating) {
                arr[j + 1] = arr[j];
                if (ctx != NULL) ctx->swaps++; /* Counts each record shift/move */
                j--;
            } else {
                break;
            }
        }
        arr[j + 1] = key;
    }

    clock_t end = clock();
    if (ctx != NULL) {
        ctx->time_ms = ((double)(end - start) * 1000.0) / CLOCKS_PER_SEC;
    }
    cat->is_sorted = 1;
}

/* ============================================================
 * 2. Merge Sort (Recursive Divide-and-Conquer, Stable)
 *    Always Theta(n log n) | Extra space: O(n) temp buffer
 * ============================================================ */

static void merge_halves(PlayerSession *arr, PlayerSession *temp,
                         int left, int mid, int right, CmpCtx *ctx) {
    int i = left;      /* Index for left half */
    int j = mid + 1;   /* Index for right half */
    int k = left;      /* Index for temp buffer */

    while (i <= mid && j <= right) {
        if (ctx != NULL) ctx->comparisons++;
        if (arr[i].mmr_rating <= arr[j].mmr_rating) {
            temp[k++] = arr[i++];
        } else {
            temp[k++] = arr[j++];
        }
        if (ctx != NULL) ctx->swaps++;
    }

    while (i <= mid) {
        temp[k++] = arr[i++];
        if (ctx != NULL) ctx->swaps++;
    }

    while (j <= right) {
        temp[k++] = arr[j++];
        if (ctx != NULL) ctx->swaps++;
    }

    for (int idx = left; idx <= right; idx++) {
        arr[idx] = temp[idx];
    }
}

static void merge_sort_rec(PlayerSession *arr, PlayerSession *temp,
                           int left, int right, CmpCtx *ctx) {
    if (left >= right) {
        return;
    }
    int mid = left + (right - left) / 2;
    merge_sort_rec(arr, temp, left, mid, ctx);
    merge_sort_rec(arr, temp, mid + 1, right, ctx);
    merge_halves(arr, temp, left, mid, right, ctx);
}

void sort_merge(LobbyCatalog *cat, CmpCtx *ctx) {
    reset_ctx(ctx);
    if (cat == NULL || cat->size <= 1) {
        if (cat != NULL) cat->is_sorted = 1;
        return;
    }

    /* Allocate one shared temp buffer upfront (faster & prevents memory leaks) */
    PlayerSession *temp = (PlayerSession *)malloc((size_t)cat->size * sizeof(PlayerSession));
    if (temp == NULL) {
        return;
    }

    clock_t start = clock();
    merge_sort_rec(cat->data, temp, 0, cat->size - 1, ctx);
    clock_t end = clock();

    free(temp); /* Always free before returning */

    if (ctx != NULL) {
        ctx->time_ms = ((double)(end - start) * 1000.0) / CLOCKS_PER_SEC;
    }
    cat->is_sorted = 1;
}

/* ============================================================
 * 3. Heap Sort (Iterative In-Place Max-Heap)
 *    Always Theta(n log n) | Extra space: O(1)
 * ============================================================ */

static void sift_down(PlayerSession *arr, int n, int root, CmpCtx *ctx) {
    while (1) {
        int largest = root;
        int left = 2 * root + 1;
        int right = 2 * root + 2;

        if (left < n) {
            if (ctx != NULL) ctx->comparisons++;
            if (arr[left].mmr_rating > arr[largest].mmr_rating) {
                largest = left;
            }
        }

        if (right < n) {
            if (ctx != NULL) ctx->comparisons++;
            if (arr[right].mmr_rating > arr[largest].mmr_rating) {
                largest = right;
            }
        }

        if (largest != root) {
            swap_players(&arr[root], &arr[largest], ctx);
            root = largest;
        } else {
            break;
        }
    }
}

void sort_heap(LobbyCatalog *cat, CmpCtx *ctx) {
    reset_ctx(ctx);
    if (cat == NULL || cat->size <= 1) {
        if (cat != NULL) cat->is_sorted = 1;
        return;
    }

    clock_t start = clock();
    PlayerSession *arr = cat->data;
    int n = cat->size;

    /* Step 1: Build Max-Heap in O(n) */
    for (int i = n / 2 - 1; i >= 0; i--) {
        sift_down(arr, n, i, ctx);
    }

    /* Step 2: Pull max element to end and shrink heap */
    for (int end_idx = n - 1; end_idx > 0; end_idx--) {
        swap_players(&arr[0], &arr[end_idx], ctx);
        sift_down(arr, end_idx, 0, ctx);
    }

    clock_t end = clock();
    if (ctx != NULL) {
        ctx->time_ms = ((double)(end - start) * 1000.0) / CLOCKS_PER_SEC;
    }
    cat->is_sorted = 1;
}

/* ============================================================
 * 4. Quick Sort (Recursive, Hoare Partition with Middle Pivot)
 *    Avg: Theta(n log n) | Handles sorted & duplicate MMRs safely
 * ============================================================ */

static int partition_hoare(PlayerSession *arr, int low, int high, CmpCtx *ctx) {
    int pivot = arr[low + (high - low) / 2].mmr_rating;
    int i = low - 1;
    int j = high + 1;

    while (1) {
        do {
            i++;
            if (ctx != NULL) ctx->comparisons++;
        } while (arr[i].mmr_rating < pivot);

        do {
            j--;
            if (ctx != NULL) ctx->comparisons++;
        } while (arr[j].mmr_rating > pivot);

        if (i >= j) {
            return j;
        }
        swap_players(&arr[i], &arr[j], ctx);
    }
}

static void quick_sort_rec(PlayerSession *arr, int low, int high, CmpCtx *ctx) {
    if (low < high) {
        int p = partition_hoare(arr, low, high, ctx);
        quick_sort_rec(arr, low, p, ctx);
        quick_sort_rec(arr, p + 1, high, ctx);
    }
}

void sort_quick(LobbyCatalog *cat, CmpCtx *ctx) {
    reset_ctx(ctx);
    if (cat == NULL || cat->size <= 1) {
        if (cat != NULL) cat->is_sorted = 1;
        return;
    }

    clock_t start = clock();
    quick_sort_rec(cat->data, 0, cat->size - 1, ctx);
    clock_t end = clock();

    if (ctx != NULL) {
        ctx->time_ms = ((double)(end - start) * 1000.0) / CLOCKS_PER_SEC;
    }
    cat->is_sorted = 1;
}
