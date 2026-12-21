#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "engine.h"

/* Helper to print readable algorithm names */
static const char *algo_name(int algo) {
    if (algo == ALGO_LINEAR)      return "Linear";
    if (algo == ALGO_BINARY)      return "Binary";
    if (algo == ALGO_SORT_BINARY) return "Sort+Bin";
    return "Unknown";
}

/* Helper to print readable distribution names */
static const char *dist_name(int dist) {
    if (dist == DIST_RANDOM)  return "Random";
    if (dist == DIST_SORTED)  return "Sorted";
    if (dist == DIST_REVERSE) return "Reverse";
    return "Unknown";
}

/* Helper to generate a safe 30-bit random ID (works well on Windows/MinGW) */
static int next_rand_id(void) {
    int hi = rand() & 0x7FFF;
    int lo = rand() & 0x7FFF;
    return (hi * 32768) + lo; /* Range: 0 .. 1,073,741,823 */
}

static void print_check(const char *label, int passed) {
    printf("  [%s] %s\n", passed ? "PASS" : "FAIL", label);
}

/* ============================================================
 * 0. Automated Correctness & Edge-Case Verification
 * ============================================================ */

static void run_correctness_checks(void) {
    printf("\n============================================================\n");
    printf("  0. AUTOMATED CORRECTNESS & EDGE-CASE CHECKS\n");
    printf("============================================================\n");

    SearchMetrics sm;

    /* --- Search Edge Case 1: Empty Catalog --- */
    LobbyCatalog *empty = catalog_create(5);
    int r1 = (search_linear(empty, 1500, &sm) == SEARCH_NOT_FOUND) &&
             (search_binary(empty, 1500, &sm) == SEARCH_NOT_FOUND);
    print_check("Search: Empty lobby (n=0) returns NOT_FOUND", r1);
    catalog_destroy(empty);

    /* --- Search Edge Case 2: Single Element (Hit & Miss) --- */
    LobbyCatalog *one = catalog_create(5);
    PlayerSession p1 = {1, 2000, 30, 10, 1};
    catalog_append(one, p1);
    int r2 = (search_linear(one, 2000, &sm) == 0) &&
             (search_binary(one, 2000, &sm) == 0) &&
             (search_linear(one, 9999, &sm) == SEARCH_NOT_FOUND) &&
             (search_binary(one, 9999, &sm) == SEARCH_NOT_FOUND);
    print_check("Search: Single-player lobby (n=1) hit and miss", r2);
    catalog_destroy(one);

    /* --- Search Edge Case 3: Duplicate Keys & Unsorted Guard --- */
    LobbyCatalog *dups = catalog_create(5);
    PlayerSession d0 = {1, 1000, 20, 5, 1};
    PlayerSession d1 = {2, 1500, 25, 5, 1};
    PlayerSession d2 = {3, 1500, 30, 5, 1};
    PlayerSession d3 = {4, 1500, 35, 5, 1};
    PlayerSession d4 = {5, 2200, 40, 5, 1};
    catalog_append(dups, d0);
    catalog_append(dups, d1);
    catalog_append(dups, d2);
    catalog_append(dups, d3);
    catalog_append(dups, d4);
    int r3 = (search_linear(dups, 1500, &sm) == 1) &&
             (search_binary(dups, 1500, &sm) == 1);
    print_check("Search: Duplicate MMR keys return lowest index (idx=1)", r3);
    catalog_destroy(dups);

    LobbyCatalog *unsorted = catalog_create(50);
    catalog_generate(unsorted, 50, DIST_RANDOM, 42);
    int r4 = (search_binary(unsorted, 1500, &sm) == SEARCH_ERR_UNSORTED);
    print_check("Search: Binary Search rejects unsorted lobby safely", r4);

    search_auto(unsorted, 1500, 50, &sm);
    int r5 = (sm.algo_used == ALGO_SORT_BINARY) && catalog_verify_sorted(unsorted);
    print_check("Search: search_auto switches to Sort+Binary on batch queries", r5);
    catalog_destroy(unsorted);

    /* --- Hash Edge Cases: Duplicate Update + Head/Middle/Tail Chain Delete --- */
    LiveQueue *q = queue_create(HASH_CAPACITY);
    PlayerSession h1 = {10, 1200, 40, 5, 1};
    PlayerSession h2 = {10 + HASH_CAPACITY, 1800, 35, 8, 2};
    PlayerSession h3 = {10 + 2 * HASH_CAPACITY, 2400, 25, 12, 3};
    /* All three force a collision in bucket 10: chain is h3 -> h2 -> h1 */
    queue_insert(q, h1, NULL);
    queue_insert(q, h2, NULL);
    queue_insert(q, h3, NULL);

    /* Update existing player_id (must NOT create a duplicate) */
    h2.mmr_rating = 1950;
    queue_insert(q, h2, NULL);
    HashMetrics hm;
    queue_get_metrics(q, &hm);
    PlayerSession found_p;
    int r6 = (hm.count == 3) &&
             queue_find(q, h2.player_id, &found_p, NULL) &&
             (found_p.mmr_rating == 1950);
    print_check("Hash: Duplicate player_id updates in place (no ghost dupes)", r6);

    /* Delete middle (h2), then head (h3), then tail (h1), then missing */
    int del_mid  = queue_delete(q, h2.player_id, NULL);
    int still_ok = queue_find(q, h1.player_id, NULL, NULL) &&
                   queue_find(q, h3.player_id, NULL, NULL) &&
                   !queue_find(q, h2.player_id, NULL, NULL);
    int del_head = queue_delete(q, h3.player_id, NULL);
    int del_tail = queue_delete(q, h1.player_id, NULL);
    int del_miss = !queue_delete(q, 999999, NULL);
    queue_get_metrics(q, &hm);
    int r7 = del_mid && still_ok && del_head && del_tail && del_miss && (hm.count == 0);
    print_check("Hash: Separate Chaining head/middle/tail deletion & re-linking", r7);
    queue_destroy(q);

    /* --- Balancer Sanity Check: Perfect Split Exists --- */
    LobbyCatalog *bal = catalog_create(4);
    PlayerSession b0 = {1, 1000, 20, 5, 1};
    PlayerSession b1 = {2, 2000, 20, 5, 1};
    PlayerSession b2 = {3, 2000, 20, 5, 1};
    PlayerSession b3 = {4, 1000, 20, 5, 1};
    catalog_append(bal, b0);
    catalog_append(bal, b1);
    catalog_append(bal, b2);
    catalog_append(bal, b3);
    BalanceResult bg = balance_greedy(bal);
    BalanceResult bd = balance_divide_conquer(bal);
    print_check("Balancer: Greedy & D&C find 0-gap split on symmetric lobby",
                bg.mmr_gap == 0 && bd.mmr_gap == 0);
    catalog_destroy(bal);
}

/* ============================================================
 * 1. Search & Break-Even Benchmark
 * ============================================================ */

static void run_search_benchmark(int demo_mode) {
    printf("\n============================================================\n");
    printf("  1. SEARCHING & BREAK-EVEN ANALYSIS (Sorted Lobby)\n");
    printf("============================================================\n");

    int sizes[] = {8, 16, 32, 64, 128, 512, 2000, 10000};
    int num_sizes = 8;
    int repeats = demo_mode ? 2000 : 10000;

    printf("%-7s | %-10s | %-11s | %-10s | %-11s | %-10s\n",
           "N", "Lin Cmp", "Lin ms(all)", "Bin Cmp", "Bin ms(all)", "Auto Pick");
    printf("--------+------------+-------------+------------+-------------+-----------\n");

    for (int s = 0; s < num_sizes; s++) {
        int n = sizes[s];
        LobbyCatalog *cat = catalog_create(n);
        catalog_generate(cat, n, DIST_SORTED, 101);

        int target = 4200; /* Near upper quarter so Linear does realistic work */
        SearchMetrics sm;
        long long lin_cmp = 0, bin_cmp = 0;

        clock_t t0 = clock();
        for (int r = 0; r < repeats; r++) {
            search_linear(cat, target, &sm);
            lin_cmp = sm.comparisons;
        }
        double lin_ms = ((double)(clock() - t0) * 1000.0) / CLOCKS_PER_SEC;

        t0 = clock();
        for (int r = 0; r < repeats; r++) {
            search_binary(cat, target, &sm);
            bin_cmp = sm.comparisons;
        }
        double bin_ms = ((double)(clock() - t0) * 1000.0) / CLOCKS_PER_SEC;

        int pick = search_decide(cat, 1);
        printf("%-7d | %-10lld | %-11.3f | %-10lld | %-11.3f | %-10s\n",
               n, lin_cmp, lin_ms, bin_cmp, bin_ms, algo_name(pick));

        catalog_destroy(cat);
    }

    /* Unsorted Batch Query Break-Even (k Linear vs. 1 Merge Sort + k Binary) */
    printf("\n  Unsorted Batch Break-Even (N = 2000, varying query count k):\n");
    printf("  %-6s | %-15s | %-18s | %-10s\n",
           "k", "k Linear Cmp", "Sort + k Bin Cmp", "Auto Pick");
    printf("  -------+-----------------+--------------------+-----------\n");

    int ks[] = {1, 5, 10, 20, 50, 100};
    for (int i = 0; i < 6; i++) {
        int k = ks[i];
        LobbyCatalog *raw = catalog_create(2000);
        catalog_generate(raw, 2000, DIST_RANDOM, 202);

        int pick = search_decide(raw, k);
        SearchMetrics sm;
        long long total_lin_cmp = 0;
        for (int q = 0; q < k; q++) {
            search_linear(raw, 500 + (q * 41) % 4500, &sm);
            total_lin_cmp += sm.comparisons;
        }

        LobbyCatalog *copy = catalog_clone(raw);
        CmpCtx sctx;
        sort_merge(copy, &sctx);
        long long total_sb_cmp = sctx.comparisons;
        for (int q = 0; q < k; q++) {
            search_binary(copy, 500 + (q * 41) % 4500, &sm);
            total_sb_cmp += sm.comparisons;
        }

        printf("  %-6d | %-15lld | %-18lld | %-10s\n",
               k, total_lin_cmp, total_sb_cmp, algo_name(pick));

        catalog_destroy(copy);
        catalog_destroy(raw);
    }
}

/* ============================================================
 * 2. Sorting Benchmark (4 Sorts x 3 Input Distributions)
 * ============================================================ */

static void run_sort_benchmark(int demo_mode) {
    printf("\n============================================================\n");
    printf("  2. SORTING BENCHMARK (Comparisons, Swaps, Time)\n");
    printf("============================================================\n");

    int demo_sizes[] = {100, 1000, 3000};
    int full_sizes[] = {100, 500, 1000, 2500, 5000, 10000};
    int *sizes = demo_mode ? demo_sizes : full_sizes;
    int num_sizes = demo_mode ? 3 : 6;
    int dists[] = {DIST_RANDOM, DIST_SORTED, DIST_REVERSE};

    printf("%-7s | %-6s | %-10s | %-13s | %-13s | %-9s | %-4s\n",
           "Dist", "N", "Algorithm", "Comparisons", "Swaps/Moves", "Time(ms)", "OK?");
    printf("--------+--------+------------+---------------+---------------+-----------+-----\n");

    for (int d = 0; d < 3; d++) {
        int dist = dists[d];
        for (int s = 0; s < num_sizes; s++) {
            int n = sizes[s];
            LobbyCatalog *base = catalog_create(n);
            catalog_generate(base, n, dist, 303 + (unsigned int)s);

            const char *names[4] = {"Insertion", "Merge", "Heap", "Quick"};
            for (int a = 0; a < 4; a++) {
                LobbyCatalog *work = catalog_clone(base);
                CmpCtx ctx;

                if (a == 0)      sort_insertion(work, &ctx);
                else if (a == 1) sort_merge(work, &ctx);
                else if (a == 2) sort_heap(work, &ctx);
                else             sort_quick(work, &ctx);

                int ok = catalog_verify_sorted(work);
                printf("%-7s | %-6d | %-10s | %-13lld | %-13lld | %-9.3f | %-4s\n",
                       dist_name(dist), n, names[a],
                       ctx.comparisons, ctx.swaps, ctx.time_ms,
                       ok ? "YES" : "NO");

                catalog_destroy(work);
            }
            catalog_destroy(base);
        }
    }
}

/* ============================================================
 * 3. Hash Table Load-Factor Sweep (Separate Chaining)
 * ============================================================ */

static void run_hash_benchmark(int demo_mode) {
    printf("\n============================================================\n");
    printf("  3. HASH TABLE LOAD-FACTOR EVALUATION (M = %d)\n", HASH_CAPACITY);
    printf("============================================================\n");

    double alphas[] = {0.25, 0.50, 0.75, 0.90, 1.50};
    int num_alphas = 5;
    int lookup_ops = demo_mode ? 3000 : 10000;

    printf("%-6s | %-6s | %-10s | %-9s | %-9s | %-9s | %-9s | %-8s\n",
           "Alpha", "Items", "Collisions", "MaxChain", "HitProbe", "TheoryHit", "MissProbe", "Time(ms)");
    printf("-------+--------+------------+-----------+-----------+-----------+-----------+---------\n");

    for (int a = 0; a < num_alphas; a++) {
        double target_alpha = alphas[a];
        int target_count = (int)(target_alpha * HASH_CAPACITY + 0.5);

        LiveQueue *q = queue_create(HASH_CAPACITY);
        int *ids = (int *)malloc((size_t)target_count * sizeof(int));
        if (q == NULL || ids == NULL) {
            queue_destroy(q);
            free(ids);
            return;
        }

        srand(404 + (unsigned int)a);
        int inserted = 0;
        while (inserted < target_count) {
            int pid = next_rand_id();
            if (!queue_find(q, pid, NULL, NULL)) {
                PlayerSession p = {pid, 500 + (rand() % 4501), 30, 10, 1};
                queue_insert(q, p, NULL);
                ids[inserted++] = pid;
            }
        }

        HashMetrics snap;
        queue_get_metrics(q, &snap);

        /* Measure successful lookups */
        long long hit_probes = 0;
        HashMetrics op_m;
        clock_t t0 = clock();
        for (int i = 0; i < lookup_ops; i++) {
            int pick_id = ids[rand() % target_count];
            queue_find(q, pick_id, NULL, &op_m);
            hit_probes += op_m.probes;
        }

        /* Measure unsuccessful lookups (IDs >= 1,073,741,824 never exist in table) */
        long long miss_probes = 0;
        for (int i = 0; i < lookup_ops; i++) {
            int miss_id = 1073741824 + (next_rand_id() % 1000000000);
            queue_find(q, miss_id, NULL, &op_m);
            miss_probes += op_m.probes;
        }
        double elapsed_ms = ((double)(clock() - t0) * 1000.0) / CLOCKS_PER_SEC;

        double avg_hit  = (double)hit_probes / (double)lookup_ops;
        double avg_miss = (double)miss_probes / (double)lookup_ops;
        double theory_hit = 1.0 + (snap.load_factor / 2.0);

        printf("%-6.2f | %-6d | %-10lld | %-9d | %-9.3f | %-9.3f | %-9.3f | %-8.3f\n",
               snap.load_factor, snap.count, snap.collisions, snap.max_chain,
               avg_hit, theory_hit, avg_miss, elapsed_ms);

        free(ids);
        queue_destroy(q);
    }
}

/* ============================================================
 * 4. Team Balancer: Greedy vs. Divide-and-Conquer
 * ============================================================ */

static void run_balancer_benchmark(int demo_mode) {
    printf("\n============================================================\n");
    printf("  4. TEAM BALANCER: GREEDY vs. DIVIDE-AND-CONQUER\n");
    printf("============================================================\n");

    int demo_m[] = {10, 14, 18, 22, 26};
    int full_m[] = {10, 14, 18, 22, 26, 30};
    int *sizes = demo_mode ? demo_m : full_m;
    int num_sizes = demo_mode ? 5 : 6;
    int trials = demo_mode ? 10 : 30;

    printf("%-4s | %-10s | %-10s | %-12s | %-10s | %-10s\n",
           "m", "GreedyGap", "D&C Gap", "GreedyMiss%", "Greedy(ms)", "D&C(ms)");
    printf("-----+------------+------------+--------------+------------+-----------\n");

    for (int s = 0; s < num_sizes; s++) {
        int m = sizes[s];
        double sum_g_gap = 0.0, sum_d_gap = 0.0;
        double sum_g_ms  = 0.0, sum_d_ms  = 0.0;
        int suboptimal_count = 0;

        for (int t = 0; t < trials; t++) {
            LobbyCatalog *lobby = catalog_create(m);
            catalog_generate(lobby, m, DIST_RANDOM, 5000 + (unsigned int)(s * 100 + t));

            BalanceResult bg = balance_greedy(lobby);
            BalanceResult bd = balance_divide_conquer(lobby);

            sum_g_gap += (double)bg.mmr_gap;
            sum_d_gap += (double)bd.mmr_gap;
            sum_g_ms  += bg.time_ms;
            sum_d_ms  += bd.time_ms;

            if (bg.mmr_gap > bd.mmr_gap) {
                suboptimal_count++;
            }
            catalog_destroy(lobby);
        }

        double miss_pct = (100.0 * (double)suboptimal_count) / (double)trials;
        printf("%-4d | %-10.2f | %-10.2f | %-11.1f%% | %-10.4f | %-10.4f\n",
               m,
               sum_g_gap / trials,
               sum_d_gap / trials,
               miss_pct,
               sum_g_ms / trials,
               sum_d_ms / trials);
    }
}

/* ============================================================
 * Public Entry Point Called by main.c
 * ============================================================ */

void bench_run_all(int demo_mode) {
    run_correctness_checks();
    run_search_benchmark(demo_mode);
    run_sort_benchmark(demo_mode);
    run_hash_benchmark(demo_mode);
    run_balancer_benchmark(demo_mode);
    printf("\n============================================================\n");
    printf("  ALL BENCHMARKS COMPLETE (%s)\n",
           demo_mode ? "Fast Live Demo Mode" : "Full Report Mode");
    printf("============================================================\n");
}
