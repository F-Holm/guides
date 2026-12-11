/* "Legacy" C code, used from C++. The extern "C" block makes the C++ compiler
 * expect unmangled C names; a C compiler never sees it (__cplusplus is not defined). */
#ifndef LEGACY_H
#define LEGACY_H

#ifdef __cplusplus
extern "C" {
#endif

double legacy_celsius_to_fahrenheit(double celsius);

#ifdef __cplusplus
}
#endif

#endif /* LEGACY_H */
