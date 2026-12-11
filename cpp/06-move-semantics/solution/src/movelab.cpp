// movelab: counts the copies and moves behind everyday C++ code.
#include <print>
#include <string>
#include <utility>
#include <vector>

#include "movelab/tracked.hpp"
#include "movelab/vec.hpp"

using movelab::counters;
using movelab::ThrowingMoveTracked;
using movelab::Tracked;
using movelab::Vec;

namespace {

void report(const char *what) {
    std::println("{:<52} copies {:>3}  moves {:>3}", what, counters.copies, counters.moves);
    counters.reset();
}

Tracked make_named() {
    Tracked t("named");
    return t;  // NRVO: usually no copy and no move
}

Tracked make_temporary() { return Tracked("temp"); }  // guaranteed elision (C++17)

void by_value(Tracked t) { (void)t; }
void by_const_ref(const Tracked &t) { (void)t; }

template <typename Container>
void grow_to_8(const char *label) {
    Container v;
    for (int i = 0; i < 8; ++i) {
        v.emplace_back("x");
    }
    report(label);
}

} // namespace

int main() {
    counters.reset();
    { Tracked t = make_temporary(); }
    report("return a temporary (guaranteed elision)");
    { Tracked t = make_named(); }
    report("return a named local (NRVO)");

    Tracked a("a");
    counters.reset();
    by_const_ref(a);
    report("pass by const&");
    by_value(a);
    report("pass an lvalue by value");
    by_value(std::move(a));
    report("pass std::move(x) by value");
    by_value(Tracked("t"));
    report("pass a temporary by value");

    const Tracked c("c");
    counters.reset();
    { Tracked t = std::move(c); }  // NOLINT: std::move of a const object copies
    report("std::move of a const object");

    {
        std::vector<Tracked> v;
        v.reserve(4);
        Tracked x("x");
        counters.reset();
        v.push_back(x);
        report("vector::push_back(lvalue)");
        v.push_back(std::move(x));
        report("vector::push_back(std::move(lvalue))");
        v.push_back(Tracked("t"));
        report("vector::push_back(temporary)");
        v.emplace_back("e");
        report("vector::emplace_back(args)");
    }
    counters.reset();
    grow_to_8<std::vector<Tracked>>("std::vector grows to 8, noexcept move");
    grow_to_8<std::vector<ThrowingMoveTracked>>("std::vector grows to 8, move may throw");
    grow_to_8<Vec<Tracked>>("Vec grows to 8, noexcept move");
    grow_to_8<Vec<ThrowingMoveTracked>>("Vec grows to 8, move may throw");

    {
        std::string s(100, 'x');
        std::string t = std::move(s);
        std::println("moved-from std::string: size {} (valid, unspecified; empty in practice)", s.size());  // NOLINT
    }
    return 0;
}
