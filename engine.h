#ifndef ENGINE_H
#define ENGINE_H

/* ============================================================
 * 1. Simple Constants (1 = True/Success, 0 = False/Fail)
 * ============================================================ */

#define HASH_CAPACITY 4099   /* Prime number of buckets for Separate Chaining */

/* Input distributions for sorting benchmarks */
#define DIST_RANDOM  0
#define DIST_SORTED  1
#define DIST_REVERSE 2

/* Search return codes (0 or higher = valid array index) */
#define SEARCH_NOT_FOUND    -1
#define SEARCH_ERR_UNSORTED -2

/* Which search algorithm search_auto() picked */
#define ALGO_LINEAR      1
#define ALGO_BINARY      2
#define ALGO_SORT_BINARY 3

/* Break-even thresholds (update after Week 2 tests!) */
#define BREAK_EVEN_N 32
#define BREAK_EVEN_K 20

/* ============================================================
 * 2. Data Structures & Opaque Handles
 * ============================================================ */

/* One player record in our Esports Matchmaking system */
typedef struct {
    int player_id;       /* Unique ID (used by hash table) */
    int mmr_rating;      /* Skill rating 500-5000 (used by sort/search/balance) */
    int ping_ms;         /* Latency in ms */
    int queue_wait_sec;  /* Wait time in seconds */
    int region_id;       /* 1=SEA, 2=NA, 3=EU, 4=KR */
} PlayerSession;

/* Opaque boundaries: main.c cannot touch the internal arrays directly */
typedef struct LobbyCatalog LobbyCatalog;
typedef struct LiveQueue    LiveQueue;

/* Counters for Sorting (reset to 0 before each sort) */
typedef struct {
    long long comparisons;
    long long swaps;
    double    time_ms;
} CmpCtx;

/* Counters for Searching */
typedef struct {
    long long comparisons;
    double    time_ms;
    int       algo_used;  /* ALGO_LINEAR, ALGO_BINARY, or ALGO_SORT_BINARY */
} SearchMetrics;

/* Counters for Hash Table (Separate Chaining) */
typedef struct {
    int       count;        /* Active players in queue */
    int       capacity;     /* Total buckets */
    double    load_factor;  /* alpha = count / capacity */
    long long collisions;   /* Inserts hitting a non-empty bucket */
    long long probes;       /* Total linked-list nodes visited */
    int       max_chain;    /* Longest linked list (worst-case delay) */
    double    time_ms;
} HashMetrics;

/* Output for Team Balancer (Greedy vs. Divide-and-Conquer) */
typedef struct {
    long long team_a_mmr;
    long long team_b_mmr;
    long long mmr_gap;      /* |team_a_mmr - team_b_mmr| (0 = perfect match) */
    double    time_ms;
} BalanceResult;

/* ============================================================
 * 3. Catalog Functions (catalog.c — Member 1)
 * ============================================================ */

LobbyCatalog *catalog_create(int capacity);
LobbyCatalog *catalog_clone(LobbyCatalog *src);
void          catalog_destroy(LobbyCatalog *cat);

void catalog_generate(LobbyCatalog *cat, int count, int dist_mode, unsigned int seed);
int  catalog_append(LobbyCatalog *cat, PlayerSession player);
int  catalog_size(LobbyCatalog *cat);
int  catalog_is_sorted(LobbyCatalog *cat);
int  catalog_verify_sorted(LobbyCatalog *cat);

/* ============================================================
 * 4. Search Functions (search.c — Member 1)
 *    Returns matching index (>= 0), or SEARCH_NOT_FOUND (-1)
 * ============================================================ */

int search_linear(LobbyCatalog *cat, int target_mmr, SearchMetrics *m);
int search_binary(LobbyCatalog *cat, int target_mmr, SearchMetrics *m);
int search_decide(LobbyCatalog *cat, int expected_queries);
int search_auto(LobbyCatalog *cat, int target_mmr, int expected_queries, SearchMetrics *m);

/* ============================================================
 * 5. Sorting Functions (sort.c — Member 2)
 *    All sort ascending by mmr_rating and fill in *ctx
 * ============================================================ */

void sort_insertion(LobbyCatalog *cat, CmpCtx *ctx);
void sort_merge(LobbyCatalog *cat, CmpCtx *ctx);
void sort_heap(LobbyCatalog *cat, CmpCtx *ctx);
void sort_quick(LobbyCatalog *cat, CmpCtx *ctx);

/* ============================================================
 * 6. Hash Table Functions — Separate Chaining (hash.c — Member 3)
 * ============================================================ */

LiveQueue *queue_create(int bucket_capacity);
void       queue_destroy(LiveQueue *q);

int  queue_insert(LiveQueue *q, PlayerSession player, HashMetrics *m);
int  queue_find(LiveQueue *q, int player_id, PlayerSession *out, HashMetrics *m);
int  queue_delete(LiveQueue *q, int player_id, HashMetrics *m);
void queue_get_metrics(LiveQueue *q, HashMetrics *out);

/* ============================================================
 * 7. Team Balancer (balancer.c — Member 3)
 * ============================================================ */

BalanceResult balance_greedy(LobbyCatalog *cat);
BalanceResult balance_divide_conquer(LobbyCatalog *cat);

/* ============================================================
 * 8. Benchmark Runner (bench.c — Team)
 *    demo_mode = 1 for fast live defense; 0 for full report data
 * ============================================================ */

void bench_run_all(int demo_mode);

#endif
