// logstat: statistics over web server access logs, one request per line:
//   <ip> <method> <path> <status> <bytes> <milliseconds>
//   203.0.113.7 GET /index.html 200 5120 12.5
#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace logstat {

struct Request {
    std::string ip;
    std::string method;
    std::string path;
    int status = 0;
    std::uint64_t bytes = 0;
    double ms = 0;
};

// Returns std::nullopt for a malformed line (wrong field count, bad numbers).
std::optional<Request> parse_line(std::string_view line);

using Counts = std::unordered_map<std::string, std::size_t>;
using Ranked = std::vector<std::pair<std::string, std::size_t>>;

struct Report {
    std::size_t requests = 0;
    std::size_t malformed = 0;
    std::uint64_t bytes = 0;
    std::map<int, std::size_t> by_status;  // ordered: printed by status code
    Counts by_path;                        // hashed: fast counting, no order needed
    Counts by_ip;
    std::set<std::string> client_errors;   // unique IPs with a 4xx, sorted
    std::vector<double> latencies;
    std::vector<Request> slowest;          // filled by build_report, slowest first
};

Report build_report(const std::vector<std::string> &lines, std::size_t keep_slowest);

// The k largest counts, descending; ties ordered by key. Uses std::partial_sort.
Ranked top_k(const Counts &counts, std::size_t k);

// Nearest-rank percentile (p in [0, 100]) with std::nth_element. Takes a copy:
// nth_element reorders its input. std::nullopt for an empty input.
std::optional<double> percentile(std::vector<double> values, double p);

// The n requests with the largest latency, slowest first, using a bounded
// min-heap (std::priority_queue): O(N log n) time, O(n) memory.
std::vector<Request> slowest(const std::vector<Request> &requests, std::size_t n);

// Removes requests matching pred, in place (std::erase_if); returns how many.
template <typename Pred>
std::size_t drop_if(std::vector<Request> &requests, Pred pred) {
    return std::erase_if(requests, pred);
}

// Keys present in both maps, sorted (std::set_intersection on sorted copies).
std::vector<std::string> common_keys(const Counts &a, const Counts &b);

} // namespace logstat
