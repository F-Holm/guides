/* Uses the Rust library from C. Build it with `make`. */
#include <math.h>
#include <stdio.h>

#include "running_stats.h"

int main(void)
{
    RsStats *stats = rs_new();
    RsSummary summary;

    if (rs_summary(stats, &summary) == RS_STATUS_EMPTY)
        printf("empty: %s\n", rs_last_error());

    const double values[] = {2, 4, 4, 4, 5, 5, 7, 9};
    if (rs_push(stats, values, sizeof values / sizeof *values) != RS_STATUS_OK) {
        fprintf(stderr, "%s\n", rs_last_error());
        return 1;
    }
    if (rs_summary(stats, &summary) == RS_STATUS_OK)
        printf("count=%llu mean=%g variance=%.4f range=%g..%g\n", (unsigned long long)summary.count, summary.mean,
               summary.variance, summary.min, summary.max);

    /* A panic in Rust arrives here as a status. */
    const double bad = NAN;
    if (rs_push(stats, &bad, 1) == RS_STATUS_INVALID)
        printf("invalid: %s\n", rs_last_error());
    if (rs_push(NULL, values, 1) == RS_STATUS_NULL)
        printf("null: %s\n", rs_last_error());

    char *text = rs_describe(stats);
    printf("%s\n", text);
    rs_string_free(text); /* not free(): Rust allocated it */
    rs_free(stats);
    return 0;
}
