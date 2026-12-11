// logstat [-n N] [FILE]: summary of an access log (stdin when FILE is missing or "-").
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <print>
#include <string>
#include <string_view>
#include <vector>

#include "logstat/logstat.hpp"

namespace {

std::vector<std::string> read_lines(std::istream &in) {
    std::vector<std::string> lines;
    for (std::string line; std::getline(in, line);) {
        lines.push_back(std::move(line));
    }
    return lines;
}

void print_ranked(std::string_view title, const logstat::Ranked &ranked) {
    std::println("{}:", title);
    for (const auto &[key, count] : ranked) {  // structured bindings
        std::println("  {:>5}  {}", count, key);
    }
}

} // namespace

int main(int argc, char *argv[]) {
    std::size_t n = 3;
    std::string path = "-";
    std::vector<std::string_view> args(argv + 1, argv + argc);
    for (std::size_t i = 0; i < args.size(); ++i) {
        if (args[i] == "-n" && i + 1 < args.size()) {
            n = std::stoul(std::string(args[++i]));
        } else if (args[i].starts_with('-') && args[i] != "-") {
            std::println(stderr, "usage: logstat [-n N] [FILE]");
            return EXIT_FAILURE;
        } else {
            path = args[i];
        }
    }

    std::vector<std::string> lines;
    if (path == "-") {
        lines = read_lines(std::cin);
    } else {
        std::ifstream in(path);
        if (!in) {
            std::println(stderr, "logstat: cannot open {}", path);
            return EXIT_FAILURE;
        }
        lines = read_lines(in);
    }

    logstat::Report rep = logstat::build_report(lines, n);
    std::println("requests {}  malformed {}  bytes {}", rep.requests, rep.malformed, rep.bytes);
    std::println("status:");
    for (const auto &[status, count] : rep.by_status) {
        std::println("  {}  {:>5}", status, count);
    }
    print_ranked("top paths", logstat::top_k(rep.by_path, n));
    print_ranked("top clients", logstat::top_k(rep.by_ip, n));
    if (!rep.latencies.empty()) {
        std::println("latency ms: p50 {:.1f}  p90 {:.1f}  p99 {:.1f}", *logstat::percentile(rep.latencies, 50),
                     *logstat::percentile(rep.latencies, 90), *logstat::percentile(rep.latencies, 99));
    }
    std::println("slowest:");
    for (const auto &r : rep.slowest) {
        std::println("  {:>8.1f} ms  {} {} {}", r.ms, r.method, r.path, r.status);
    }
    std::println("clients with 4xx: {}", rep.client_errors);  // std::format prints ranges and sets (C++23)
    return EXIT_SUCCESS;
}
