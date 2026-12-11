#include "strmap.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define INITIAL_BUCKETS 16

struct node {
    struct node *next;
    size_t count;
    char key[]; /* flexible array member: node and key in one allocation */
};

struct strmap {
    struct node **buckets;
    size_t nbuckets; /* always a power of two */
    size_t size;
};

/* FNV-1a, 64-bit. */
static uint64_t hash(const char *s) {
    uint64_t h = 14695981039346656037u;
    for (; *s != '\0'; s++) {
        h ^= (unsigned char)*s;
        h *= 1099511628211u;
    }
    return h;
}

struct strmap *strmap_new(void) {
    struct strmap *m = malloc(sizeof *m);
    if (m == NULL) {
        return NULL;
    }
    m->buckets = calloc(INITIAL_BUCKETS, sizeof *m->buckets);
    if (m->buckets == NULL) {
        free(m);
        return NULL;
    }
    m->nbuckets = INITIAL_BUCKETS;
    m->size = 0;
    return m;
}

void strmap_free(struct strmap *m) {
    if (m == NULL) {
        return;
    }
    for (size_t i = 0; i < m->nbuckets; i++) {
        struct node *n = m->buckets[i];
        while (n != NULL) {
            struct node *next = n->next; /* read before freeing */
            free(n);
            n = next;
        }
    }
    free(m->buckets);
    free(m);
}

/* Doubles the bucket array and relinks the existing nodes into it. */
static int grow(struct strmap *m) {
    size_t new_n = m->nbuckets * 2;
    struct node **nb = calloc(new_n, sizeof *nb);
    if (nb == NULL) {
        return -1;
    }
    for (size_t i = 0; i < m->nbuckets; i++) {
        struct node *n = m->buckets[i];
        while (n != NULL) {
            struct node *next = n->next;
            size_t b = hash(n->key) & (new_n - 1);
            n->next = nb[b];
            nb[b] = n;
            n = next;
        }
    }
    free(m->buckets);
    m->buckets = nb;
    m->nbuckets = new_n;
    return 0;
}

int strmap_increment(struct strmap *m, const char *key) {
    size_t b = hash(key) & (m->nbuckets - 1);
    for (struct node *n = m->buckets[b]; n != NULL; n = n->next) {
        if (strcmp(n->key, key) == 0) {
            n->count++;
            return 0;
        }
    }

    /* Grow when the load factor would exceed 3/4 (integer math, no floats). */
    if ((m->size + 1) * 4 > m->nbuckets * 3) {
        if (grow(m) != 0) {
            return -1;
        }
        b = hash(key) & (m->nbuckets - 1);
    }

    size_t len = strlen(key);
    struct node *n = malloc(sizeof *n + len + 1);
    if (n == NULL) {
        return -1;
    }
    memcpy(n->key, key, len + 1);
    n->count = 1;
    n->next = m->buckets[b];
    m->buckets[b] = n;
    m->size++;
    return 0;
}

size_t strmap_size(const struct strmap *m) {
    return m->size;
}

struct strmap_entry *strmap_entries(const struct strmap *m) {
    if (m->size == 0) {
        return NULL;
    }
    struct strmap_entry *e = malloc(m->size * sizeof *e);
    if (e == NULL) {
        return NULL;
    }
    size_t k = 0;
    for (size_t i = 0; i < m->nbuckets; i++) {
        for (const struct node *n = m->buckets[i]; n != NULL; n = n->next) {
            e[k].key = n->key;
            e[k].count = n->count;
            k++;
        }
    }
    return e;
}
