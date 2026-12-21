#ifndef CATALOG_INTERNAL_H
#define CATALOG_INTERNAL_H

#include "engine.h"

/* Hidden definition of LobbyCatalog.
 * Only library .c files include this — NEVER include this in main.c!
 */
struct LobbyCatalog {
    PlayerSession *data;
    int size;
    int capacity;
    int is_sorted;  /* 1 = sorted ascending by mmr_rating, 0 = not guaranteed */
};

#endif
