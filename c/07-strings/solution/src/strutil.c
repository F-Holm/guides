#include "strutil.h"

#include <ctype.h>
#include <string.h>

char *str_trim(char *s) {
    while (isspace((unsigned char)*s)) {
        s++;
    }

    char *end = s + strlen(s);
    while (end > s && isspace((unsigned char)end[-1])) {
        end--;
    }
    *end = '\0';
    return s;
}

bool str_is_identifier(const char *s) {
    if (!(isalpha((unsigned char)*s) || *s == '_')) {
        return false; /* also rejects the empty string */
    }
    for (s++; *s != '\0'; s++) {
        if (!(isalnum((unsigned char)*s) || *s == '_')) {
            return false;
        }
    }
    return true;
}

size_t str_copy(char *dst, size_t size, const char *src) {
    size_t len = strlen(src);
    if (size > 0) {
        size_t n = len < size - 1 ? len : size - 1;
        memcpy(dst, src, n);
        dst[n] = '\0';
    }
    return len;
}
