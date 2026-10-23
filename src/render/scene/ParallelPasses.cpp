#include "render/scene/ParallelPasses.h"

#include "core/jobs/JobSystem.h"

#include <exception>

namespace Priston::Render
{
unsigned int ParallelPasses::Add(Record record, std::vector<unsigned int> after,
    std::vector<ModernTextureHandle> outputs)
{
    passes_.push_back({std::move(record), std::move(after), std::move(outputs)});
    return static_cast<unsigned int>(passes_.size() - 1);
}

void ParallelPasses::Run(Vulkan::Device &device, const Record &final, const std::vector<unsigned int> &finalAfter,
    bool parallel)
{
    const auto finish = [](ModernContext &context, const Pass &pass) {
        for(ModernTextureHandle output : pass.outputs)
            if(output)
                context.TransitionForSampling(*output);
    };
    const auto count = static_cast<unsigned int>(passes_.size());
    if(!count || !parallel || !device.BeginParallel(count))
    {
        for(const Pass &pass : passes_)
        {
            pass.record(device.Immediate());
            finish(device.Immediate(), pass);
        }
        passes_.clear();
        final(device.Immediate());
        return;
    }
    for(unsigned int index = 0; index < count; ++index)
        for(ModernTextureHandle output : passes_[index].outputs)
            if(output)
            {
                for(unsigned int later = index + 1; later < count; ++later)
                    device.Parallel(later).AssumeSampled(*output);
                device.Immediate().AssumeSampled(*output);
            }
    auto &jobs = Jobs::JobSystem::Instance();
    std::vector<Jobs::JobHandle> handles;
    handles.reserve(count);
    for(unsigned int index = 0; index < count; ++index)
    {
        std::vector<Jobs::JobHandle> dependencies;
        for(const unsigned int before : passes_[index].after)
            dependencies.push_back(handles[before]);
        handles.push_back(jobs.Submit([&, index] {
            ModernContext &context = device.Parallel(index);
            passes_[index].record(context);
            finish(context, passes_[index]);
        }, Jobs::Priority::Frame, dependencies));
    }
    std::exception_ptr error;
    try
    {
        // With a worker for every pass, the calling thread keeps itself for the
        // final work instead of taking a pass the final work does not wait for.
        const bool help = jobs.WorkerCount() < count;
        for(const unsigned int before : finalAfter)
            jobs.Wait(handles[before], help);
        final(device.Immediate());
    }
    catch(...)
    {
        error = std::current_exception();
    }
    for(const auto &handle : handles)
        try
        {
            jobs.Wait(handle);
        }
        catch(...)
        {
            if(!error)
                error = std::current_exception();
        }
    device.EndParallel();
    passes_.clear();
    if(error)
        std::rethrow_exception(error);
}
} // namespace Priston::Render
