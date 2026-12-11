#include "chat/server.hpp"

#include <asio/as_tuple.hpp>
#include <asio/cancel_after.hpp>
#include <asio/co_spawn.hpp>
#include <asio/detached.hpp>
#include <asio/ip/v6_only.hpp>
#include <asio/post.hpp>
#include <asio/read_until.hpp>
#include <asio/ssl/stream.hpp>
#include <asio/steady_timer.hpp>
#include <asio/strand.hpp>
#include <asio/this_coro.hpp>
#include <asio/use_awaitable.hpp>
#include <asio/write.hpp>
#include <deque>
#include <iostream>
#include <memory>
#include <sstream>
#include <syncstream>

#include "chat/tls.hpp"

namespace chat {

using asio::ip::tcp;

namespace {

constexpr auto use_tuple = asio::as_tuple(asio::use_awaitable);

class Session : public Member, public std::enable_shared_from_this<Session> {
public:
    Session(tcp::socket socket, asio::ssl::context &ctx, Hub &hub, const Options &options, Stats &stats)
        : stream_(std::move(socket), ctx), wake_(stream_.get_executor()), hub_(hub), options_(options), stats_(stats) {
        asio::error_code ec;
        std::ostringstream peer;
        peer << stream_.lowest_layer().remote_endpoint(ec);
        peer_ = peer.str();
    }

    void start() {
        // The coroutine takes a shared_ptr to its own Session: the frame keeps the
        // object alive for as long as the coroutine runs. A `this` pointer would not.
        asio::co_spawn(stream_.get_executor(), run(shared_from_this()), asio::detached);
    }

    const std::string &name() const override { return name_; }

    // Called by the Hub from any thread: hop onto this session's strand first.
    void deliver(std::string line) override {
        asio::post(stream_.get_executor(), [self = shared_from_this(), line = std::move(line)]() mutable {
            self->enqueue(std::move(line));
        });
    }

private:
    void log(const std::string &what) const {
        if (options_.log) {
            std::osyncstream(std::clog) << "chatd: " << peer_ << (name_.empty() ? "" : " (" + name_ + ")") << ": "
                                        << what << '\n';
        }
    }

    // On the strand.
    void enqueue(std::string line) {
        if (closed_) {
            return;
        }
        line += '\n';
        queued_bytes_ += line.size();
        if (queued_bytes_ > options_.max_queued_bytes) {
            // The client does not read fast enough. Waiting for it would make the
            // queue, and the server's memory, grow without limit.
            ++stats_.too_slow;
            log("too slow, disconnecting");
            close();
            return;
        }
        queue_.push_back(std::move(line));
        wake_.cancel_one();  // wake the writer, if it is waiting
    }

    // Closing the socket cancels the pending read and write: both coroutines end.
    void close() {
        closed_ = true;
        asio::error_code ec;
        stream_.lowest_layer().close(ec);
        wake_.cancel();
    }

    asio::awaitable<void> run(std::shared_ptr<Session> self) {
        ++stats_.connections;
        auto [hec] = co_await stream_.async_handshake(asio::ssl::stream_base::server,
                                                      asio::cancel_after(options_.handshake_timeout, use_tuple));
        if (hec) {
            ++stats_.refused;
            log("handshake failed: " + hec.message());
            co_return;
        }
        name_ = common_name(stream_.native_handle());  // verified by OpenSSL against the client CA
        if (name_.empty() || !hub_.login(self)) {
            ++stats_.refused;
            log("refused: " + (name_.empty() ? std::string("no common name") : "already connected"));
            const std::string msg = "! " + (name_.empty() ? std::string("certificate has no name") : name_ + " is already connected") + "\n";
            co_await asio::async_write(stream_, asio::buffer(msg), asio::cancel_after(options_.write_timeout, use_tuple));
            co_await stream_.async_shutdown(asio::cancel_after(std::chrono::seconds(2), use_tuple));
            co_return;
        }
        ++stats_.logins;
        log("logged in");
        deliver("* welcome, " + name_ + "; you are in " + Hub::lobby);
        asio::co_spawn(stream_.get_executor(), writer(self), asio::detached);

        std::string buffer, reason = "quit";
        while (!closed_) {
            auto [ec, n] = co_await asio::async_read_until(stream_, asio::dynamic_buffer(buffer, 4096), '\n',
                                                            asio::cancel_after(options_.idle, use_tuple));
            if (ec) {
                reason = ec == asio::error::operation_aborted ? (closed_ ? "closed" : "idle timeout")
                         : ec == asio::error::eof             ? "disconnected"
                         : ec == asio::error::not_found        ? "line too long"
                                                               : ec.message();
                break;
            }
            ++stats_.lines;
            std::string_view line(buffer.data(), n - 1);
            if (line.ends_with('\r')) {
                line.remove_suffix(1);
            }
            const Action action = hub_.handle(*this, line);
            buffer.erase(0, n);
            if (action == Action::quit) {
                break;
            }
        }
        hub_.logout(*this);
        log(reason);
        draining_ = true;  // the writer sends what is queued (such as "* bye"), then closes
        wake_.cancel_one();
    }

    // `self` is never used: holding it keeps the Session alive while this coroutine runs.
    asio::awaitable<void> writer([[maybe_unused]] std::shared_ptr<Session> self) {
        while (!closed_) {
            if (queue_.empty()) {
                if (draining_) {
                    co_await stream_.async_shutdown(asio::cancel_after(std::chrono::seconds(2), use_tuple));
                    close();
                    co_return;
                }
                // A timer as a condition variable: it never expires by itself;
                // enqueue() and the reader cancel it to wake this coroutine.
                wake_.expires_at(asio::steady_timer::time_point::max());
                co_await wake_.async_wait(use_tuple);
                continue;
            }
            const std::string &line = queue_.front();
            auto [ec, n] = co_await asio::async_write(stream_, asio::buffer(line),
                                                       asio::cancel_after(options_.write_timeout, use_tuple));
            if (ec) {
                close();
                co_return;
            }
            queued_bytes_ -= line.size();
            queue_.pop_front();
        }
    }

    asio::ssl::stream<tcp::socket> stream_;  // its executor is this session's strand
    asio::steady_timer wake_;
    std::deque<std::string> queue_;
    std::size_t queued_bytes_ = 0;
    bool closed_ = false;
    bool draining_ = false;
    std::string name_, peer_;
    Hub &hub_;
    const Options &options_;
    Stats &stats_;
};

} // namespace

tcp::acceptor make_acceptor(const asio::any_io_executor &ex, const std::string &host, std::uint16_t port) {
    tcp::endpoint ep;
    if (host.empty()) {
        ep = tcp::endpoint(tcp::v6(), port);
    } else {
        tcp::resolver resolver(ex);
        ep = *resolver.resolve(host, std::to_string(port), tcp::resolver::passive).begin();
    }
    tcp::acceptor acceptor(ex);
    acceptor.open(ep.protocol());
    acceptor.set_option(tcp::acceptor::reuse_address(true));
    if (host.empty()) {
        acceptor.set_option(asio::ip::v6_only(false));
    }
    acceptor.bind(ep);
    acceptor.listen();
    return acceptor;
}

asio::awaitable<void> accept_loop(tcp::acceptor &acceptor, asio::ssl::context &ctx, Hub &hub, const Options &options,
                                  Stats &stats) {
    while (true) {
        tcp::socket socket(asio::make_strand(acceptor.get_executor()));
        auto [ec] = co_await acceptor.async_accept(socket, use_tuple);
        if (ec == asio::error::operation_aborted) {
            co_return;
        }
        if (ec) {
            std::osyncstream(std::clog) << "chatd: accept: " << ec.message() << '\n';
            asio::steady_timer pause(co_await asio::this_coro::executor, std::chrono::milliseconds(100));
            co_await pause.async_wait(use_tuple);
            continue;
        }
        asio::error_code ignored;
        socket.set_option(tcp::no_delay(true), ignored);
        std::make_shared<Session>(std::move(socket), ctx, hub, options, stats)->start();
    }
}

} // namespace chat
