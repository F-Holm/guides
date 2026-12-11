#include <errno.h>
#include <stdio.h>
#include <stdlib.h>

#include "errors.h"
#include "log.h"
#include "util.h"

int main(void) {
    int counter = 0;

    LOG_INFO("macrolab " VERSION_STRING " (" COMPILER_STRING ", C %ld)", (long)__STDC_VERSION__);
    LOG_DEBUG("log level %d, counter = %d", LOG_LEVEL, counter++);
    /* LOG_DEBUG's arguments are only evaluated when debug logging is compiled in. */
    printf("counter = %d\n", counter);
    LOG_WARN("no extra arguments: fine under -Wpedantic");

    FILE *f = fopen("/definitely/not/here", "r");
    if (f == NULL) {
        LOG_ERRNO("fopen /definitely/not/here");
    } else {
        fclose(f);
    }

    puts("-- error table --");
    for (int e = APP_OK; e < APP_ERROR_COUNT; e++) {
        printf("%d: %s\n", e, app_strerror((enum app_error)e));
    }
    printf("99: %s\n", app_strerror((enum app_error)99));

    puts("-- _Generic --");
    bool flag = true; /* note: the literal `true` is an int in C17 */
    const char *cs = "const";
    print_any(42);
    print_any(42L);
    print_any(2.5);
    print_any(flag);
    print_any("literal"); /* char[8] decays to char * */
    print_any(cs);
    printf("type_name(1.0f) = %s\n", type_name(1.0f));
    printf("type_name(true) = %s\n", type_name(true));

    int primes[] = {2, 3, 5, 7, 11};
    printf("ARRAY_LEN(primes) = %zu, STR(a + b) = %s\n", ARRAY_LEN(primes), STR(a + b));
    return EXIT_SUCCESS;
}
