#include "errors.h"

#include <assert.h>

#include "util.h"

static const char *const messages[] = {
    [APP_OK] = "success",
#define X(name, message) [APP_E_##name] = message,
#include "errors.def"
#undef X
};

static_assert(ARRAY_LEN(messages) == APP_ERROR_COUNT, "error table out of sync with the enum");

const char *app_strerror(enum app_error e) {
    if ((unsigned)e >= APP_ERROR_COUNT) {
        return "unknown error";
    }
    return messages[e];
}
