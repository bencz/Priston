#pragma once

#include "render/scene/WorldBatchState.h"

namespace Priston::Render
{
// Allocation-free indices in the authored four-pass order. Ordinary front,
// ordinary rear (reverse), render_latter front, render_latter rear (reverse).
// Geometry with zero indices is never submitted. Material/texture visibility
// and GPU state remain separate from this ordering contract.
class WorldBatchOrder
{
    const std::vector<WorldBatchState>& batches_;
public:
    explicit WorldBatchOrder(const std::vector<WorldBatchState>& batches) : batches_(batches) {}
    class Iterator
    {
        const std::vector<WorldBatchState>* batches_;
        unsigned int pass_;
        std::size_t order_ = 0;
        void Seek()
        {
            while(pass_ < 4)
            {
                if(order_ == batches_->size()) { ++pass_; order_ = 0; continue; }
                const auto& batch = (*batches_)[**this].geometry;
                if(batch.indexCount && BatchUsesLatePass(batch) == ((pass_ & 1) != 0) &&
                    BatchUsesRenderLatter(batch) == (pass_ >= 2)) return;
                ++order_;
            }
        }
    public:
        Iterator(const std::vector<WorldBatchState>& batches, unsigned int pass)
            : batches_(&batches), pass_(pass) { Seek(); }
        std::size_t operator*() const
        { return (pass_ & 1) ? batches_->size() - 1 - order_ : order_; }
        Iterator& operator++() { ++order_; Seek(); return *this; }
        bool operator!=(const Iterator& other) const
        { return batches_ != other.batches_ || pass_ != other.pass_ || order_ != other.order_; }
    };
    Iterator begin() const { return Iterator(batches_, 0); }
    Iterator end() const { return Iterator(batches_, 4); }
};
}
