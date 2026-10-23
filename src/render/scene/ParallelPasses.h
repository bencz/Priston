#pragma once

#include <functional>
#include <vector>

#include "render/backends/BackendTypes.h"

namespace Priston::Render
{
// Independent passes of a frame, recorded at once on the job system's workers
// (Vulkan::Device::BeginParallel). Each pass records with its own context once
// the passes it names in after have recorded; the images it lists in outputs
// end in their sampled state, and the passes added after it and the final work
// sample them without barriers. The final work records with the immediate
// context on the calling thread once the passes in finalAfter have recorded.
// The GPU runs the passes in the order they were added, then the final work.
// Without parallel recording (outside a frame, or when not requested),
// everything records in that order on the immediate context.
class ParallelPasses
{
  public:
    using Record = std::function<void(ModernContext &)>;

    unsigned int Add(Record record, std::vector<unsigned int> after = {},
        std::vector<ModernTextureHandle> outputs = {});
    bool Empty() const { return passes_.empty(); }
    // Records everything and clears the passes.
    void Run(Vulkan::Device &device, const Record &final, const std::vector<unsigned int> &finalAfter,
        bool parallel = true);

  private:
    struct Pass
    {
        Record record;
        std::vector<unsigned int> after;
        std::vector<ModernTextureHandle> outputs;
    };
    std::vector<Pass> passes_;
};
} // namespace Priston::Render
