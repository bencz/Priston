#include "platform/Network.h"

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

namespace
{
int failures = 0;

void Check(bool ok, const char *message)
{
    if (!ok)
    {
        std::fprintf(stderr, "%s\n", message);
        ++failures;
    }
}

std::uint32_t Address(unsigned char a, unsigned char b, unsigned char c, unsigned char d)
{
    const unsigned char bytes[4] = {a, b, c, d};
    std::uint32_t address = 0;
    std::memcpy(&address, bytes, sizeof(address));
    return address;
}
} // namespace

// The IPv4 helpers that replace inet_addr, inet_ntoa and gethostbyname: addresses in network byte order, dotted
// decimal only, text written to the caller's buffer, and no buffer shared between threads.
int main()
{
    using namespace Priston::Platform;
    Check(InitializeNetwork(), "the network did not start");

    std::uint32_t address = 0;
    Check(ParseIPv4("127.0.0.1", address) && address == Address(127, 0, 0, 1), "127.0.0.1 was not parsed in network order");
    Check(ParseIPv4("255.255.255.255", address) && address == 0xFFFFFFFFu, "the broadcast address was refused");
    for (const char *text : {"", "1.2.3", "300.1.1.1", "1.2.3.4.5", "host", " 1.2.3.4"})
        Check(!ParseIPv4(text, address), (std::string("'") + text + "' was read as an address").c_str());
    Check(!ParseIPv4(nullptr, address), "a null text was read as an address");
    Check(IPv4AddressOrNone("10.0.0.1") == Address(10, 0, 0, 1) && IPv4AddressOrNone("nothing") == 0xFFFFFFFFu,
        "IPv4AddressOrNone does not answer as inet_addr");

    char text[16] = {};
    Check(FormatIPv4(Address(10, 20, 30, 40), text) && std::strcmp(text, "10.20.30.40") == 0, "10.20.30.40 was not written");
    char small[8] = {};
    Check(!FormatIPv4(Address(10, 20, 30, 40), small, sizeof(small)), "a text longer than its buffer was written");

    Check(ResolveIPv4("localhost", address) && address == Address(127, 0, 0, 1), "localhost did not resolve to 127.0.0.1");
    Check(ResolveIPv4("", address) && address != 0, "this machine has no IPv4 address");
    Check(!ResolveIPv4("no-such-host.invalid", address), "an invalid host name resolved");

    std::atomic<int> mismatches{0};
    std::vector<std::thread> threads;
    for (int worker = 0; worker < 8; ++worker)
        threads.emplace_back([worker, &mismatches] {
            for (int round = 0; round < 2000; ++round)
            {
                const std::uint32_t mine = Address(10, static_cast<unsigned char>(worker), static_cast<unsigned char>(round & 0xff),
                    static_cast<unsigned char>(round >> 8));
                char written[16] = {};
                std::uint32_t read = 0;
                if (!FormatIPv4(mine, written) || !ParseIPv4(written, read) || read != mine)
                    ++mismatches;
            }
        });
    for (auto &thread : threads)
        thread.join();
    Check(mismatches == 0, "threads formatting addresses at once read each other's text");

    ShutdownNetwork();
    if (failures)
        return 1;
    std::puts("IPv4 addresses parse, format and resolve without shared buffers.");
    return 0;
}
