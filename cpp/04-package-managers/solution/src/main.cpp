// jsonstat: statistics of the numeric fields of a JSON array of objects.
//   jsonstat [--field NAME]... [--json] [FILE]      (FILE defaults to stdin)
#include <cstdlib>
#include <unistd.h>  // isatty
#include <fstream>
#include <iostream>
#include <set>
#include <string>
#include <vector>

#include <CLI/CLI.hpp>
#include <fmt/color.h>
#include <fmt/format.h>
#include <nlohmann/json.hpp>

#include "stats.hpp"

int main(int argc, char *argv[]) {
    CLI::App app{"Statistics of the numeric fields of a JSON array of objects", "jsonstat"};
    std::vector<std::string> fields;
    bool as_json = false;
    std::string path = "-";
    // A vector option would swallow every following argument, the file name
    // included; allow_extra_args(false) makes each -f take one value (it can repeat).
    app.add_option("-f,--field", fields, "Only these fields (repeatable)")->allow_extra_args(false);
    app.add_flag("--json", as_json, "Print the result as JSON");
    app.add_option("file", path, "Input file, or - for stdin");
    app.set_version_flag("--version", "jsonstat 1.0.0");
    CLI11_PARSE(app, argc, argv);  // prints help or an error, and returns from main

    nlohmann::json doc;
    try {
        if (path == "-") {
            doc = nlohmann::json::parse(std::cin);
        } else {
            std::ifstream in(path);
            if (!in) {
                fmt::print(stderr, "jsonstat: cannot open {}\n", path);
                return EXIT_FAILURE;
            }
            doc = nlohmann::json::parse(in);
        }
    } catch (const nlohmann::json::parse_error &e) {
        fmt::print(stderr, "jsonstat: invalid JSON: byte {}\n", e.byte);
        return EXIT_FAILURE;
    }

    std::map<std::string, jsonstat::FieldStats> stats;
    try {
        stats = jsonstat::compute(doc, std::set<std::string>(fields.begin(), fields.end()));
    } catch (const std::invalid_argument &e) {
        fmt::print(stderr, "jsonstat: {}\n", e.what());
        return EXIT_FAILURE;
    }

    if (as_json) {
        fmt::print("{}\n", jsonstat::to_json(stats).dump(2));
        return EXIT_SUCCESS;
    }
    // Bold headers only on a terminal, so the output stays clean in pipes and tests.
    auto header = isatty(1) ? fmt::emphasis::bold : fmt::text_style{};
    fmt::print(header, "{:<12} {:>6} {:>10} {:>10} {:>10}\n", "field", "count", "min", "max", "mean");
    for (const auto &[name, s] : stats) {
        fmt::print("{:<12} {:>6} {:>10.2f} {:>10.2f} {:>10.2f}\n", name, s.count, s.min, s.max, s.mean());
    }
    return EXIT_SUCCESS;
}
