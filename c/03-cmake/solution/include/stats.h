#ifndef STATS_H
#define STATS_H

#include <stddef.h>

/* All functions require n > 0. */
double stats_mean(const double *v, size_t n);
double stats_stddev(const double *v, size_t n);
double stats_min(const double *v, size_t n);
double stats_max(const double *v, size_t n);

#endif /* STATS_H */
