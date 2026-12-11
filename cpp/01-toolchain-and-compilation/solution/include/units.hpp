// Unit conversions. Overloads and a namespace: look at the symbol names with
// `make symbols` to see how C++ encodes them (name mangling).
#pragma once

#include <optional>
#include <string_view>

namespace units {

enum class Length { meter, kilometer, mile, foot };
enum class Temperature { celsius, fahrenheit, kelvin };

// Two overloads with the same name: only their parameter types differ.
double convert(double value, Length from, Length to);
double convert(double value, Temperature from, Temperature to);

std::optional<Length> parse_length(std::string_view name);
std::optional<Temperature> parse_temperature(std::string_view name);

std::string_view symbol(Length unit);
std::string_view symbol(Temperature unit);

} // namespace units

// A C-compatible entry point: no mangling, no overloading, no exceptions.
// C code can call it (see src/c_client.c).
extern "C" double units_km_to_miles(double km) noexcept;
