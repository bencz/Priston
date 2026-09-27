#pragma once

#include "render/scene/WorldBatchState.h"

#include <algorithm>
#include <vector>

namespace Priston::Render
{
// Indices in the authored four-pass order. Ordinary front, ordinary rear
// (reverse), render_latter front, render_latter rear (reverse). Geometry with
// zero indices is never submitted. Material/texture visibility and GPU state
// remain separate from this ordering contract.
//
// Given a camera, ordinary opaque native batches come first, nearest first, so
// depth testing rejects what they hide. Classic (Priston) batches blend their
// edges in authored order and keep it; opaque geometry is order-independent.
class WorldBatchOrder
{
    const std::vector<WorldBatchState>& batches_;
    std::vector<std::size_t> front_;
    std::vector<bool> sorted_;
public:
    explicit WorldBatchOrder(const std::vector<WorldBatchState>& batches) : batches_(batches) {}
    WorldBatchOrder(const std::vector<WorldBatchState>& batches, const float camera[3]) : batches_(batches)
    {
        std::vector<std::pair<float, std::size_t>> distances;
        for(std::size_t index = 0; index < batches.size(); ++index)
        {
            const auto& batch = batches[index].geometry;
            if(!batch.indexCount || BatchUsesLatePass(batch) || BatchUsesRenderLatter(batch) ||
                BatchBlendMode(batch) != BlendMode::Opaque || batch.descriptor.shadingModel == ShadingModel::Priston)
                continue;
            float distance = 0.0f;
            if(batch.hasBounds)
                for(int axis = 0; axis < 3; ++axis)
                {
                    const float nearest = std::clamp(camera[axis], batch.boundsMin[axis], batch.boundsMax[axis]) - camera[axis];
                    distance += nearest * nearest;
                }
            distances.emplace_back(distance, index);
        }
        if(distances.empty())
            return;
        std::stable_sort(distances.begin(), distances.end(),
            [](const auto& a, const auto& b) { return a.first < b.first; });
        sorted_.assign(batches.size(), false);
        front_.reserve(distances.size());
        for(const auto& entry : distances)
        {
            front_.push_back(entry.second);
            sorted_[entry.second] = true;
        }
    }
    class Iterator
    {
        const WorldBatchOrder* order_;
        unsigned int pass_;
        std::size_t position_ = 0;
        const std::vector<WorldBatchState>& Batches() const { return order_->batches_; }
        void Seek()
        {
            for(;;)
            {
                if(pass_ == 0)
                {
                    if(position_ < order_->front_.size()) return;
                    pass_ = 1; position_ = 0;
                    continue;
                }
                if(pass_ > 4) return;
                if(position_ == Batches().size()) { ++pass_; position_ = 0; continue; }
                const std::size_t index = **this;
                const auto& batch = Batches()[index].geometry;
                const unsigned int authored = pass_ - 1;
                if(batch.indexCount && BatchUsesLatePass(batch) == ((authored & 1) != 0) &&
                    BatchUsesRenderLatter(batch) == (authored >= 2) &&
                    !(authored == 0 && !order_->sorted_.empty() && order_->sorted_[index])) return;
                ++position_;
            }
        }
    public:
        Iterator(const WorldBatchOrder& order, unsigned int pass) : order_(&order), pass_(pass) { Seek(); }
        std::size_t operator*() const
        {
            if(pass_ == 0) return order_->front_[position_];
            const std::size_t order = position_;
            return ((pass_ - 1) & 1) ? Batches().size() - 1 - order : order;
        }
        Iterator& operator++() { ++position_; Seek(); return *this; }
        bool operator!=(const Iterator& other) const
        { return order_ != other.order_ || pass_ != other.pass_ || position_ != other.position_; }
    };
    Iterator begin() const { return Iterator(*this, 0); }
    Iterator end() const { return Iterator(*this, 5); }
};
}
