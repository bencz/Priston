#include "core/jobs/JobSystem.h"

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <exception>
#include <mutex>
#include <thread>

namespace Priston::Jobs
{
namespace
{
std::atomic<bool> systemAlive{false};
}

struct JobState
{
    std::function<void()> work;
    Priority priority = Priority::Normal;
    // Dependencies not yet completed; the job is queued when it reaches zero.
    std::size_t pending = 0;
    std::vector<std::shared_ptr<JobState>> dependents;
    std::exception_ptr error;
    std::atomic<bool> done{false};
};

bool JobHandle::Done() const
{
    return !state_ || state_->done.load(std::memory_order_acquire);
}

struct JobSystem::Impl
{
    std::mutex mutex;
    std::condition_variable work, completed;
    std::deque<std::shared_ptr<JobState>> queues[3];
    std::vector<std::thread> workers;
    // Workers waiting for a job.
    unsigned int idle = 0;
    bool stopping = false;

    bool Queued() const
    {
        return std::any_of(std::begin(queues), std::end(queues), [](const auto &queue) { return !queue.empty(); });
    }

    // Under mutex: the highest-priority queued job, or none.
    std::shared_ptr<JobState> Take()
    {
        for(auto &queue : queues)
            if(!queue.empty())
            {
                auto job = std::move(queue.front());
                queue.pop_front();
                return job;
            }
        return {};
    }

    void Enqueue(std::shared_ptr<JobState> job)
    {
        queues[static_cast<std::size_t>(job->priority)].push_back(std::move(job));
    }

    // Runs job outside the lock, then completes it and queues its ready dependents.
    void Run(const std::shared_ptr<JobState> &job)
    {
        try
        {
            job->work();
        }
        catch(...)
        {
            job->error = std::current_exception();
        }
        job->work = nullptr;
        std::size_t released = 0;
        {
            std::lock_guard<std::mutex> lock(mutex);
            job->done.store(true, std::memory_order_release);
            for(auto &dependent : job->dependents)
                if(--dependent->pending == 0)
                {
                    Enqueue(std::move(dependent));
                    ++released;
                }
            job->dependents.clear();
        }
        if(released)
            work.notify_all();
        completed.notify_all();
    }

    void Worker()
    {
        for(;;)
        {
            std::shared_ptr<JobState> job;
            bool unclaimed = false;
            {
                std::unique_lock<std::mutex> lock(mutex);
                ++idle;
                work.wait(lock, [&] { return stopping || (job = Take()); });
                --idle;
                if(!job)
                    return;
                unclaimed = idle == 0 && Queued();
            }
            // Threads that wait without helping take jobs no free worker will.
            if(unclaimed)
                completed.notify_all();
            Run(job);
        }
    }
};

JobSystem &JobSystem::Instance()
{
    static JobSystem system;
    return system;
}

bool JobSystem::Alive()
{
    return systemAlive.load(std::memory_order_acquire);
}

JobSystem::JobSystem() : impl_(std::make_unique<Impl>())
{
    systemAlive.store(true, std::memory_order_release);
    const unsigned int hardware = std::thread::hardware_concurrency();
    const unsigned int count = hardware > 3 ? hardware - 2 : 1u;
    for(unsigned int index = 0; index < count; ++index)
        impl_->workers.emplace_back([impl = impl_.get()] { impl->Worker(); });
}

JobSystem::~JobSystem()
{
    std::vector<std::shared_ptr<JobState>> dropped;
    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        impl_->stopping = true;
        for(auto &queue : impl_->queues)
        {
            dropped.insert(dropped.end(), queue.begin(), queue.end());
            queue.clear();
        }
    }
    impl_->work.notify_all();
    for(auto &worker : impl_->workers)
        worker.join();
    for(auto &job : dropped)
        job->done.store(true, std::memory_order_release);
    impl_->completed.notify_all();
    systemAlive.store(false, std::memory_order_release);
}

unsigned int JobSystem::WorkerCount() const
{
    return static_cast<unsigned int>(impl_->workers.size());
}

JobHandle JobSystem::Submit(std::function<void()> work, Priority priority, const std::vector<JobHandle> &dependencies)
{
    auto job = std::make_shared<JobState>();
    job->work = std::move(work);
    job->priority = priority;
    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        for(const auto &dependency : dependencies)
            if(dependency.state_ && !dependency.state_->done.load(std::memory_order_acquire))
            {
                dependency.state_->dependents.push_back(job);
                ++job->pending;
            }
        if(job->pending == 0)
            impl_->Enqueue(job);
    }
    if(job->pending == 0)
    {
        // Threads blocked in Wait run queued jobs too: all workers may be waiting.
        impl_->work.notify_one();
        impl_->completed.notify_all();
    }
    return JobHandle(job);
}

void JobSystem::Wait(const JobHandle &handle, bool help)
{
    const auto &job = handle.state_;
    if(!job)
        return;
    std::unique_lock<std::mutex> lock(impl_->mutex);
    while(!job->done.load(std::memory_order_acquire))
    {
        if(impl_->stopping)
            return;
        // Without help, only jobs no free worker will take.
        if(help || impl_->idle == 0)
            if(auto other = impl_->Take())
            {
                lock.unlock();
                impl_->Run(other);
                lock.lock();
                continue;
            }
        impl_->completed.wait(lock, [&] {
            return job->done.load(std::memory_order_acquire) || impl_->stopping ||
                ((help || impl_->idle == 0) && impl_->Queued());
        });
    }
    lock.unlock();
    if(job->error)
        std::rethrow_exception(job->error);
}

void JobSystem::ParallelFor(std::size_t count, const std::function<void(std::size_t)> &body, Priority priority)
{
    if(count == 0)
        return;
    std::atomic<std::size_t> next{0};
    std::mutex errorMutex;
    std::exception_ptr error;
    const auto drain = [&] {
        for(std::size_t index; (index = next.fetch_add(1, std::memory_order_relaxed)) < count;)
            try
            {
                body(index);
            }
            catch(...)
            {
                std::lock_guard<std::mutex> lock(errorMutex);
                if(!error)
                    error = std::current_exception();
            }
    };
    const std::size_t helpers = std::min<std::size_t>(count - 1, impl_->workers.size());
    std::vector<JobHandle> jobs;
    jobs.reserve(helpers);
    for(std::size_t helper = 0; helper < helpers; ++helper)
        jobs.push_back(Submit(drain, priority));
    drain();
    for(const auto &job : jobs)
        Wait(job);
    if(error)
        std::rethrow_exception(error);
}
} // namespace Priston::Jobs
