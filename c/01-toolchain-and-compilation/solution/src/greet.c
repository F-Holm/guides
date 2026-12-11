#include "greet.h"

#include <stdio.h>

/* static: visible only inside this translation unit (see exercise 05). */
static int count = 0;

void greet(const char *name) {
    printf("Hello, %s!\n", name);
    count++;
}

int greet_count(void) {
    return count;
}
