#include "Server/database/DatabaseQueue.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <future>
#include <utility>

namespace Priston::Database
{
std::size_t DatabaseQueue::Index(WorkClass category)
{
    const auto index = static_cast<std::size_t>(category);
    if (index >= static_cast<std::size_t>(WorkClass::Count))
        throw std::invalid_argument("Invalid database work category");
    return index;
}

DatabaseQueue::DatabaseQueue(Factory factory, Limits limits) : limits_(limits)
{
    if (!factory || std::any_of(limits.begin(), limits.end(), [](auto limit) { return limit == 0; }))
        throw std::invalid_argument("Database queue needs a connection factory and positive limits");
    std::promise<void> ready;
    auto started = ready.get_future();
    worker_ = std::thread([this, factory = std::move(factory), ready = std::move(ready)]() mutable {
        std::unique_ptr<Connection> connection;
        try
        {
            connection = factory();
            if (!connection) throw Error("Database connection factory returned no connection");
        }
        catch (...)
        {
            ready.set_exception(std::current_exception());
            return;
        }
        ready.set_value();
        Run(*connection);
    });
    try { started.get(); }
    catch (...) { worker_.join(); throw; }
}

DatabaseQueue::~DatabaseQueue()
{
    Stop();
}

bool DatabaseQueue::Submit(WorkClass category, std::string operation, Work work, Completion completion)
{
    const auto index = Index(category);
    if (!work) throw std::invalid_argument("Empty database operation");
    std::lock_guard lock(mutex_);
    auto& stats = statistics_[index];
    if (stopping_ || stats.pending >= limits_[index])
    {
        ++stats.rejected;
        return false;
    }
    requests_.push_back({category, std::move(operation), std::move(work), std::move(completion)});
    ++stats.pending;
    wake_.notify_one();
    return true;
}

void DatabaseQueue::Run(Connection& connection)
{
    for (;;)
    {
        Request request;
        {
            std::unique_lock lock(mutex_);
            wake_.wait(lock, [&] { return stopping_ || !requests_.empty(); });
            if (requests_.empty()) return;
            request = std::move(requests_.front());
            requests_.pop_front();
        }
        const auto start = std::chrono::steady_clock::now();
        Finished finished{request.category, std::move(request.completion), {}, {}};
        try
        {
            finished.result = request.work(connection);
            if (connection.InTransaction())
                throw Error("Database operation left an uncommitted transaction");
        }
        catch (const std::exception& error)
        {
            finished.result.reset();
            finished.error = error.what();
        }
        catch (...)
        {
            finished.result.reset();
            finished.error = "Unknown database operation failure";
        }
        if (!finished.error.empty())
        {
            if (connection.InTransaction())
            {
                try { connection.Execute("ROLLBACK"); }
                catch (const std::exception& error) { finished.error += std::string("; rollback: ") + error.what(); }
            }
            std::fprintf(stderr, "Database [%s]: %s\n", request.operation.c_str(), finished.error.c_str());
        }
        const auto elapsed = static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(
            std::chrono::steady_clock::now() - start).count());
        std::lock_guard lock(mutex_);
        auto& stats = statistics_[Index(request.category)];
        ++stats.completed;
        if (!finished.result) ++stats.failed;
        stats.totalMicroseconds += elapsed;
        stats.maxMicroseconds = std::max(stats.maxMicroseconds, elapsed);
        if (finished.completion) finished_.push_back(std::move(finished));
        else --stats.pending;
    }
}

void DatabaseQueue::DispatchCompletions()
{
    std::deque<Finished> ready;
    {
        std::lock_guard lock(mutex_);
        ready.swap(finished_);
        for (const auto& completion : ready) --statistics_[Index(completion.category)].pending;
    }
    for (auto& completion : ready)
    {
        try
        {
            completion.completion(completion.result ? &*completion.result : nullptr, completion.error);
        }
        catch (const std::exception& error)
        {
            std::fprintf(stderr, "Database completion: %s\n", error.what());
        }
        catch (...)
        {
            std::fputs("Database completion: unknown failure\n", stderr);
        }
    }
}

void DatabaseQueue::Stop()
{
    {
        std::lock_guard lock(mutex_);
        stopping_ = true;
    }
    wake_.notify_one();
    if (worker_.joinable()) worker_.join();
}

QueueStatistics DatabaseQueue::Statistics(WorkClass category) const
{
    std::lock_guard lock(mutex_);
    return statistics_[Index(category)];
}
}
