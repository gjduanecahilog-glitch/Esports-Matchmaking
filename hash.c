/// MEMBER 3
#include <stdlib.h>
#include <time.h>
#include "engine.h"

/* ============================================================
 * Internal Structures (hidden inside hash.c for encapsulation)
 * ============================================================ */

typedef struct HashNode {
    PlayerSession data;
    struct HashNode *next;
} HashNode;

struct LiveQueue {
    HashNode **buckets;         /* Array of linked-list head pointers */
    int capacity;               /* Number of buckets (M) */
    int count;                  /* Active players currently queued */
    long long total_collisions; /* Inserts landing on a non-empty bucket */
    long long total_probes;     /* Cumulative nodes visited across ops */
};

/* Simple, safe modulo hash function (always returns 0 .. capacity-1) */
static int hash_player_id(int player_id, int capacity) {
    int h = player_id % capacity;
    if (h < 0) {
        h += capacity;
    }
    return h;
}

/* ============================================================
 * Lifecycle: Create & Destroy (Zero Memory Leaks)
 * ============================================================ */

LiveQueue *queue_create(int bucket_capacity) {
    if (bucket_capacity <= 0) {
        bucket_capacity = HASH_CAPACITY;
    }

    LiveQueue *q = (LiveQueue *)malloc(sizeof(LiveQueue));
    if (q == NULL) {
        return NULL;
    }

    /* calloc() sets every bucket pointer to NULL automatically */
    q->buckets = (HashNode **)calloc((size_t)bucket_capacity, sizeof(HashNode *));
    if (q->buckets == NULL) {
        free(q);
        return NULL;
    }

    q->capacity = bucket_capacity;
    q->count = 0;
    q->total_collisions = 0;
    q->total_probes = 0;
    return q;
}

void queue_destroy(LiveQueue *q) {
    if (q == NULL) {
        return;
    }

    /* Walk every bucket and free every node in its linked list */
    for (int i = 0; i < q->capacity; i++) {
        HashNode *curr = q->buckets[i];
        while (curr != NULL) {
            HashNode *next_node = curr->next;
            free(curr);
            curr = next_node;
        }
    }

    free(q->buckets);
    free(q);
}

/* ============================================================
 * Core Operations: Insert, Find, Delete
 * ============================================================ */

int queue_insert(LiveQueue *q, PlayerSession player, HashMetrics *m) {
    if (q == NULL) {
        return 0;
    }

    clock_t start = clock();
    int idx = hash_player_id(player.player_id, q->capacity);
    long long probes = 0;

    /* Step 1: Check for duplicate player_id and update in place if found */
    HashNode *curr = q->buckets[idx];
    while (curr != NULL) {
        probes++;
        if (curr->data.player_id == player.player_id) {
            curr->data = player;
            q->total_probes += probes;

            clock_t end = clock();
            if (m != NULL) {
                m->probes = probes;
                m->time_ms = ((double)(end - start) * 1000.0) / CLOCKS_PER_SEC;
            }
            return 1; /* Updated existing player cleanly */
        }
        curr = curr->next;
    }

    /* Step 2: Count collision if bucket already holds at least one player */
    if (q->buckets[idx] != NULL) {
        q->total_collisions++;
    }

    /* Step 3: Allocate new node and insert at the head of the bucket chain */
    HashNode *node = (HashNode *)malloc(sizeof(HashNode));
    if (node == NULL) {
        return 0; /* Out of memory */
    }

    node->data = player;
    node->next = q->buckets[idx];
    q->buckets[idx] = node;
    q->count++;
    q->total_probes += probes;

    clock_t end = clock();
    if (m != NULL) {
        m->probes = probes;
        m->time_ms = ((double)(end - start) * 1000.0) / CLOCKS_PER_SEC;
    }
    return 1;
}

int queue_find(LiveQueue *q, int player_id, PlayerSession *out, HashMetrics *m) {
    if (q == NULL) {
        return 0;
    }

    clock_t start = clock();
    int idx = hash_player_id(player_id, q->capacity);
    long long probes = 0;
    int found = 0;

    HashNode *curr = q->buckets[idx];
    while (curr != NULL) {
        probes++;
        if (curr->data.player_id == player_id) {
            if (out != NULL) {
                *out = curr->data;
            }
            found = 1;
            break;
        }
        curr = curr->next;
    }

    q->total_probes += probes;
    clock_t end = clock();

    if (m != NULL) {
        m->probes = probes;
        m->time_ms = ((double)(end - start) * 1000.0) / CLOCKS_PER_SEC;
    }
    return found;
}

int queue_delete(LiveQueue *q, int player_id, HashMetrics *m) {
    if (q == NULL) {
        return 0;
    }

    clock_t start = clock();
    int idx = hash_player_id(player_id, q->capacity);
    long long probes = 0;
    int deleted = 0;

    HashNode *prev = NULL;
    HashNode *curr = q->buckets[idx];

    while (curr != NULL) {
        probes++;
        if (curr->data.player_id == player_id) {
            /* Cleanly handle Head, Middle, and Tail deletion cases */
            if (prev == NULL) {
                q->buckets[idx] = curr->next; /* Deleting head node */
            } else {
                prev->next = curr->next;      /* Deleting middle or tail node */
            }
            free(curr);
            q->count--;
            deleted = 1;
            break;
        }
        prev = curr;
        curr = curr->next;
    }

    q->total_probes += probes;
    clock_t end = clock();

    if (m != NULL) {
        m->probes = probes;
        m->time_ms = ((double)(end - start) * 1000.0) / CLOCKS_PER_SEC;
    }
    return deleted;
}

/* ============================================================
 * Snapshot of Load Factor, Collisions, and Max Chain Length
 * ============================================================ */

void queue_get_metrics(LiveQueue *q, HashMetrics *out) {
    if (q == NULL || out == NULL) {
        return;
    }

    int longest = 0;
    for (int i = 0; i < q->capacity; i++) {
        int len = 0;
        HashNode *curr = q->buckets[i];
        while (curr != NULL) {
            len++;
            curr = curr->next;
        }
        if (len > longest) {
            longest = len;
        }
    }

    out->count = q->count;
    out->capacity = q->capacity;
    out->load_factor = (double)q->count / (double)q->capacity;
    out->collisions = q->total_collisions;
    out->probes = q->total_probes;
    out->max_chain = longest;
    out->time_ms = 0.0;
}
