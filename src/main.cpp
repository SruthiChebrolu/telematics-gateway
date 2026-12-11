// telematics-gateway: receives telemetry frames over UDP, validates them and
// writes one JSON line per accepted frame to stdout. Stats go to stderr.
//
//   telematics-gateway [port]        (default 5600)
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <atomic>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "frame.hpp"
#include "tracker.hpp"

namespace {
std::atomic<bool> g_running{true};
void on_signal(int) { g_running = false; }
}  // namespace

int main(int argc, char** argv) {
    const int port = argc > 1 ? std::atoi(argv[1]) : 5600;

    int sock = ::socket(AF_INET, SOCK_DGRAM, 0);
    if (sock < 0) { std::perror("socket"); return 1; }

    int reuse = 1;
    ::setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof reuse);
    timeval tv{1, 0};  // wake up every second so Ctrl+C is handled promptly
    ::setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(static_cast<uint16_t>(port));
    if (::bind(sock, reinterpret_cast<sockaddr*>(&addr), sizeof addr) < 0) {
        std::perror("bind");
        ::close(sock);
        return 1;
    }

    std::signal(SIGINT, on_signal);
    std::signal(SIGTERM, on_signal);
    std::fprintf(stderr, "listening on udp/%d\n", port);

    tg::Tracker tracker;
    std::uint8_t buf[512];
    while (g_running) {
        ssize_t n = ::recv(sock, buf, sizeof buf, 0);
        if (n < 0) continue;  // timeout or signal

        auto result = tg::decode(std::span<const std::uint8_t>(buf, static_cast<std::size_t>(n)));
        if (!result.frame) {
            tracker.reject();
            std::fprintf(stderr, "rejected frame: %s\n", tg::to_string(*result.error));
            continue;
        }
        auto status = tracker.observe(*result.frame);
        if (status == tg::SeqStatus::Duplicate || status == tg::SeqStatus::OutOfOrder) continue;
        std::printf("%s\n", tg::to_json(*result.frame).c_str());
        std::fflush(stdout);
    }

    const auto& s = tracker.stats();
    std::fprintf(stderr,
                 "accepted=%llu rejected=%llu dropped=%llu duplicates=%llu out_of_order=%llu\n",
                 (unsigned long long)s.accepted, (unsigned long long)s.rejected,
                 (unsigned long long)s.dropped, (unsigned long long)s.duplicates,
                 (unsigned long long)s.out_of_order);
    ::close(sock);
    return 0;
}
