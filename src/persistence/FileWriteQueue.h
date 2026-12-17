#pragma once

#include <condition_variable>
#include <cstdint>
#include <deque>
#include <mutex>
#include <string>
#include <thread>

namespace Priston::Persistence
{
// The files the server appends to or rewrites while it plays (its logs and the post box), written by one worker thread
// in the order they were asked, so the game thread never waits on a disk. Code that reads one of those files calls
// Flush with its path first; the process's shutdown calls Flush() before it exits.
class FileWriteQueue
{
  public:
    static FileWriteQueue &Instance();

    // Appends text to path, first creating directory (one level, as the server's CreateDirectory calls did) when it is
    // not empty.
    void Append(std::string directory, std::string path, std::string text);
    // Returns once every write asked so far for path, or every write when path is empty, is on disk.
    void Flush(const std::string &path = {});

    ~FileWriteQueue();

  private:
    struct Job
    {
        std::string directory, path, text;
        std::uint64_t sequence;
    };

    FileWriteQueue() = default;
    void Push(Job job);
    void Run();
    static void Write(const Job &job);

    std::mutex mutex_;
    std::condition_variable wake_, done_;
    std::deque<Job> jobs_;
    std::uint64_t asked_ = 0, written_ = 0, writingSequence_ = 0;
    std::string writingPath_;
    bool stopping_ = false;
    std::thread worker_;
};
} // namespace Priston::Persistence
