#ifndef TEXTKIT_H
#define TEXTKIT_H

#include <stddef.h>

/* Symbols marked TK_API are exported from the shared library; everything else
 * is hidden because the library is compiled with -fvisibility=hidden. */
#if defined(__GNUC__)
#define TK_API __attribute__((visibility("default")))
#else
#define TK_API
#endif

TK_API size_t tk_word_count(const char *s);
TK_API void tk_reverse(char *s);
TK_API void tk_capitalize(char *s);
TK_API const char *tk_version(void);

#endif /* TEXTKIT_H */
