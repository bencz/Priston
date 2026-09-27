#pragma once

#include <smLib3d/Library.h>
#include <type_traits>

// The explicit field sequence is the version-2.00 wire schema. Never serialize
// sizeof(T), padding, addresses, STL representation or native enum widths.
namespace smLib3d::detail
{
// Decoded storage records may still address an external palette. Only Resolve
// publishes a validated runtime Asset; cache metadata inspection needs no rig.
struct BinaryAsset
{
	Asset asset;
	std::vector<std::string> joints;
	Asset Resolve(const Limits &limits, const SkeletonResolver &resolveSkeleton);
};
BinaryAsset DecodeBinary(const std::vector<std::uint8_t> &bytes, const Limits &limits);

template<class A, class T>
void Fields(A &a, T &v);

template<class A, class T>
void Vector2(A &a, T &v)
{
	a(v.x, v.y);
}

template<class A> void Fields(A &a, Vec2 &v)
{
	a(v.x, v.y);
}
template<class A> void Fields(A &a, Vec3 &v)
{
	a(v.x, v.y, v.z);
}
template<class A> void Fields(A &a, Vec4 &v)
{
	a(v.x, v.y, v.z, v.w);
}
template<class A> void Fields(A &a, Quaternion &v)
{
	a(v.x, v.y, v.z, v.w);
}
template<class A> void Fields(A &a, Bounds &v)
{
	a(v.empty, v.minimum, v.maximum);
}
template<class A> void Fields(A &a, Matrix &v)
{
	for (auto &value : v.values)
	{
		a(value);
	}
}
template<class A> void Fields(A &a, Transform &v)
{
	a(v.translation, v.rotation, v.scale);
}
template<class A> void Fields(A &a, Texture &v)
{
	a(v.path, v.opacityPath, v.colorSpace);
	if (a.SchemaVersion() >= 2)
	{
		a(v.encodedImage);
	}
	if (a.SchemaVersion() >= 3)
	{
		a(v.alphaCoverage);
	}
	if (a.SchemaVersion() >= 4)
	{
		a(v.sourcePath, v.sourceOpacityPath);
	}
}
template<class A> void Fields(A &a, TextureBinding &v)
{
	a(v.texture, v.semantic, v.uvSet, v.offset, v.scale, v.rotation, v.channel, v.blendOperation, v.coordinateEffect);
	if (a.SchemaVersion() >= 2)
	{
		a(v.wrapS, v.wrapT, v.minFilter, v.magFilter);
	}
}
template<class A> void Fields(A &a, Material &v)
{
	a(v.name, v.model, v.blend, v.baseColor, v.emissive, v.roughness, v.metallic, v.alphaCutoff, v.doubleSided);
	a(v.enabled, v.opacityMap, v.shading, v.textureMode, v.textureClip, v.serial);
	a(v.renderFlags, v.surfaceFlags, v.displacementEffect, v.textures, v.animationTextures, v.textureFrameSeconds);
	a(v.animationFrame, v.animationMask);
	if (a.SchemaVersion() >= 2)
	{
		a(v.alphaMode, v.normalScale, v.occlusionStrength);
	}
}
template<class A> void Fields(A &a, Influence &v)
{
	a(v.joint, v.weight);
}
template<class A> void Fields(A &a, InfluenceRange &v)
{
	a(v.first, v.count);
}
template<class A> void Fields(A &a, Primitive &v)
{
	a(v.firstIndex, v.indexCount, v.material);
}
// Mesh chunk version 4 stores a vector stream as float32 when every component
// survives the round trip exactly, and indices in 32 bits when they fit;
// otherwise at full width. The in-memory asset is unchanged.
template<class T> struct CompactStream
{
	std::vector<T> &values;
};
struct CompactSets
{
	std::vector<std::vector<Vec2>> &sets;
};
template<class T> CompactStream<T> Compact(std::vector<T> &values)
{
	return {values};
}
template<class V, class F> void Components(V &v, F &&f)
{
	f(v.x);
	f(v.y);
	if constexpr (!std::is_same_v<std::remove_const_t<V>, Vec2>) f(v.z);
	if constexpr (std::is_same_v<std::remove_const_t<V>, Vec4>) f(v.w);
}
template<class A> void Fields(A &a, Mesh &v)
{
	if (a.SchemaVersion() >= 4)
	{
		auto positions = Compact(v.positions), normals = Compact(v.normals), lighting = Compact(v.lightingVectors),
			collision = Compact(v.collisionNormals);
		auto tangents = Compact(v.tangents), colors = Compact(v.colors);
		auto indices = Compact(v.indices);
		CompactSets uvSets{v.uvSets};
		a(v.name, v.node, v.colorEffect, v.clipFlags, positions, normals, tangents, colors, uvSets, indices,
			v.primitives, v.skin, v.influences);
		a(v.vertexLighting, lighting, collision);
		return;
	}
	a(v.name, v.node, v.colorEffect, v.clipFlags, v.positions, v.normals, v.tangents, v.colors, v.uvSets, v.indices, v.primitives, v.skin, v.influences);
	if (a.SchemaVersion() >= 2)
	{
		a(v.vertexLighting, v.lightingVectors);
	}
	if (a.SchemaVersion() >= 3)
	{
		a(v.collisionNormals);
	}
}
template<class A> void Fields(A &a, Node &v)
{
	a(v.name, v.parent, v.local, v.inverseBind, v.joint);
}
template<class A> void Fields(A &a, SkeletonReference &v)
{
	a(v.parent, v.world, v.inverse, v.animation, v.motionEnd);
}
template<class A> void Fields(A &a, VectorKey &v)
{
	a(v.time, v.value);
	if (a.SchemaVersion() >= 2)
	{
		a(v.inTangent, v.outTangent);
	}
}
template<class A> void Fields(A &a, RotationKey &v)
{
	a(v.time, v.value);
	if (a.SchemaVersion() >= 2)
	{
		a(v.inTangent, v.outTangent);
	}
}
template<class A> void Fields(A &a, MatrixSegment &v)
{
	// Explicit full matrices remain the disk/fingerprint contract. Reader has
	// a dedicated overload to construct the compact in-memory record.
	a(v.start, v.end, v.From(), v.To(), v.interpolation);
}
template<class A> void Fields(A &a, NodeTrack &v)
{
	a(v.node, v.start, v.end, v.rest, v.restRotation, v.affineRotation, v.quantizedScale, v.scaleBeforeRotation, v.endExclusive);
	a(v.constant, v.clampBeforeFirstKey);
	a(v.translations, v.rotations, v.scales, v.matrixRotations);
	if (a.SchemaVersion() >= 2)
	{
		a(v.translationInterpolation, v.rotationInterpolation, v.scaleInterpolation);
	}
}
template<class A> void Fields(A &a, AnimationEvent &v)
{
	a(v.time, v.name, v.payload);
}
template<class A> void Fields(A &a, AnimationClip &v)
{
	a(v.name, v.duration, v.tracks, v.events);
}
template<class A> void Fields(A &a, Instance &v)
{
	a(v.assetPath, v.transform);
}
template<class A> void Fields(A &a, Light &v)
{
	a(v.name, v.position, v.color, v.range, v.flags);
}
template<class A> void Fields(A &a, Camera &v)
{
	a(v.name, v.transform, v.verticalFov, v.nearPlane, v.farPlane);
}
template<class A> void Fields(A &a, Asset &v)
{
	a(v.kind, v.name, v.origin, v.sourceLightDirection, v.sourceContrast, v.sourceBrightness);
	a(v.sourceDigest, v.dependencyDigest, v.sourceRole, v.texturesMigrated);
	a(v.skeletonPath);
	a(v.sourceMotionRanges, v.authoredBounds, v.hasAuthoredPivot, v.authoredPivot);
	a(v.skeletonReferences);
	a(v.nodes, v.meshes, v.materials, v.textures);
	// The rig's immutable channels are owned and validated by its Model.
	if (v.skeleton) a(v.localAnimations);
	else a(v.animations);
	a(v.instances, v.lights, v.cameras);
}
}
