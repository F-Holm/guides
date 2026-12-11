#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "plugin.h"
#include "textkit.h"

/* Returns a heap copy of s (strdup is POSIX/C23, so spell it out). */
static char *copy(const char *s) {
    size_t n = strlen(s) + 1;
    char *c = malloc(n);
    if (c != NULL) {
        memcpy(c, s, n);
    }
    return c;
}

static int run_plugin(const char *path, char *text) {
    void *handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);
    if (handle == NULL) {
        fprintf(stderr, "textapp: %s\n", dlerror());
        return -1;
    }

    const struct textkit_plugin *p = dlsym(handle, "textkit_plugin");
    if (p == NULL) {
        fprintf(stderr, "textapp: %s: no textkit_plugin symbol\n", path);
    } else if (p->api_version != TEXTKIT_PLUGIN_API) {
        fprintf(stderr, "textapp: %s: plugin API %d, expected %d\n", path, p->api_version,
                TEXTKIT_PLUGIN_API);
    } else {
        p->transform(text);
        printf("[%s] %s\n", p->name, text);
    }

    dlclose(handle); /* p must not be used after this: its memory is unmapped */
    return 0;
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        fprintf(stderr, "usage: textapp \"<text>\" [plugin.so ...]\n");
        return EXIT_FAILURE;
    }

    char *cap = copy(argv[1]);
    char *rev = copy(argv[1]);
    char *piped = copy(argv[1]);
    if (cap == NULL || rev == NULL || piped == NULL) {
        fprintf(stderr, "textapp: out of memory\n");
        free(cap);
        free(rev);
        free(piped);
        return EXIT_FAILURE;
    }

    tk_capitalize(cap);
    tk_reverse(rev);
    printf("textkit %s\n", tk_version());
    printf("words:       %zu\n", tk_word_count(argv[1]));
    printf("capitalized: %s\n", cap);
    printf("reversed:    %s\n", rev);

    for (int i = 2; i < argc; i++) {
        run_plugin(argv[i], piped); /* each plugin transforms the previous result */
    }

    free(cap);
    free(rev);
    free(piped);
    return EXIT_SUCCESS;
}
