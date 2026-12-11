#pragma once

#include <cstddef>
#include <map>
#include <set>
#include <string>

#include <nlohmann/json.hpp>

namespace jsonstat {

struct FieldStats {
    std::size_t count = 0;
    double min = 0;
    double max = 0;
    double sum = 0;
    double mean() const { return count ? sum / static_cast<double>(count) : 0; }
};

// Statistics of the numeric fields of an array of objects. `only`, when not
// empty, restricts them to those field names. Throws std::invalid_argument if
// `doc` is not an array of objects.
std::map<std::string, FieldStats> compute(const nlohmann::json &doc, const std::set<std::string> &only = {});

nlohmann::json to_json(const std::map<std::string, FieldStats> &stats);

} // namespace jsonstat
