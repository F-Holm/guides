#ifndef ERRORS_H
#define ERRORS_H

enum app_error {
    APP_OK,
#define X(name, message) APP_E_##name,
#include "errors.def"
#undef X
    APP_ERROR_COUNT
};

const char *app_strerror(enum app_error e);

#endif /* ERRORS_H */
