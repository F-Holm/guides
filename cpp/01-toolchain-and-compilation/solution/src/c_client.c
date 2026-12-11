/* A C program calling a function written in C++ (declared extern "C").
 * It must be *linked* with the C++ driver (g++/clang++), which adds the C++
 * standard library that units.cpp needs. */
#include <stdio.h>

double units_km_to_miles(double km); /* defined in units.cpp */

int main(void) {
    printf("42.195 km = %.3f mi\n", units_km_to_miles(42.195));
    return 0;
}
