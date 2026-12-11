// kvclient: sends commands to kvserver and prints each reply.
//   kvclient [-H host] [-p port] [command...]
// Each argument is one command; with none, commands are read from stdin.
#include "net/socket.hpp"

#include <cstdlib>
#include <iostream>
#include <string>
#include <unistd.h>
#include <vector>

namespace {

[[noreturn]] void usage() {
    std::cerr << "usage: kvclient [-H host] [-p port] [command...]\n";
    std::exit(2);
}

// Sends one command and prints the reply. false if the server closed the connection.
bool round_trip(net::TcpStream &conn, const std::string &command) {
    conn.send_all(command + "\n");
    const auto reply = conn.read_line();
    if (!reply) {
        return false;
    }
    std::cout << *reply << '\n';
    return true;
}

} // namespace

int main(int argc, char **argv) {
    std::string host = "localhost";
    int port = 7878;
    for (int opt; (opt = ::getopt(argc, argv, "H:p:")) != -1;) {
        try {
            switch (opt) {
            case 'H': host = optarg; break;
            case 'p': port = std::stoi(optarg); break;
            default: usage();
            }
        } catch (const std::exception &) {
            usage();
        }
    }
    if (port <= 0 || port > 65535) {
        usage();
    }

    try {
        auto conn = net::TcpStream::connect(host, static_cast<std::uint16_t>(port));
        conn.set_timeout(std::chrono::seconds(10));
        std::vector<std::string> commands(argv + optind, argv + argc);
        bool open = true;
        if (!commands.empty()) {
            for (const auto &c : commands) {
                open = round_trip(conn, c);
                if (!open) {
                    break;
                }
            }
        } else {
            for (std::string line; open && std::getline(std::cin, line);) {
                open = round_trip(conn, line);
            }
        }
        if (!open) {
            std::cerr << "kvclient: the server closed the connection\n";
            return 1;
        }
    } catch (const std::exception &e) {  // std::system_error, or a resolve failure
        std::cerr << "kvclient: " << e.what() << '\n';
        return 1;
    }
}
