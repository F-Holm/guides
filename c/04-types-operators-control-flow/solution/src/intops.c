#include "intops.h"

int popcount64(uint64_t x) {
    int count = 0;
    while (x != 0) {
        x &= x - 1; /* clears the lowest set bit */
        count++;
    }
    return count;
}

void to_binary(uint64_t x, char *buf) {
    char *p = buf;
    *p++ = '0';
    *p++ = 'b';

    if (x == 0) {
        *p++ = '0';
    } else {
        int top = 63;
        while (((x >> top) & 1u) == 0) {
            top--;
        }
        for (int bit = top; bit >= 0; bit--) {
            *p++ = ((x >> bit) & 1u) ? '1' : '0';
        }
    }
    *p = '\0';
}

bool add_checked(int64_t a, int64_t b, int64_t *out) {
    if ((b > 0 && a > INT64_MAX - b) || (b < 0 && a < INT64_MIN - b)) {
        return false;
    }
    *out = a + b;
    return true;
}

bool sub_checked(int64_t a, int64_t b, int64_t *out) {
    if ((b < 0 && a > INT64_MAX + b) || (b > 0 && a < INT64_MIN + b)) {
        return false;
    }
    *out = a - b;
    return true;
}

bool mul_checked(int64_t a, int64_t b, int64_t *out) {
    /* Four sign cases; each divides in the direction that cannot overflow. */
    if (a > 0) {
        if (b > 0) {
            if (a > INT64_MAX / b) {
                return false;
            }
        } else if (b < INT64_MIN / a) {
            return false;
        }
    } else {
        if (b > 0) {
            if (a < INT64_MIN / b) {
                return false;
            }
        } else if (a != 0 && b < INT64_MAX / a) {
            return false;
        }
    }
    *out = a * b;
    return true;
}
