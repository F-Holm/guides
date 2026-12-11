// Which compiler, standard library and C++ features is this build using?
#include <print>
#include <version>  // defines the __cpp_lib_* feature-test macros

int main() {
#if defined(__clang__)
    std::println("compiler:  clang {}.{}.{}", __clang_major__, __clang_minor__, __clang_patchlevel__);
#elif defined(__GNUC__)
    std::println("compiler:  gcc {}.{}.{}", __GNUC__, __GNUC_MINOR__, __GNUC_PATCHLEVEL__);
#endif
#if defined(_LIBCPP_VERSION)
    std::println("library:   libc++ {}", _LIBCPP_VERSION);
#elif defined(__GLIBCXX__)
    std::println("library:   libstdc++ {}", __GLIBCXX__);
#endif
    std::println("__cplusplus = {}L", __cplusplus);
#ifdef __cpp_lib_expected
    std::println("std::expected        yes ({}L)", __cpp_lib_expected);
#else
    std::println("std::expected        no");
#endif
#ifdef __cpp_lib_print
    std::println("std::print           yes ({}L)", __cpp_lib_print);
#endif
#ifdef __cpp_lib_ranges
    std::println("ranges               yes ({}L)", __cpp_lib_ranges);
#endif
#ifdef __cpp_lib_modules
    std::println("import std;          yes ({}L)", __cpp_lib_modules);
#else
    std::println("import std;          no (needs extra build support)");
#endif
}
