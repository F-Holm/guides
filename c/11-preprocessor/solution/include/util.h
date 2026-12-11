#ifndef UTIL_H
#define UTIL_H

#include <stdbool.h>
#include <stdio.h>

#define ARRAY_LEN(a) (sizeof(a) / sizeof((a)[0]))

#define STR(x) #x
#define XSTR(x) STR(x) /* expands x before stringizing it */

#define VERSION_MAJOR 1
#define VERSION_MINOR 4
#define VERSION_PATCH 2
#define VERSION_STRING XSTR(VERSION_MAJOR) "." XSTR(VERSION_MINOR) "." XSTR(VERSION_PATCH)

/* Compiler identification. Clang also defines __GNUC__, so test it first. */
#if defined(__clang__)
#define COMPILER_STRING "clang " XSTR(__clang_major__) "." XSTR(__clang_minor__) "." XSTR(__clang_patchlevel__)
#elif defined(__GNUC__)
#define COMPILER_STRING "gcc " XSTR(__GNUC__) "." XSTR(__GNUC_MINOR__) "." XSTR(__GNUC_PATCHLEVEL__)
#else
#define COMPILER_STRING "unknown compiler"
#endif

static inline void print_int(int x) { printf("int %d\n", x); }
static inline void print_long(long x) { printf("long %ldL\n", x); }
static inline void print_double(double x) { printf("double %.3f\n", x); }
static inline void print_bool(bool x) { printf("bool %s\n", x ? "true" : "false"); }
static inline void print_str(const char *x) { printf("string \"%s\"\n", x); }

#define print_any(x) _Generic((x), \
    int: print_int,                \
    long: print_long,              \
    double: print_double,          \
    bool: print_bool,              \
    char *: print_str,             \
    const char *: print_str)(x)

#define type_name(x) _Generic((x), \
    int: "int",                    \
    long: "long",                  \
    double: "double",              \
    bool: "bool",                  \
    char *: "char *",              \
    const char *: "const char *",  \
    default: "something else")

#endif /* UTIL_H */
