#pragma once

#include "Assets/AssetMath.h"

namespace Priston
{
namespace Assets
{

// Allocate once when binding a validated skeleton; sampling and skinning reuse
// caller-owned contiguous storage and perform no heap allocations.
class PoseWorkspace
{
public:
	explicit PoseWorkspace(std::size_t jointCount);
	bool Sample(const SkeletonAsset &skeleton, std::size_t clipIndex, float seconds, bool loop, const std::vector<Transform> *blendFrom = nullptr, float blend = 1.0f);
	bool SampleLocal(const SkeletonAsset &skeleton, std::size_t clipIndex, float seconds, bool loop, const std::vector<Transform> *blendFrom = nullptr, float blend = 1.0f);
	bool Compose(const SkeletonAsset &skeleton);
	const std::vector<Transform> &LocalPose() const;
	const std::vector<Matrix> &Palette() const;

private:
	friend class PoseAttachment;
	std::vector<Transform> locals_;
	std::vector<Matrix> globals_;
	std::vector<Matrix> palette_;
};

// A separately animated head/accessory retains the common ancestor chain.
// Its owned subtree drives matching seam joints in the body; other joints
// inherit the body pose. Bind validates names, parentage and bind transforms
// once. Compose operates on sampled locals without allocations or lookups.
class PoseAttachment
{
public:
	bool Bind(const SkeletonAsset &body, const SkeletonAsset &attachment, const std::string &ownedRoot, std::string &error);
	bool Compose(const SkeletonAsset &bodySkeleton, PoseWorkspace &body, const SkeletonAsset &attachmentSkeleton, PoseWorkspace &attachment) const;

private:
	struct Link
	{
		std::size_t body;
		std::size_t attachment;
	};
	std::vector<Link> inherited_;
	std::vector<Link> owned_;
	const SkeletonAsset *bodySkeleton_ = nullptr;
	const SkeletonAsset *attachmentSkeleton_ = nullptr;
	std::size_t bodyCount_ = 0;
	std::size_t attachmentCount_ = 0;
};

// Diagnostic/reference position skinning. Binding must have passed validation.
// The renderer will provide its own GPU implementation behind a separate API.
bool SkinPositions(const MeshAsset &mesh, const std::vector<Matrix> &palette, Vec3 *output, std::size_t outputCount);

}
}
