#include "persistence/FileWriteQueue.h"

#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>

namespace
{
void Require(bool ok, const char *message)
{
    if (!ok)
        throw std::runtime_error(message);
}

std::string Read(const std::string &path)
{
    std::ifstream file(path, std::ios::binary);
    std::ostringstream text;
    text << file.rdbuf();
    return text.str();
}
} // namespace

// The server's queued file writes: appends land in the order asked, per file and across files, the directory a write
// names is created first, a file's Flush returns once that file's writes are on disk, and Flush() once every write is.
int main(int argc, char **argv)
{
    namespace fs = std::filesystem;
    try
    {
        if (argc == 2 && std::strcmp(argv[1], "--benchmark") == 0)
        {
            // The caller's time a log line: opened, appended and closed by the caller as the server's logs did, against
            // handed to the queue.
            const std::string directory = "file-write-queue-benchmark", path = directory + "/bench.log";
            fs::remove_all(directory);
            fs::create_directory(directory);
            const std::string line = "12:34:56 - (ID : someone) (Name : Someone) logged a line of a typical length\r\n";
            constexpr int lines = 2000;
            auto start = std::chrono::steady_clock::now();
            for (int index = 0; index < lines; ++index)
            {
                FILE *file = std::fopen(path.c_str(), "ab");
                std::fwrite(line.data(), 1, line.size(), file);
                std::fclose(file);
            }
            const double direct = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count() / lines;
            auto &queue = Priston::Persistence::FileWriteQueue::Instance();
            start = std::chrono::steady_clock::now();
            for (int index = 0; index < lines; ++index)
                queue.Append(directory, path, line);
            const double queued = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count() / lines;
            queue.Flush();
            std::printf("a log line on the caller: %.2f us opened and closed, %.3f us queued\n", direct, queued);
            fs::remove_all(directory);
            return 0;
        }
        auto &queue = Priston::Persistence::FileWriteQueue::Instance();
        const std::string directory = "file-write-queue-test";
        fs::remove_all(directory);
        const std::string first = directory + "/first.log", second = directory + "/second.log";
        std::string expectedFirst, expectedSecond;
        for (int line = 0; line < 2000; ++line)
        {
            const std::string text = "line " + std::to_string(line) + "\r\n";
            if (line % 3)
            {
                queue.Append(directory, first, text);
                expectedFirst += text;
            }
            else
            {
                queue.Append(directory, second, text);
                expectedSecond += text;
            }
        }
        queue.Flush(first);
        Require(Read(first) == expectedFirst, "a file's appends are missing or out of order after its flush");
        queue.Append("", first, "after\r\n");
        queue.Flush();
        Require(Read(first) == expectedFirst + "after\r\n" && Read(second) == expectedSecond,
            "appends are missing or out of order after the queue's flush");

        // Several threads asking at once: each one's lines keep their order.
        std::thread writers[4];
        for (int writer = 0; writer < 4; ++writer)
            writers[writer] = std::thread([&, writer] {
                for (int line = 0; line < 500; ++line)
                    queue.Append(directory, directory + "/thread" + std::to_string(writer) + ".log",
                        std::to_string(line) + "\n");
            });
        for (auto &writer : writers)
            writer.join();
        queue.Flush();
        for (int writer = 0; writer < 4; ++writer)
        {
            std::string expected;
            for (int line = 0; line < 500; ++line)
                expected += std::to_string(line) + "\n";
            Require(Read(directory + "/thread" + std::to_string(writer) + ".log") == expected,
                "a thread's appends are missing or out of order");
        }
        fs::remove_all(directory);
        std::puts("Queued file writes land in order and flush.");
    }
    catch (const std::exception &error)
    {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
    return 0;
}
