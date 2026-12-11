// kvserver: a key-value server, one thread per client.
//   kvserver [-H host] [-p port] [-t idle-seconds]
// Prints "listening on ADDRESS" on stdout. SIGINT or SIGTERM stops it cleanly:
// it stops accepting, disconnects every client, joins every thread, exits 0.
#include "net/kv.hpp"
#include "net/socket.hpp"

#include <atomic>
#include <csignal>
#include <cstdlib>
#include <iostream>
#include <list>
#include <memory>
#include <mutex>
#include <optional>
#include <pthread.h>
#include <set>
#include <string>
#include <sys/socket.h>
#include <syncstream>
#include <system_error>
#include <thread>
#include <unistd.h>

namespace {

// The descriptors of the connected clients, so that shutdown can disconnect them.
class Registry {
public:
    void add(int fd) {
        const std::scoped_lock lock(mutex_);
        if (closed_) {
            // A client accepted just before shutdown_all() ran, whose thread
            // registers only now: disconnect it too, or it would wait for its timeout.
            ::shutdown(fd, SHUT_RDWR);
        }
        fds_.insert(fd);
    }
    void remove(int fd) {
        const std::scoped_lock lock(mutex_);
        fds_.erase(fd);
    }
    // shutdown() (not close()) wakes a thread blocked in recv(), which then
    // returns 0; the thread still owns and closes its descriptor. The mutex
    // guarantees that no descriptor is used here after its owner removed it
    // (and closed it, after which the number could belong to another file).
    void shutdown_all() {
        const std::scoped_lock lock(mutex_);
        closed_ = true;
        for (const int fd : fds_) {
            ::shutdown(fd, SHUT_RDWR);
        }
    }

private:
    std::mutex mutex_;
    std::set<int> fds_;
    bool closed_ = false;
};

// RAII: registered for exactly as long as the object lives, even if serve() throws.
class Registration {
public:
    Registration(Registry &r, int fd) : registry_(r), fd_(fd) { registry_.add(fd_); }
    ~Registration() { registry_.remove(fd_); }
    Registration(const Registration &) = delete;
    Registration &operator=(const Registration &) = delete;

private:
    Registry &registry_;
    int fd_;
};

void serve(net::TcpStream conn, kv::Store &store, Registry &registry, std::chrono::seconds idle) {
    const Registration registration(registry, conn.socket().fd());  // destroyed before conn closes the fd
    const std::string peer = net::peer_address(conn.socket());
    std::osyncstream(std::cerr) << "kvserver: " << peer << " connected\n";
    try {
        conn.set_timeout(idle);
        while (const auto line = conn.read_line()) {
            const kv::Reply reply = kv::handle(store, *line);
            conn.send_all(reply.text + "\n");
            if (reply.close) {
                break;
            }
        }
        std::osyncstream(std::cerr) << "kvserver: " << peer << " disconnected\n";
    } catch (const std::system_error &e) {
        // One client's error (a timeout, a reset) never stops the server.
        std::osyncstream(std::cerr) << "kvserver: " << peer << ": " << e.what() << '\n';
    }
}

template <typename F>
class ScopeExit {
public:
    explicit ScopeExit(F f) : f_(std::move(f)) {}
    ~ScopeExit() { f_(); }
    ScopeExit(const ScopeExit &) = delete;
    ScopeExit &operator=(const ScopeExit &) = delete;

private:
    F f_;
};

struct Worker {
    std::shared_ptr<std::atomic<bool>> done = std::make_shared<std::atomic<bool>>(false);
    std::jthread thread;
};

[[noreturn]] void usage() {
    std::cerr << "usage: kvserver [-H host] [-p port] [-t idle-seconds]\n";
    std::exit(2);
}

} // namespace

int main(int argc, char **argv) {
    std::string host;  // any address
    int port = 7878;
    int idle = 300;
    for (int opt; (opt = ::getopt(argc, argv, "H:p:t:")) != -1;) {
        try {
            switch (opt) {
            case 'H': host = optarg; break;
            case 'p': port = std::stoi(optarg); break;
            case 't': idle = std::stoi(optarg); break;
            default: usage();
            }
        } catch (const std::exception &) {
            usage();
        }
    }
    if (optind != argc || port < 0 || port > 65535 || idle <= 0) {
        usage();
    }

    // Block SIGINT and SIGTERM in every thread (threads inherit the mask), and
    // receive them with sigwait() in one thread: no async-signal-safety rules.
    sigset_t signals;
    sigemptyset(&signals);
    sigaddset(&signals, SIGINT);
    sigaddset(&signals, SIGTERM);
    pthread_sigmask(SIG_BLOCK, &signals, nullptr);

    try {
        auto listener = net::TcpListener::bind(host, static_cast<std::uint16_t>(port));
        // Flush now: when stdout is a pipe or a file, a script is waiting for this line.
        std::cout << "listening on " << net::local_address(listener.socket()) << '\n' << std::flush;

        // Destruction runs in reverse order: workers are joined first, then
        // signal_thread; store and registry outlive every thread that uses them.
        kv::Store store;
        Registry registry;
        std::atomic<bool> stopping = false;
        std::jthread signal_thread([&] {
            int sig = 0;
            sigwait(&signals, &sig);
            std::osyncstream(std::cerr) << "kvserver: " << (sig == SIGINT ? "SIGINT" : "SIGTERM") << ", shutting down\n";
            stopping = true;
            listener.shutdown();     // accept() fails in main
            registry.shutdown_all(); // read_line() returns end of stream in every worker
        });
        std::list<Worker> workers;
        unsigned long served = 0;
        // If main leaves by an exception, signal_thread still waits in sigwait():
        // its destructor would wait forever to join it, and the workers' destructors
        // would wait for their clients to leave. This guard, declared last so that
        // it is destroyed first, sends the process the signal that signal_thread
        // waits for (every other thread blocks it), which disconnects the clients.
        const ScopeExit wake_signal_thread([&] {
            if (!stopping) {
                ::kill(::getpid(), SIGTERM);
            }
        });

        while (true) {
            std::optional<net::TcpStream> conn;
            try {
                conn.emplace(listener.accept());
            } catch (const std::system_error &e) {
                if (stopping) {
                    break;  // the normal way out
                }
                if (e.code() == std::errc::too_many_files_open) {  // EMFILE: wait for clients to leave
                    std::cerr << "kvserver: " << e.what() << '\n';
                    std::this_thread::sleep_for(std::chrono::milliseconds(100));
                    continue;
                }
                throw;
            }
            std::erase_if(workers, [](const Worker &w) { return w.done->load(); });  // joins finished threads
            Worker &w = workers.emplace_back();
            w.thread = std::jthread([&store, &registry, idle, c = std::move(*conn), done = w.done]() mutable {
                serve(std::move(c), store, registry, std::chrono::seconds(idle));
                *done = true;
            });
            ++served;
        }
        workers.clear();  // joins every worker: each was woken by shutdown_all()
        std::cerr << "kvserver: stopped after " << served << " connection(s)\n";
        return 0;
    } catch (const std::exception &e) {
        std::cerr << "kvserver: " << e.what() << '\n';
        return 1;
    }
}
