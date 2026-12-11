// confcheck [-o key=value]... FILE...: validates server configuration files.
// Exit status: 0 all valid, 1 some file is invalid, 2 some file cannot be read.
#include <algorithm>
#include <cstdlib>
#include <print>
#include <string>
#include <string_view>
#include <vector>

#include "conf/conf.hpp"

int main(int argc, char *argv[]) {
    std::vector<std::string> overrides;
    std::vector<std::string> files;
    for (int i = 1; i < argc; ++i) {
        std::string_view a = argv[i];
        if (a == "-o" && i + 1 < argc) {
            overrides.emplace_back(argv[++i]);
        } else if (a.starts_with('-')) {
            std::println(stderr, "usage: confcheck [-o key=value]... FILE...");
            return 2;
        } else {
            files.emplace_back(a);
        }
    }
    if (files.empty()) {
        std::println(stderr, "usage: confcheck [-o key=value]... FILE...");
        return 2;
    }

    int status = EXIT_SUCCESS;
    for (const std::string &file : files) {
        auto cfg = conf::load(file);
        auto result = cfg.and_then([&](conf::Config &c) -> std::expected<conf::Settings, conf::Error> {
            if (auto ok = conf::apply_overrides(c, overrides); !ok) {
                return std::unexpected(ok.error());
            }
            return conf::to_settings(c);
        });
        if (result) {
            std::println("{}: ok: {}:{} tls={} workers={}", file, result->host, result->port, result->tls, result->workers);
        } else {
            std::println(stderr, "{}: {}", file, result.error().describe());
            int code = result.error().kind == conf::ErrorKind::io ? 2 : 1;
            status = std::max(status, code);
        }
    }
    return status;
}
