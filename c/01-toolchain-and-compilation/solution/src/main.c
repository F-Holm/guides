#include <stdio.h>

#include "greet.h"

int main(int argc, char *argv[]) {
    if (argc < 2) {
        greet("world");
    } else {
        for (int i = 1; i < argc; i++) {
            greet(argv[i]);
        }
    }
    printf("Greeted %d time(s).\n", greet_count());
    return 0;
}
