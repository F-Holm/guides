// kvbench: load-tests a key-value server (kvasync, or exercise 17's kvserver).
//   kvbench [-H host] [-p port] [-c connections] [-n rounds]
#include "bench.hpp"

#include <cstdlib>
#include <exception>
#include <iostream>
#include <print>
#include <string>
#include <unistd.h>

int main(int argc, char **argv) {
    std::string host = "localhost";
    int port = 7878, connections = 100, rounds = 100;
    for (int opt; (opt = ::getopt(argc, argv, "H:p:c:n:")) != -1;) {
        try {
            switch (opt) {
            case 'H': host = optarg; break;
            case 'p': port = std::stoi(optarg); break;
            case 'c': connections = std::stoi(optarg); break;
            case 'n': rounds = std::stoi(optarg); break;
            default: throw std::invalid_argument("option");
            }
        } catch (const std::exception &) {
            std::cerr << "usage: kvbench [-H host] [-p port] [-c connections] [-n rounds]\n";
            return 2;
        }
    }
    try {
        const auto r = kvasync::run_bench(host, static_cast<std::uint16_t>(port), connections, rounds);
        if (r.requests > 0) {
            std::println("{} connections x {} rounds: {} requests in {:.2f} s ({:.0f} requests/s)", connections,
                         rounds,
                         r.requests, r.elapsed.count(), static_cast<double>(r.requests) / r.elapsed.count());
        }
        if (r.errors != 0) {
            std::println(stderr, "kvbench: {} error(s); first: {}", r.errors, r.first_error);
            return 1;
        }
    } catch (const std::exception &e) {
        std::println(stderr, "kvbench: {}", e.what());
        return 1;
    }
}
