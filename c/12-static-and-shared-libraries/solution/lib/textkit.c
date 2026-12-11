#include "textkit.h"

#include <ctype.h>
#include <stdbool.h>
#include <string.h>

/* Not static, yet not exported: -fvisibility=hidden keeps it out of the
 * dynamic symbol table (check with nm -D). */
bool tk_is_word_char(char c);

bool tk_is_word_char(char c) {
    return isalnum((unsigned char)c) || c == '\'';
}

size_t tk_word_count(const char *s) {
    size_t count = 0;
    bool in_word = false;
    for (; *s != '\0'; s++) {
        bool w = tk_is_word_char(*s);
        if (w && !in_word) {
            count++;
        }
        in_word = w;
    }
    return count;
}

void tk_reverse(char *s) {
    size_t len = strlen(s);
    for (size_t i = 0; i < len / 2; i++) {
        char t = s[i];
        s[i] = s[len - 1 - i];
        s[len - 1 - i] = t;
    }
}

void tk_capitalize(char *s) {
    bool in_word = false;
    for (; *s != '\0'; s++) {
        bool w = tk_is_word_char(*s);
        if (w && !in_word) {
            *s = (char)toupper((unsigned char)*s);
        }
        in_word = w;
    }
}

const char *tk_version(void) {
    return "1.0.0";
}
