#include <ctype.h>

#include "plugin.h"

static void upper(char *text) {
    for (; *text != '\0'; text++) {
        *text = (char)toupper((unsigned char)*text);
    }
}

TEXTKIT_PLUGIN_EXPORT const struct textkit_plugin textkit_plugin = {
    .api_version = TEXTKIT_PLUGIN_API,
    .name = "upper",
    .transform = upper,
};
