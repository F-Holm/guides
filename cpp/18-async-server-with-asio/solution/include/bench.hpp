// A load generator for the key-value protocol: many concurrent connections,
// each sending pipelined SET/GET pairs and checking every reply.
#pragma once

#include <chrono>
#include <cstdint>
#include <string>

namespace kvasync {

struct BenchResult {
    unsigned long requests = 0;  // replies received and checked
    unsigned long errors = 0;    // wrong replies, or connections that failed
    std::chrono::duration<double> elapsed{};
    std::string first_error;
};

// Runs `connections` clients at once in one thread; each does `rounds`
// round trips of "SET key i" + "GET key" (two commands in one write).
BenchResult run_bench(const std::string &host, std::uint16_t port, int connections, int rounds);

} // namespace kvasync
