#include "persistence/FileWriteQueue.h"

#include "platform/FileSystem.h"

#include <cstdio>

namespace Priston::Persistence
{
FileWriteQueue &FileWriteQueue::Instance()
{
    static FileWriteQueue queue;
    return queue;
}

void FileWriteQueue::Append(std::string directory, std::string path, std::string text)
{
    Push({std::move(directory), std::move(path), std::move(text), 0});
}

void FileWriteQueue::Push(Job job)
{
    {
        std::lock_guard<std::mutex> lock(mutex_);
        job.sequence = ++asked_;
        jobs_.push_back(std::move(job));
        if (!worker_.joinable())
            worker_ = std::thread([this] { Run(); });
    }
    wake_.notify_one();
}

void FileWriteQueue::Flush(const std::string &path)
{
    std::unique_lock<std::mutex> lock(mutex_);
    // Jobs are written in order, so waiting for the last one asked for path waits for every earlier one too; the job
    // being written has left the queue.
    std::uint64_t last = path.empty() ? asked_ : 0;
    if (!path.empty())
    {
        if (writingSequence_ && writingPath_ == path)
            last = writingSequence_;
        for (const auto &job : jobs_)
            if (job.path == path)
                last = job.sequence;
    }
    done_.wait(lock, [&] { return written_ >= last; });
}

void FileWriteQueue::Run()
{
    std::unique_lock<std::mutex> lock(mutex_);
    for (;;)
    {
        wake_.wait(lock, [this] { return stopping_ || !jobs_.empty(); });
        if (jobs_.empty())
            return;
        Job job = std::move(jobs_.front());
        jobs_.pop_front();
        writingSequence_ = job.sequence;
        writingPath_ = job.path;
        lock.unlock();
        Write(job);
        lock.lock();
        written_ = job.sequence;
        writingSequence_ = 0;
        done_.notify_all();
    }
}

void FileWriteQueue::Write(const Job &job)
{
    if (!job.directory.empty())
        Platform::EnsureDirectory(job.directory);
    FILE *file = Platform::OpenFile(job.path.c_str(), "ab");
    if (!file)
        return;
    std::fwrite(job.text.data(), 1, job.text.size(), file);
    std::fclose(file);
}

FileWriteQueue::~FileWriteQueue()
{
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stopping_ = true;
    }
    wake_.notify_one();
    if (worker_.joinable())
        worker_.join();
}
} // namespace Priston::Persistence
