/* Verifies balancer.c equal-roster optimality and BALANCE_MAX_M = 30 ceiling.
 * Build: gcc -O2 catalog.c balancer.c test_balancer_edge.c -o test_bal */
#include <assert.h>
#include <stdio.h>
#include "catalog_internal.h"

int main(void) {
    /* 1. Concrete 3v3 counterexample: Greedy -> gap 200, D&C -> gap 0 */
    int mmrs[6] = {3000, 2900, 2600, 2500, 2200, 2000};
    LobbyCatalog *c6 = catalog_create(6);
    c6->size = 6;
    for (int i = 0; i < 6; i++) {
        c6->data[i].player_id = i + 1;
        c6->data[i].mmr_rating = mmrs[i];
    }
    BalanceResult g6 = balance_greedy(c6);
    BalanceResult d6 = balance_divide_conquer(c6);
    printf("3v3 Counterexample -> Greedy Gap: %lld | D&C Gap: %lld\n",
           g6.mmr_gap, d6.mmr_gap);
    assert(g6.mmr_gap == 200 && d6.mmr_gap == 0);
    catalog_destroy(c6);

    /* 2. Hard Ceiling Proof: m = 30 succeeds, m = 32 returns -1 */
    LobbyCatalog *c30 = catalog_create(30);
    catalog_generate(c30, 30, DIST_RANDOM, 42);
    BalanceResult d30 = balance_divide_conquer(c30);
    assert(d30.mmr_gap >= 0);
    printf("m = 30 (At Ceiling)  -> D&C Gap: %lld (OK, %.2f ms)\n",
           d30.mmr_gap, d30.time_ms);
    catalog_destroy(c30);

    LobbyCatalog *c32 = catalog_create(32);
    catalog_generate(c32, 32, DIST_RANDOM, 42);
    BalanceResult d32 = balance_divide_conquer(c32);
    assert(d32.mmr_gap == -1);
    printf("m = 32 (Past Cap)    -> D&C Gap: %lld (Safely Capped)\n",
           d32.mmr_gap);
    catalog_destroy(c32);

    puts("ALL BALANCER EDGE & CEILING TESTS PASSED.");
    return 0;
}
