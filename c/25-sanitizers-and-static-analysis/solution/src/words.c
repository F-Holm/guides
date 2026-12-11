/* Fixed: count_words freed nothing; every line leaked its copy. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int count_words(const char *line) {
    char *copy = strdup(line);
    if (copy == NULL) {
        return -1;
    }
    int n = 0;
    char *save;
    for (char *w = strtok_r(copy, " \t\n", &save); w != NULL; w = strtok_r(NULL, " \t\n", &save)) {
        n++;
    }
    free(copy);
    return n;
}

int main(void) {
    char *line = NULL;
    size_t cap = 0;
    const char *sep = "";
    while (getline(&line, &cap, stdin) != -1) {
        printf("%s%d", sep, count_words(line));
        sep = " ";
    }
    putchar('\n');
    free(line);
    return 0;
}
