#ifndef INTOPS_H
#define INTOPS_H

#include <stdbool.h>
#include <stdint.h>

/* Number of set bits. */
int popcount64(uint64_t x);

/* Writes "0b..." without leading zeros into buf (at least 67 bytes). */
void to_binary(uint64_t x, char *buf);

/* Checked arithmetic: return false (and leave *out untouched) on overflow. */
bool add_checked(int64_t a, int64_t b, int64_t *out);
bool sub_checked(int64_t a, int64_t b, int64_t *out);
bool mul_checked(int64_t a, int64_t b, int64_t *out);

#endif /* INTOPS_H */
