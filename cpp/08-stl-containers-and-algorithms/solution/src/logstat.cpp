#include "logstat/logstat.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <functional>
#include <iterator>
#include <numeric>
#include <queue>
#include <ranges>

namespace logstat {

namespace {

// Splits on runs of spaces and tabs.
std::vector<std::string_view> split(std::string_view s) {
    std::vector<std::string_view> out;
    std::size_t i = 0;
    while (true) {
        i = s.find_first_not_of(" \t\r", i);
        if (i == std::string_view::npos) {
            break;
        }
        std::size_t j = s.find_first_of(" \t\r", i);
        out.push_back(s.substr(i, j == std::string_view::npos ? std::string_view::npos : j - i));
        if (j == std::string_view::npos) {
            break;
        }
        i = j;
    }
    return out;
}

template <typename T>
bool to_number(std::string_view s, T &out) {
    auto [end, ec] = std::from_chars(s.data(), s.data() + s.size(), out);
    return ec == std::errc{} && end == s.data() + s.size();
}

} // namespace

std::optional<Request> parse_line(std::string_view line) {
    auto f = split(line);
    if (f.size() != 6) {
        return std::nullopt;
    }
    Request r{std::string(f[0]), std::string(f[1]), std::string(f[2]), 0, 0, 0};
    if (!to_number(f[3], r.status) || r.status < 100 || r.status > 599 || !to_number(f[4], r.bytes) ||
        !to_number(f[5], r.ms) || r.ms < 0) {
        return std::nullopt;
    }
    return r;
}

Report build_report(const std::vector<std::string> &lines, std::size_t keep_slowest) {
    Report rep;
    std::vector<Request> requests;
    requests.reserve(lines.size());  // one allocation instead of ~log2(N)
    for (const std::string &line : lines) {
        if (line.empty() || line.starts_with('#')) {
            continue;
        }
        if (auto r = parse_line(line)) {
            requests.push_back(std::move(*r));
        } else {
            ++rep.malformed;
        }
    }
    rep.requests = requests.size();
    rep.bytes = std::transform_reduce(requests.begin(), requests.end(), std::uint64_t{0}, std::plus<>{},
                                      [](const Request &r) { return r.bytes; });
    for (const Request &r : requests) {
        ++rep.by_status[r.status];  // operator[] inserts 0 the first time
        ++rep.by_path[r.path];
        ++rep.by_ip[r.ip];
        if (r.status >= 400 && r.status < 500) {
            rep.client_errors.insert(r.ip);  // a set ignores duplicates
        }
    }
    rep.latencies.resize(requests.size());
    std::ranges::transform(requests, rep.latencies.begin(), &Request::ms);  // a projection: a pointer to member
    rep.slowest = slowest(requests, keep_slowest);
    return rep;
}

Ranked top_k(const Counts &counts, std::size_t k) {
    Ranked v(counts.begin(), counts.end());
    k = std::min(k, v.size());
    // Sort only the first k positions: O(N log k) instead of O(N log N).
    std::partial_sort(v.begin(), v.begin() + static_cast<std::ptrdiff_t>(k), v.end(), [](const auto &a, const auto &b) {
        return a.second != b.second ? a.second > b.second : a.first < b.first;
    });
    v.resize(k);
    return v;
}

std::optional<double> percentile(std::vector<double> values, double p) {
    if (values.empty()) {
        return std::nullopt;
    }
    // Nearest rank: the smallest value with at least p% of the values <= it.
    auto rank = static_cast<std::size_t>(std::ceil(p / 100.0 * static_cast<double>(values.size())));
    std::size_t idx = rank == 0 ? 0 : rank - 1;
    auto nth = values.begin() + static_cast<std::ptrdiff_t>(idx);
    std::nth_element(values.begin(), nth, values.end());  // O(N) on average
    return *nth;
}

std::vector<Request> slowest(const std::vector<Request> &requests, std::size_t n) {
    // A min-heap of the n slowest seen so far: its top is the fastest of them,
    // the one to evict when a slower request arrives.
    auto faster = [](const Request *a, const Request *b) { return a->ms > b->ms; };
    std::priority_queue<const Request *, std::vector<const Request *>, decltype(faster)> heap(faster);
    for (const Request &r : requests) {
        if (heap.size() < n) {
            heap.push(&r);
        } else if (n > 0 && r.ms > heap.top()->ms) {
            heap.pop();
            heap.push(&r);
        }
    }
    std::vector<Request> out;
    out.reserve(heap.size());
    for (; !heap.empty(); heap.pop()) {
        out.push_back(*heap.top());
    }
    std::ranges::reverse(out);  // the heap yields fastest first
    return out;
}

std::vector<std::string> common_keys(const Counts &a, const Counts &b) {
    auto sorted_keys = [](const Counts &c) {
        auto keys = c | std::views::keys | std::ranges::to<std::vector<std::string>>();
        std::ranges::sort(keys);
        return keys;
    };
    std::vector<std::string> ka = sorted_keys(a), kb = sorted_keys(b), out;
    std::ranges::set_intersection(ka, kb, std::back_inserter(out));
    return out;
}

} // namespace logstat
