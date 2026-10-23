#pragma once

#include <cstddef>
#include <functional>
#include <memory>
#include <vector>

namespace Priston::Jobs
{
// Workers take frame work first, then normal work, then background work.
enum class Priority
{
    Frame,
    Normal,
    Background
};

struct JobState;

// A submitted job. Completed when its work has run, threw or was dropped at
// shutdown; an empty handle counts as completed.
class JobHandle
{
  public:
    JobHandle() = default;
    bool Done() const;

  private:
    friend class JobSystem;
    explicit JobHandle(std::shared_ptr<JobState> state) : state_(std::move(state)) {}
    std::shared_ptr<JobState> state_;
};

// The process's worker pool: max(1, hardware threads - 2) workers, leaving
// cores to the game and render threads. A job whose dependencies are pending
// is queued once they complete. A thread waiting for a job runs queued jobs
// meanwhile, so jobs may submit and wait for other jobs, and ParallelFor works
// from any thread, a worker included. Shutdown (at process exit) drops queued
// jobs and joins the workers after their current job.
class JobSystem
{
  public:
    static JobSystem &Instance();
    // False before the first Instance() and after shutdown, when no job runs
    // any more and none will.
    static bool Alive();

    JobSystem(const JobSystem &) = delete;
    JobSystem &operator=(const JobSystem &) = delete;
    ~JobSystem();

    JobHandle Submit(std::function<void()> work, Priority priority = Priority::Normal,
        const std::vector<JobHandle> &dependencies = {});
    // Returns once job completed; rethrows the exception its work threw.
    // Meanwhile the thread runs queued jobs; without help, only while no worker
    // is free to take them, keeping the thread for its own work after the job.
    void Wait(const JobHandle &job, bool help = true);
    // Runs body(index) for every index below count across the workers and
    // the calling thread; rethrows the first exception after all ran.
    void ParallelFor(std::size_t count, const std::function<void(std::size_t)> &body,
        Priority priority = Priority::Frame);
    unsigned int WorkerCount() const;

  private:
    struct Impl;
    JobSystem();
    std::unique_ptr<Impl> impl_;
};
} // namespace Priston::Jobs
