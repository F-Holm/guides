#ifndef ARRAYUTIL_H
#define ARRAYUTIL_H

#include <stdbool.h>
#include <stddef.h>

typedef int (*cmp_fn)(const void *a, const void *b);

/* Reverses [begin, end) in place. */
void reverse_ints(int *begin, int *end);

/* Counts the elements of v for which pred returns true. */
size_t count_if(const int *v, size_t n, bool (*pred)(int));

/* Generic, stable insertion sort with the same contract as qsort. */
void gsort(void *base, size_t n, size_t size, cmp_fn cmp);

/* Generic linear search: first element equal to key (cmp == 0), or NULL. */
void *gfind(const void *key, const void *base, size_t n, size_t size, cmp_fn cmp);

/* Transposes a rows x cols matrix stored row by row into out (cols x rows). */
void transpose(const int *in, int *out, size_t rows, size_t cols);

#endif /* ARRAYUTIL_H */
