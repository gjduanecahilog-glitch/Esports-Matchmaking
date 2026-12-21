/// MEMBER 1
#include <stddef.h>
#include <time.h>
#include "catalog_internal.h"

static void reset_search_metrics(SearchMetrics *m, int algo) {
    if (m != NULL) {
        m->comparisons = 0;
        m->time_ms = 0.0;
        m->algo_used = algo;
    }
}

int search_linear(LobbyCatalog *cat, int target_mmr, SearchMetrics *m) {
    reset_search_metrics(m, ALGO_LINEAR);

    if (cat == NULL || cat->size == 0) {
        return SEARCH_NOT_FOUND;
    }

    clock_t start = clock();
    int found_index = SEARCH_NOT_FOUND;

    for (int i = 0; i < cat->size; i++) {
        if (m != NULL) {
            m->comparisons++;
        }
        if (cat->data[i].mmr_rating == target_mmr) {
            found_index = i;
            break; /* Returns first (lowest) matching index on duplicates */
        }
    }

    clock_t end = clock();
    if (m != NULL) {
        m->time_ms = ((double)(end - start) * 1000.0) / CLOCKS_PER_SEC;
    }

    return found_index;
}

int search_binary(LobbyCatalog *cat, int target_mmr, SearchMetrics *m) {
    reset_search_metrics(m, ALGO_BINARY);

    if (cat == NULL || cat->size == 0) {
        return SEARCH_NOT_FOUND;
    }

    /* Safety guard: Binary Search requires sorted data */
    if (!cat->is_sorted) {
        return SEARCH_ERR_UNSORTED;
    }

    clock_t start = clock();
    int low = 0;
    int high = cat->size - 1;
    int result = SEARCH_NOT_FOUND;

    while (low <= high) {
        int mid = low + (high - low) / 2; /* Prevents (low + high) overflow */
        int mid_val = cat->data[mid].mmr_rating;

        if (m != NULL) {
            m->comparisons++;
        }

        if (mid_val == target_mmr) {
            result = mid;
            high = mid - 1; /* Keep checking left to return lowest duplicate index */
        } else if (mid_val < target_mmr) {
            low = mid + 1;
        } else {
            high = mid - 1;
        }
    }

    clock_t end = clock();
    if (m != NULL) {
        m->time_ms = ((double)(end - start) * 1000.0) / CLOCKS_PER_SEC;
    }

    return result;
}

int search_decide(LobbyCatalog *cat, int expected_queries) {
    if (cat == NULL || cat->size <= 1) {
        return ALGO_LINEAR;
    }

    if (cat->is_sorted) {
        /* On tiny arrays, Linear Search avoids Binary Search loop/branch overhead */
        if (cat->size < BREAK_EVEN_N) {
            return ALGO_LINEAR;
        }
        return ALGO_BINARY;
    } else {
        /* Unsorted: only pay the O(n log n) sort cost if we have enough queries */
        if (expected_queries >= BREAK_EVEN_K && cat->size >= BREAK_EVEN_N) {
            return ALGO_SORT_BINARY;
        }
        return ALGO_LINEAR;
    }
}

int search_auto(LobbyCatalog *cat, int target_mmr, int expected_queries, SearchMetrics *m) {
    int decision = search_decide(cat, expected_queries);

    if (decision == ALGO_LINEAR) {
        return search_linear(cat, target_mmr, m);
    }

    if (decision == ALGO_BINARY) {
        return search_binary(cat, target_mmr, m);
    }

    /* ALGO_SORT_BINARY: sort once with Merge Sort, then run Binary Search */
    CmpCtx sort_ctx;
    sort_merge(cat, &sort_ctx);

    int idx = search_binary(cat, target_mmr, m);
    if (m != NULL) {
        m->algo_used = ALGO_SORT_BINARY;
        m->time_ms += sort_ctx.time_ms; /* Include upfront sorting time */
    }
    return idx;
}
