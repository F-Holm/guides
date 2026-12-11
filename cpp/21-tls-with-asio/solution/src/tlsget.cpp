// tlsget: connects over TLS, verifies the server, sends lines, prints replies.
//   tlsget [-C CA] [-c CERT -K KEY] [-k] [-2] HOST PORT [LINE...]
//     -C CA      trust this CA instead of the system's
//     -c, -K     present a client certificate (mTLS)
//     -k         do not verify the server (insecure: for debugging)
//     -2         allow TLS 1.2 at most (to test servers that require 1.3)
// With no LINE arguments, lines are read from stdin.
#include "tls/tls.hpp"

#include <cstdlib>
#include <exception>
#include <iostream>
#include <string>
#include <unistd.h>
#include <vector>

#include <openssl/ssl.h>

int main(int argc, char **argv) {
    tls::ClientConfig config;
    for (int opt; (opt = ::getopt(argc, argv, "C:c:K:k2")) != -1;) {
        switch (opt) {
        case 'C': config.ca = optarg; break;
        case 'c': config.certificate = optarg; break;
        case 'K': config.private_key = optarg; break;
        case 'k': config.verify = false; break;
        case '2': config.max_version = TLS1_2_VERSION; break;
        default:
            std::cerr << "usage: tlsget [-C CA] [-c CERT -K KEY] [-k] [-2] HOST PORT [LINE...]\n";
            return 2;
        }
    }
    if (argc - optind < 2) {
        std::cerr << "usage: tlsget [-C CA] [-c CERT -K KEY] [-k] [-2] HOST PORT [LINE...]\n";
        return 2;
    }
    const std::string host = argv[optind];
    try {
        tls::Client client(host, static_cast<std::uint16_t>(std::stoi(argv[optind + 1])), config);
        std::cerr << "tlsget: " << client.describe() << ", server " << client.server_subject()
                  << (config.verify ? " (verified)" : " (NOT verified: -k)") << '\n';
        std::vector<std::string> lines(argv + optind + 2, argv + argc);
        const auto exchange = [&](const std::string &line) {
            client.send_line(line);
            const auto reply = client.read_line();
            if (!reply) {
                throw std::runtime_error("the server closed the connection");
            }
            std::cout << *reply << '\n';
        };
        if (lines.empty()) {
            for (std::string line; std::getline(std::cin, line);) {
                exchange(line);
            }
        } else {
            for (const auto &line : lines) {
                exchange(line);
            }
        }
        client.close();
    } catch (const std::exception &e) {  // tls::VerifyError, asio::system_error...
        std::cerr << "tlsget: " << e.what() << '\n';
        return 1;
    }
}
