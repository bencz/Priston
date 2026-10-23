#include "core/jobs/JobSystem.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace
{
using namespace Priston::Jobs;

void Require(bool condition, const char *message)
{
    if(!condition)
        throw std::runtime_error(message);
}

// Spins (yielding) until done() or ten seconds pass.
template <class Done> void Await(Done &&done, const char *message)
{
    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while(!done())
    {
        Require(std::chrono::steady_clock::now() < end, message);
        std::this_thread::yield();
    }
}

void CheckDependencies(JobSystem &jobs)
{
    std::mutex mutex;
    std::vector<char> order;
    const auto record = [&](char name) {
        return [&, name] {
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
            std::lock_guard<std::mutex> lock(mutex);
            order.push_back(name);
        };
    };
    const auto a = jobs.Submit(record('a'));
    const auto b = jobs.Submit(record('b'), Priority::Normal, {a});
    const auto c = jobs.Submit(record('c'), Priority::Normal, {a});
    const auto d = jobs.Submit(record('d'), Priority::Frame, {b, c});
    jobs.Wait(d);
    Require(order.size() == 4 && order.front() == 'a' && order.back() == 'd', "dependencies ran out of order");
    // A completed dependency releases the job at once.
    std::atomic<bool> ran{false};
    jobs.Wait(jobs.Submit([&] { ran = true; }, Priority::Normal, {a, JobHandle{}}));
    Require(ran, "a job on completed dependencies did not run");
}

void CheckParallelFor(JobSystem &jobs)
{
    constexpr std::size_t kCount = 10000;
    std::vector<std::atomic<int>> visits(kCount);
    jobs.ParallelFor(kCount, [&](std::size_t index) { visits[index].fetch_add(1); });
    for(const auto &visit : visits)
        Require(visit.load() == 1, "ParallelFor did not run every index exactly once");
    jobs.ParallelFor(0, [](std::size_t) { throw std::runtime_error("empty range ran"); });
}

void CheckExceptions(JobSystem &jobs)
{
    bool caught = false;
    try
    {
        jobs.Wait(jobs.Submit([] { throw std::runtime_error("job"); }));
    }
    catch(const std::runtime_error &error)
    {
        caught = std::string(error.what()) == "job";
    }
    Require(caught, "Wait did not rethrow the job's exception");
    std::atomic<std::size_t> ran{0};
    caught = false;
    try
    {
        jobs.ParallelFor(256, [&](std::size_t index) {
            ++ran;
            if(index == 17)
                throw std::runtime_error("index");
        });
    }
    catch(const std::runtime_error &)
    {
        caught = true;
    }
    Require(caught && ran.load() == 256, "ParallelFor did not run every index and rethrow");
}

// Every worker waits inside a job for work it submitted: waiting threads must
// run the queued jobs.
void CheckNested(JobSystem &jobs)
{
    std::atomic<std::size_t> total{0};
    std::vector<JobHandle> outer;
    for(unsigned int job = 0; job < jobs.WorkerCount() * 4; ++job)
        outer.push_back(jobs.Submit([&] {
            jobs.ParallelFor(64, [&](std::size_t) { ++total; }, Priority::Normal);
            jobs.Wait(jobs.Submit([&] { ++total; }, Priority::Background));
        }));
    for(const auto &job : outer)
        jobs.Wait(job);
    Require(total.load() == jobs.WorkerCount() * 4 * 65, "nested jobs lost work");
}

// With every worker held, one worker released takes frame work before
// background work queued earlier.
void CheckPriority(JobSystem &jobs)
{
    const unsigned int workers = jobs.WorkerCount();
    std::atomic<unsigned int> started{0}, released{0};
    std::vector<JobHandle> gates;
    for(unsigned int gate = 0; gate < workers; ++gate)
        gates.push_back(jobs.Submit([&] {
            const unsigned int index = started.fetch_add(1);
            Await([&] { return released.load() > index; }, "a gate was never released");
        }));
    Await([&] { return started.load() == workers; }, "the workers never took the gates");
    std::mutex mutex;
    std::vector<char> order;
    const auto background = jobs.Submit([&] { std::lock_guard<std::mutex> lock(mutex); order.push_back('b'); },
        Priority::Background);
    const auto frame = jobs.Submit([&] { std::lock_guard<std::mutex> lock(mutex); order.push_back('f'); },
        Priority::Frame);
    released = 1;
    Await([&] { return background.Done() && frame.Done(); }, "the released worker did not drain the queue");
    released = workers;
    for(const auto &gate : gates)
        jobs.Wait(gate);
    Require(order.size() == 2 && order[0] == 'f' && order[1] == 'b', "background work ran before frame work");
}

// A thread waiting without help still runs a job no free worker will take.
void CheckWaitWithoutHelp(JobSystem &jobs)
{
    const unsigned int workers = jobs.WorkerCount();
    std::atomic<unsigned int> started{0};
    std::atomic<bool> released{false};
    std::vector<JobHandle> gates;
    for(unsigned int gate = 0; gate < workers; ++gate)
        gates.push_back(jobs.Submit([&] {
            ++started;
            Await([&] { return released.load(); }, "a gate was never released");
        }));
    Await([&] { return started.load() == workers; }, "the workers never took the gates");
    std::thread::id ranOn;
    const auto job = jobs.Submit([&] { ranOn = std::this_thread::get_id(); }, Priority::Frame);
    jobs.Wait(job, false);
    released = true;
    for(const auto &gate : gates)
        jobs.Wait(gate);
    Require(ranOn == std::this_thread::get_id(), "a wait without help stalled on a job no worker could take");
}
} // namespace

int main()
{
    try
    {
        auto &jobs = JobSystem::Instance();
        CheckDependencies(jobs);
        CheckParallelFor(jobs);
        CheckExceptions(jobs);
        CheckNested(jobs);
        CheckPriority(jobs);
        CheckWaitWithoutHelp(jobs);
        std::printf("job system: %u workers; dependencies, ParallelFor, exceptions, nesting, priority and waits "
            "without help hold\n",
            jobs.WorkerCount());
        return 0;
    }
    catch(const std::exception &error)
    {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}
