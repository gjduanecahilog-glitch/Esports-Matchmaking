/* Checks whether equal-MMR players keep their original arrival order (stability).
 * Build: gcc -O2 catalog.c sort.c test_sort_stability.c -o test_stab */
#include <stdio.h>
#include "catalog_internal.h"

static int is_stable(const LobbyCatalog *cat) {
    for (int i = 1; i < cat->size; i++) {
        if (cat->data[i].mmr_rating == cat->data[i - 1].mmr_rating &&
            cat->data[i].player_id < cat->data[i - 1].player_id) {
            return 0; /* Tied MMR swapped out of original arrival order */
        }
    }
    return 1;
}

static void run_check(const char *name, void (*fn)(LobbyCatalog *, CmpCtx *)) {
    int mmrs[8] = {2500, 1500, 2500, 3000, 2500, 1500, 2500, 1000};
    LobbyCatalog *cat = catalog_create(8);
    cat->size = 8;
    for (int i = 0; i < 8; i++) {
        cat->data[i].player_id = i + 1; /* Ascending arrival IDs */
        cat->data[i].mmr_rating = mmrs[i];
    }
    CmpCtx ctx = {0, 0, 0.0};
    fn(cat, &ctx);
    printf("%-14s -> %s\n", name, is_stable(cat) ? "STABLE" : "UNSTABLE");
    catalog_destroy(cat);
}

int main(void) {
    run_check("Insertion Sort", sort_insertion);
    run_check("Merge Sort",     sort_merge);
    run_check("Heap Sort",      sort_heap);
    run_check("Quick Sort",     sort_quick);
    return 0;
}