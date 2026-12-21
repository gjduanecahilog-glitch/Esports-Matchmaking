/// MEMBER 1
#include <stdlib.h>
#include "catalog_internal.h"

LobbyCatalog *catalog_create(int capacity) {
    if (capacity <= 0) {
        capacity = 1;
    }

    LobbyCatalog *cat = (LobbyCatalog *)malloc(sizeof(LobbyCatalog));
    if (cat == NULL) {
        return NULL;
    }

    cat->data = (PlayerSession *)malloc((size_t)capacity * sizeof(PlayerSession));
    if (cat->data == NULL) {
        free(cat);
        return NULL;
    }

    cat->size = 0;
    cat->capacity = capacity;
    cat->is_sorted = 1; /* An empty list is trivially sorted */
    return cat;
}

LobbyCatalog *catalog_clone(LobbyCatalog *src) {
    if (src == NULL) {
        return NULL;
    }

    LobbyCatalog *copy = catalog_create(src->capacity);
    if (copy == NULL) {
        return NULL;
    }

    for (int i = 0; i < src->size; i++) {
        copy->data[i] = src->data[i];
    }

    copy->size = src->size;
    copy->is_sorted = src->is_sorted;
    return copy;
}

void catalog_destroy(LobbyCatalog *cat) {
    if (cat == NULL) {
        return;
    }
    free(cat->data);
    free(cat);
}

void catalog_generate(LobbyCatalog *cat, int count, int dist_mode, unsigned int seed) {
    if (cat == NULL || count < 0) {
        return;
    }
    if (count > cat->capacity) {
        count = cat->capacity;
    }

    srand(seed);
    cat->size = count;

    for (int i = 0; i < count; i++) {
        PlayerSession p;
        p.player_id      = 100000 + i;
        p.ping_ms        = 15 + (rand() % 186);  /* 15 to 200 ms */
        p.queue_wait_sec = rand() % 301;         /* 0 to 300 sec */
        p.region_id      = 1 + (rand() % 4);     /* 1=SEA, 2=NA, 3=EU, 4=KR */

        if (dist_mode == DIST_SORTED) {
            /* Spreads smoothly from 500 to 5000 (naturally includes duplicates at large n) */
            int denom = (count > 1) ? (count - 1) : 1;
            p.mmr_rating = 500 + (int)(((long long)i * 4500) / denom);
        } else if (dist_mode == DIST_REVERSE) {
            int denom = (count > 1) ? (count - 1) : 1;
            p.mmr_rating = 5000 - (int)(((long long)i * 4500) / denom);
        } else {
            /* DIST_RANDOM */
            p.mmr_rating = 500 + (rand() % 4501); /* 500 to 5000 */
        }

        cat->data[i] = p;
    }

    if (dist_mode == DIST_SORTED || count <= 1) {
        cat->is_sorted = 1;
    } else {
        cat->is_sorted = 0;
    }
}

int catalog_append(LobbyCatalog *cat, PlayerSession player) {
    if (cat == NULL || cat->size >= cat->capacity) {
        return 0; /* Failed: full or invalid */
    }

    if (cat->size > 0 && cat->is_sorted == 1) {
        if (player.mmr_rating < cat->data[cat->size - 1].mmr_rating) {
            cat->is_sorted = 0;
        }
    }

    cat->data[cat->size] = player;
    cat->size++;
    return 1; /* Success */
}

int catalog_size(LobbyCatalog *cat) {
    if (cat == NULL) {
        return 0;
    }
    return cat->size;
}

int catalog_is_sorted(LobbyCatalog *cat) {
    if (cat == NULL) {
        return 0;
    }
    return cat->is_sorted;
}

int catalog_verify_sorted(LobbyCatalog *cat) {
    if (cat == NULL) {
        return 0;
    }
    for (int i = 1; i < cat->size; i++) {
        if (cat->data[i - 1].mmr_rating > cat->data[i].mmr_rating) {
            return 0;
        }
    }
    return 1;
}
