/* Bug 2 (memory corruption): averages up to MAX_SCORES scores.
 *   ./scores "90 85 77"              3 scores, average 84.00
 *   ./scores "90 85 77 64 88 93"     nonsense: the count changes "by itself" */
#include <stdio.h>

#define MAX_SCORES 5

struct stats {
    int scores[MAX_SCORES];
    int count;
};

static void parse(struct stats *s, const char *text) {
    int value, used;
    s->count = 0;
    while (s->count <= MAX_SCORES && sscanf(text, "%d%n", &value, &used) == 1) {
        s->scores[s->count] = value;
        s->count++;
        text += used;
    }
}

static double average(const struct stats *s) {
    long sum = 0;
    for (int i = 0; i < s->count; i++) {
        sum += s->scores[i];
    }
    return s->count > 0 ? (double)sum / s->count : 0.0;
}

int main(int argc, char *argv[]) {
    struct stats s;
    parse(&s, argc > 1 ? argv[1] : "90 85 77 64 88 93");
    printf("%d scores, average %.2f\n", s.count, average(&s));
    return 0;
}
