#include "plugin.h"

static void rot13(char *text) {
    for (; *text != '\0'; text++) {
        char c = *text;
        if (c >= 'a' && c <= 'z') {
            *text = (char)('a' + (c - 'a' + 13) % 26);
        } else if (c >= 'A' && c <= 'Z') {
            *text = (char)('A' + (c - 'A' + 13) % 26);
        }
    }
}

TEXTKIT_PLUGIN_EXPORT const struct textkit_plugin textkit_plugin = {
    .api_version = TEXTKIT_PLUGIN_API,
    .name = "rot13",
    .transform = rot13,
};
