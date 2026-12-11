// Sends simulated vehicle telemetry to the gateway over UDP.
//
//   telematics-sim [host] [port] [frames] [drop_every]
//   e.g. telematics-sim 127.0.0.1 5600 50 10   (skips every 10th frame)
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <thread>

#include "frame.hpp"

int main(int argc, char** argv) {
    const char* host = argc > 1 ? argv[1] : "127.0.0.1";
    const int port = argc > 2 ? std::atoi(argv[2]) : 5600;
    const int frames = argc > 3 ? std::atoi(argv[3]) : 20;
    const int drop_every = argc > 4 ? std::atoi(argv[4]) : 0;

    int sock = ::socket(AF_INET, SOCK_DGRAM, 0);
    if (sock < 0) { std::perror("socket"); return 1; }
    sockaddr_in dst{};
    dst.sin_family = AF_INET;
    dst.sin_port = htons(static_cast<uint16_t>(port));
    if (::inet_pton(AF_INET, host, &dst.sin_addr) != 1) {
        std::fprintf(stderr, "bad host %s\n", host);
        return 1;
    }

    tg::Frame f;
    f.vehicle_id = 4021;
    f.flags = 0x01;
    f.fuel_pct = 80;
    f.coolant_c = 70;
    for (int i = 1; i <= frames; ++i) {
        f.sequence = static_cast<std::uint32_t>(i);
        f.timestamp = static_cast<std::uint32_t>(1765000000 + i);
        f.speed_kmh = 40.0 + (i % 30);
        f.rpm = static_cast<std::uint16_t>(1500 + 50 * (i % 20));
        if (drop_every > 0 && i % drop_every == 0) continue;  // simulate packet loss
        auto bytes = tg::encode(f);
        ::sendto(sock, bytes.data(), bytes.size(), 0, reinterpret_cast<sockaddr*>(&dst), sizeof dst);
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    ::close(sock);
    return 0;
}
