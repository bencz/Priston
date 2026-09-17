// Linux-only readiness microbenchmark. Not a Priston throughput/FPS benchmark.
// Compare stable sets with idle, sparse and all-readable sockets; no payload
// processing, monitor-map copies, locks, worker threads or game dispatch.
#include <sys/epoll.h>
#include <sys/socket.h>
#include <poll.h>
#include <unistd.h>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace {
struct Handles {
    std::vector<int> values;
    ~Handles() { for (int fd : values) close(fd); }
    int Add(int fd) {
        if (fd < 0) { std::perror("descriptor creation"); std::exit(1); }
        values.push_back(fd);
        return fd;
    }
};
void Require(bool ok, const char* message) {
    if (!ok) { std::perror(message); std::exit(1); }
}
}

int main() {
    using Clock = std::chrono::steady_clock;
    constexpr int iterations = 128;
    std::puts("sockets,ready,method,trial,iterations,us_per_scan,ready_total");
    for (int count : {16, 256, 1024, 2048}) {
        Handles handles;
        std::vector<pollfd> watched;
        std::vector<int> peers;
        const int epoll = handles.Add(epoll_create1(EPOLL_CLOEXEC));
        for (int index = 0; index < count; ++index) {
            int pair[2];
            Require(socketpair(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC,
                               0, pair) == 0, "socketpair failed (check fd limit)");
            watched.push_back({handles.Add(pair[0]), POLLIN, 0});
            peers.push_back(handles.Add(pair[1]));
            epoll_event event{};
            event.events = EPOLLIN; // Level-triggered, matching poll readiness.
            event.data.fd = pair[0];
            Require(epoll_ctl(epoll, EPOLL_CTL_ADD, pair[0], &event) == 0,
                    "epoll_ctl failed");
        }
        std::vector<epoll_event> events(count);
        for (int ready : {0, std::max(1, count / 100), count}) {
            for (int index = 0; index < ready; ++index)
                Require(send(peers[index], "x", 1, 0) == 1, "seed failed");
            for (int trial = 0; trial < 3; ++trial) {
                // Rotate ordering to reduce systematic first-method bias.
                for (int order = 0; order < 3; ++order) {
                    const int method = (order + trial) % 3;
                    auto scan = [&]() {
                        int n = 0;
                        if (method == 0) {
                            for (auto& descriptor : watched) {
                                const int result = poll(&descriptor, 1, 0);
                                Require(result >= 0, "poll failed");
                                n += result;
                            }
                        } else if (method == 1) {
                            n = poll(watched.data(), watched.size(), 0);
                        } else {
                            n = epoll_wait(epoll, events.data(), count, 0);
                        }
                        Require(n == ready, "readiness mismatch");
                        return n;
                    };
                    for (int warmup = 0; warmup < 16; ++warmup) scan();
                    const auto start = Clock::now();
                    long long total = 0;
                    for (int iteration = 0; iteration < iterations; ++iteration)
                        total += scan();
                    const double us = std::chrono::duration<double, std::micro>(
                        Clock::now() - start).count() / iterations;
                    const char* names[] = {"poll_per_fd", "poll_batch", "epoll_lt"};
                    std::printf("%d,%d,%s,%d,%d,%.4f,%lld\n", count, ready,
                                names[method], trial, iterations, us, total);
                }
            }
            for (int index = 0; index < ready; ++index) {
                char byte;
                Require(recv(watched[index].fd, &byte, 1, 0) == 1, "drain failed");
            }
        }
    }
}
