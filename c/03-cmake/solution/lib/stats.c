#include "stats.h"

#include <math.h>

double stats_mean(const double *v, size_t n) {
    double sum = 0.0;
    for (size_t i = 0; i < n; i++) {
        sum += v[i];
    }
    return sum / (double)n;
}

double stats_stddev(const double *v, size_t n) {
    double mean = stats_mean(v, n);
    double acc = 0.0;
    for (size_t i = 0; i < n; i++) {
        double d = v[i] - mean;
        acc += d * d;
    }
    return sqrt(acc / (double)n);
}

double stats_min(const double *v, size_t n) {
    double m = v[0];
    for (size_t i = 1; i < n; i++) {
        if (v[i] < m) {
            m = v[i];
        }
    }
    return m;
}

double stats_max(const double *v, size_t n) {
    double m = v[0];
    for (size_t i = 1; i < n; i++) {
        if (v[i] > m) {
            m = v[i];
        }
    }
    return m;
}
