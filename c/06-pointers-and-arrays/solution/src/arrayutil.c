#include "arrayutil.h"

void reverse_ints(int *begin, int *end) {
    if (begin == end) {
        return;
    }
    end--; /* now points at the last element */
    while (begin < end) {
        int tmp = *begin;
        *begin++ = *end;
        *end-- = tmp;
    }
}

size_t count_if(const int *v, size_t n, bool (*pred)(int)) {
    size_t count = 0;
    for (const int *end = v + n; v != end; v++) {
        if (pred(*v)) {
            count++;
        }
    }
    return count;
}

static void swap_bytes(unsigned char *a, unsigned char *b, size_t size) {
    for (size_t i = 0; i < size; i++) {
        unsigned char t = a[i];
        a[i] = b[i];
        b[i] = t;
    }
}

void gsort(void *base, size_t n, size_t size, cmp_fn cmp) {
    unsigned char *bytes = base; /* void * has no arithmetic: work in bytes */

    for (size_t i = 1; i < n; i++) {
        /* Sink element i to the left while its neighbour is larger. Only
         * strictly greater neighbours move, which keeps the sort stable. */
        for (size_t j = i; j > 0; j--) {
            unsigned char *prev = bytes + (j - 1) * size;
            unsigned char *cur = bytes + j * size;
            if (cmp(prev, cur) <= 0) {
                break;
            }
            swap_bytes(prev, cur, size);
        }
    }
}

void *gfind(const void *key, const void *base, size_t n, size_t size, cmp_fn cmp) {
    const unsigned char *bytes = base;
    for (size_t i = 0; i < n; i++) {
        const unsigned char *elem = bytes + i * size;
        if (cmp(key, elem) == 0) {
            return (void *)elem; /* same convention as bsearch: drop const on return */
        }
    }
    return NULL;
}

void transpose(const int *in, int *out, size_t rows, size_t cols) {
    for (size_t r = 0; r < rows; r++) {
        for (size_t c = 0; c < cols; c++) {
            out[c * rows + r] = in[r * cols + c];
        }
    }
}
