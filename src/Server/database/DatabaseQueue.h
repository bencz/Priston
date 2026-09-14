#pragma once
#include "Server/database/Database.h"
#include <array>
#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>

namespace Priston::Database
{
enum class WorkClass : std::size_t { Account, Item, Event, Count };

struct QueueStatistics
{
    std::size_t pending = 0;
    std::uint64_t rejected = 0;
    std::uint64_t failed = 0;
    std::uint64_t completed = 0;
    std::uint64_t totalMicroseconds = 0;
    std::uint64_t maxMicroseconds = 0;
};

// The worker owns its connection. Completion handlers run only when the game
// loop calls DispatchCompletions; SQL work must capture values, not live players.
class DatabaseQueue
{
public:
    using Work = std::function<Result(Connection&)>;
    using Completion = std::function<void(const Result*, const std::string&)>;
    using Factory = std::function<std::unique_ptr<Connection>()>;
    using Limits = std::array<std::size_t, static_cast<std::size_t>(WorkClass::Count)>;

    DatabaseQueue(Factory factory, Limits limits);
    ~DatabaseQueue();
    DatabaseQueue(const DatabaseQueue&) = delete;
    DatabaseQueue& operator=(const DatabaseQueue&) = delete;

    bool Submit(WorkClass category, std::string operation, Work work, Completion completion = {});
    void DispatchCompletions();
    // Stops accepting work, drains accepted operations, then joins the worker.
    // Call DispatchCompletions afterwards, while the game state still exists.
    void Stop();
    QueueStatistics Statistics(WorkClass category) const;

private:
    struct Request
    {
        WorkClass category;
        std::string operation;
        Work work;
        Completion completion;
    };
    struct Finished
    {
        WorkClass category;
        Completion completion;
        std::optional<Result> result;
        std::string error;
    };
    void Run(Connection& connection);
    static std::size_t Index(WorkClass category);

    Limits limits_;
    mutable std::mutex mutex_;
    std::condition_variable wake_;
    std::deque<Request> requests_;
    std::deque<Finished> finished_;
    std::array<QueueStatistics, static_cast<std::size_t>(WorkClass::Count)> statistics_{};
    bool stopping_ = false;
    std::thread worker_;
};
}
