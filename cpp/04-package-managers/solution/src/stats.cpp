#include "stats.hpp"

#include <algorithm>
#include <stdexcept>

namespace jsonstat {

std::map<std::string, FieldStats> compute(const nlohmann::json &doc, const std::set<std::string> &only) {
    if (!doc.is_array()) {
        throw std::invalid_argument("expected a JSON array of objects");
    }
    std::map<std::string, FieldStats> stats;
    for (const auto &item : doc) {
        if (!item.is_object()) {
            throw std::invalid_argument("expected a JSON array of objects");
        }
        for (const auto &[key, value] : item.items()) {
            if (!value.is_number() || (!only.empty() && !only.contains(key))) {
                continue;  // strings, booleans, null, nested values: not statistics material
            }
            double x = value.get<double>();
            FieldStats &s = stats[key];
            s.min = s.count ? std::min(s.min, x) : x;
            s.max = s.count ? std::max(s.max, x) : x;
            s.sum += x;
            ++s.count;
        }
    }
    return stats;
}

nlohmann::json to_json(const std::map<std::string, FieldStats> &stats) {
    nlohmann::json out = nlohmann::json::object();
    for (const auto &[name, s] : stats) {
        out[name] = {{"count", s.count}, {"min", s.min}, {"max", s.max}, {"mean", s.mean()}};
    }
    return out;
}

} // namespace jsonstat
