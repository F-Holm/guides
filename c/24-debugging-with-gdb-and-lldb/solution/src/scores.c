/* Fixed bug 2: the loop condition was `count <= MAX_SCORES`, so a sixth score
 * was stored in scores[5], one past the end, which is where `count` lives. */
#include <stdio.h>

#define MAX_SCORES 5

struct stats {
    int scores[MAX_SCORES];
    int count;
};

static void parse(struct stats *s, const char *text) {
    int value, used;
    s->count = 0;
    while (sscanf(text, "%d%n", &value, &used) == 1) {
        if (s->count == MAX_SCORES) {
            fprintf(stderr, "scores: more than %d scores, ignoring the rest\n", MAX_SCORES);
            break;
        }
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
