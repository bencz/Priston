#include "Animation.h"

#include <algorithm>
#include <cmath>
#include <unordered_map>

namespace Priston
{
namespace Assets
{
namespace
{

Transform Interpolate(const Transform &first, const Transform &second, float fraction)
{
	Transform result;
	for (std::size_t axis = 0; axis < 3; ++axis)
	{
		result.translation[axis] = first.translation[axis] + fraction * (second.translation[axis] - first.translation[axis]);
		result.scale[axis] = first.scale[axis] + fraction * (second.scale[axis] - first.scale[axis]);
	}
	float dot = 0;
	for (std::size_t axis = 0; axis < 4; ++axis)
	{
		dot += first.rotation[axis] * second.rotation[axis];
	}
	float sign = 1;
	if (dot < 0)
	{
		sign = -1;
		dot = -dot;
	}
	dot = std::min(dot, 1.0f);
	float firstWeight = 1 - fraction;
	float secondWeight = fraction;
	if (dot < 0.9995f)
	{
		const float angle = std::acos(dot);
		const float reciprocalSine = 1 / std::sin(angle);
		firstWeight = std::sin((1 - fraction) * angle) * reciprocalSine;
		secondWeight = std::sin(fraction * angle) * reciprocalSine;
	}
	float lengthSquared = 0;
	for (std::size_t axis = 0; axis < 4; ++axis)
	{
		result.rotation[axis] = firstWeight * first.rotation[axis] + secondWeight * sign * second.rotation[axis];
		lengthSquared += result.rotation[axis] * result.rotation[axis];
	}
	const float reciprocalLength = 1 / std::sqrt(lengthSquared);
	for (float &value : result.rotation)
	{
		value *= reciprocalLength;
	}
	return result;
}

}

PoseWorkspace::PoseWorkspace(std::size_t jointCount) : locals_(jointCount), globals_(jointCount), palette_(jointCount)
{
}

bool PoseWorkspace::Sample(const SkeletonAsset &skeleton, std::size_t clipIndex, float seconds, bool loop, const std::vector<Transform> *blendFrom, float blend)
{
	return SampleLocal(skeleton, clipIndex, seconds, loop, blendFrom, blend) && Compose(skeleton);
}

bool PoseWorkspace::SampleLocal(const SkeletonAsset &skeleton, std::size_t clipIndex, float seconds, bool loop, const std::vector<Transform> *blendFrom, float blend)
{
	if (globals_.size() != skeleton.joints.size() || clipIndex >= skeleton.clips.size() || !std::isfinite(seconds))
	{
		return false;
	}
	if (!std::isfinite(blend) || blend < 0 || blend > 1 || (blendFrom && blendFrom->size() != locals_.size()))
	{
		return false;
	}
	const AnimationClip &clip = skeleton.clips[clipIndex];
	if (clip.frameCount == 0 || clip.samples.size() != std::uint64_t(clip.frameCount) * skeleton.joints.size() || !(clip.sampleRate > 0) || !std::isfinite(clip.sampleRate))
	{
		return false;
	}
	const double lastFrame = clip.frameCount - 1;
	double frame = static_cast<double>(seconds) * clip.sampleRate;
	if (loop && lastFrame > 0)
	{
		frame = std::fmod(frame, lastFrame);
		if (frame < 0)
		{
			frame += lastFrame;
		}
	}
	else
	{
		frame = std::max(0.0, std::min(frame, lastFrame));
	}
	const auto first = static_cast<std::uint32_t>(frame);
	const auto second = std::min(first + 1, clip.frameCount - 1);
	const float fraction = static_cast<float>(frame - first);
	const std::size_t firstOffset = std::size_t(first) * skeleton.joints.size();
	const std::size_t secondOffset = std::size_t(second) * skeleton.joints.size();
	for (std::size_t index = 0; index < skeleton.joints.size(); ++index)
	{
		const Joint &joint = skeleton.joints[index];
		if (joint.parent < -1 || joint.parent >= static_cast<std::int64_t>(index))
		{
			return false;
		}
		locals_[index] = Interpolate(clip.samples[firstOffset + index], clip.samples[secondOffset + index], fraction);
		if (blendFrom && blend < 1)
		{
			locals_[index] = Interpolate((*blendFrom)[index], locals_[index], blend);
		}
	}
	return true;
}

bool PoseWorkspace::Compose(const SkeletonAsset &skeleton)
{
	if (globals_.size() != skeleton.joints.size())
	{
		return false;
	}
	for (std::size_t index = 0; index < skeleton.joints.size(); ++index)
	{
		const Joint &joint = skeleton.joints[index];
		if (joint.parent < -1 || joint.parent >= static_cast<std::int64_t>(index))
		{
			return false;
		}
		globals_[index] = TransformMatrix(locals_[index]);
		if (joint.parent >= 0)
		{
			globals_[index] = Multiply(globals_[joint.parent], globals_[index]);
		}
		palette_[index] = Multiply(globals_[index], joint.inverseBind);
	}
	return true;
}

const std::vector<Transform> &PoseWorkspace::LocalPose() const
{
	return locals_;
}

const std::vector<Matrix> &PoseWorkspace::Palette() const
{
	return palette_;
}

bool PoseAttachment::Bind(const SkeletonAsset &body, const SkeletonAsset &attachment, const std::string &ownedRoot, std::string &error)
{
	bodySkeleton_ = nullptr;
	attachmentSkeleton_ = nullptr;
	bodyCount_ = 0;
	attachmentCount_ = 0;
	inherited_.clear();
	owned_.clear();
	if (!ValidateSkeleton(body, LoadLimits(), error) || !ValidateSkeleton(attachment, LoadLimits(), error))
	{
		return false;
	}
	std::unordered_map<std::string, std::size_t> bodyIndices;
	for (std::size_t index = 0; index < body.joints.size(); ++index)
	{
		bodyIndices.emplace(body.joints[index].name, index);
	}
	if (ownedRoot.empty() || bodyIndices.find(ownedRoot) == bodyIndices.end())
	{
		error = "Attachment root is missing from the body skeleton";
		return false;
	}
	bool rootFound = false;
	std::vector<bool> owned(attachment.joints.size(), false);
	for (std::size_t index = 0; index < attachment.joints.size(); ++index)
	{
		const Joint &joint = attachment.joints[index];
		if (joint.parent < -1 || joint.parent >= static_cast<std::int64_t>(index))
		{
			error = "Attachment hierarchy is not parent-first";
			return false;
		}
		owned[index] = joint.name == ownedRoot || (joint.parent >= 0 && owned[joint.parent]);
		rootFound = rootFound || joint.name == ownedRoot;
		const auto found = bodyIndices.find(joint.name);
		if (found == bodyIndices.end())
		{
			if (!owned[index])
			{
				error = "Attachment inherited joint is missing from the body: " + joint.name;
				return false;
			}
			continue;
		}
		const Joint &bodyJoint = body.joints[found->second];
		if (bodyJoint.parent < -1 || bodyJoint.parent >= static_cast<std::int64_t>(found->second))
		{
			error = "Body hierarchy is not parent-first";
			return false;
		}
		const std::string bodyParent = bodyJoint.parent < 0 ? "" : body.joints[bodyJoint.parent].name;
		const std::string attachmentParent = joint.parent < 0 ? "" : attachment.joints[joint.parent].name;
		if (bodyParent != attachmentParent)
		{
			error = "Attachment parent differs from the body at " + joint.name;
			return false;
		}
		const Matrix bodyRest = TransformMatrix(bodyJoint.rest);
		const Matrix attachmentRest = TransformMatrix(joint.rest);
		for (std::size_t component = 0; component < bodyRest.size(); ++component)
		{
			if (std::abs(bodyRest[component] - attachmentRest[component]) > 0.0001f
				|| std::abs(bodyJoint.inverseBind[component] - joint.inverseBind[component]) > 0.0001f)
			{
				error = "Attachment bind transform differs from the body at " + joint.name;
				return false;
			}
		}
		Link link = {found->second, index};
		if (owned[index])
		{
			owned_.push_back(link);
		}
		else
		{
			inherited_.push_back(link);
		}
	}
	if (!rootFound)
	{
		error = "Attachment animation root is missing from its skeleton";
		return false;
	}
	bodySkeleton_ = &body;
	attachmentSkeleton_ = &attachment;
	bodyCount_ = body.joints.size();
	attachmentCount_ = attachment.joints.size();
	return true;
}

bool PoseAttachment::Compose(const SkeletonAsset &bodySkeleton, PoseWorkspace &body, const SkeletonAsset &attachmentSkeleton, PoseWorkspace &attachment) const
{
	if (&bodySkeleton != bodySkeleton_ || &attachmentSkeleton != attachmentSkeleton_ || bodyCount_ == 0 || body.locals_.size() != bodyCount_ || attachment.locals_.size() != attachmentCount_
		|| bodySkeleton.joints.size() != bodyCount_ || attachmentSkeleton.joints.size() != attachmentCount_)
	{
		return false;
	}
	for (const Link &link : inherited_)
	{
		attachment.locals_[link.attachment] = body.locals_[link.body];
	}
	for (const Link &link : owned_)
	{
		body.locals_[link.body] = attachment.locals_[link.attachment];
	}
	return body.Compose(bodySkeleton) && attachment.Compose(attachmentSkeleton);
}

bool SkinPositions(const MeshAsset &mesh, const std::vector<Matrix> &palette, Vec3 *output, std::size_t outputCount)
{
	if (output == nullptr || outputCount < mesh.vertices.size() || mesh.skin.size() != mesh.vertices.size())
	{
		return false;
	}
	for (std::size_t index = 0; index < mesh.vertices.size(); ++index)
	{
		Vec3 position = {{0, 0, 0}};
		const SkinVertex &skin = mesh.skin[index];
		for (std::size_t influence = 0; influence < skin.weights.size(); ++influence)
		{
			const float weight = skin.weights[influence];
			if (weight == 0)
			{
				continue;
			}
			if (skin.joints[influence] >= palette.size())
			{
				return false;
			}
			const Vec3 transformed = TransformPoint(palette[skin.joints[influence]], mesh.vertices[index].position);
			for (std::size_t axis = 0; axis < 3; ++axis)
			{
				position[axis] += weight * transformed[axis];
			}
		}
		output[index] = position;
	}
	return true;
}

}
}
