#ifndef INPUT_H
#define INPUT_H

#include <stddef.h>
#include <stdio.h>

/* Reads whitespace-separated numbers from `in` until EOF or `max` values.
 * Tokens that are not numbers are skipped. Returns how many were stored. */
size_t read_numbers(FILE *in, double *out, size_t max);

#endif /* INPUT_H */
