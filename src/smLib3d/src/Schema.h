#pragma once

#include <smLib3d/Library.h>
#include <type_traits>

// The explicit field sequence of every record. The codec writes these fields in
// order, except meshes and animation tracks, whose streams Binary.cpp encodes
// compactly. Never serialize sizeof(T), padding, addresses or STL layouts.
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
// A version-2 container whose chunks all have the current layout. Files from an
// earlier converter are rebuilt from their original source, never decoded.
bool HasCurrentLayout(const std::vector<std::uint8_t> &bytes) noexcept;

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
template<class A> void Fields(A &a, Vec2f &v)
{
	a(v.x, v.y);
}
template<class A> void Fields(A &a, Vec3f &v)
{
	a(v.x, v.y, v.z);
}
template<class A> void Fields(A &a, Vec4f &v)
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
	a(v.path, v.opacityPath, v.colorSpace, v.encodedImage, v.alphaCoverage, v.sourcePath, v.sourceOpacityPath);
}
template<class A> void Fields(A &a, TextureBinding &v)
{
	a(v.texture, v.semantic, v.uvSet, v.offset, v.scale, v.rotation, v.channel, v.blendOperation, v.coordinateEffect);
	a(v.wrapS, v.wrapT, v.minFilter, v.magFilter);
}
template<class A> void Fields(A &a, Material &v)
{
	a(v.name, v.model, v.blend, v.baseColor, v.emissive, v.roughness, v.metallic, v.alphaCutoff, v.doubleSided);
	a(v.enabled, v.opacityMap, v.shading, v.textureMode, v.textureClip, v.serial);
	a(v.renderFlags, v.surfaceFlags, v.displacementEffect, v.textures, v.animationTextures, v.textureFrameSeconds);
	a(v.animationFrame, v.animationMask, v.alphaMode, v.normalScale, v.occlusionStrength, v.heightScale);
}
template<class A> void Fields(A &a, MaterialLayers &v)
{
	a(v.clearcoat, v.clearcoatRoughness, v.clearcoatNormalScale, v.sheenColor, v.sheenRoughness, v.diffuseTransmission,
		v.diffuseTransmissionColor, v.subsurface);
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
template<class A> void Fields(A &a, Mesh &v)
{
	a(v.name, v.node, v.colorEffect, v.clipFlags, v.positions, v.normals, v.tangents, v.colors, v.uvSets, v.indices, v.primitives);
	a(v.skin, v.influences, v.vertexLighting, v.lightingVectors, v.collisionNormals);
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
}
template<class A> void Fields(A &a, RotationKey &v)
{
	a(v.time, v.value);
}
template<class A> void Fields(A &a, VectorTangents &v)
{
	a(v.in, v.out);
}
template<class A> void Fields(A &a, RotationTangents &v)
{
	a(v.in, v.out);
}
template<class A> void Fields(A &a, MatrixSegment &v)
{
	a(v.start, v.end, v.From(), v.To(), v.interpolation);
}
template<class A> void Fields(A &a, NodeTrack &v)
{
	a(v.node, v.start, v.end, v.rest, v.restRotation, v.affineRotation, v.quantizedScale, v.scaleBeforeRotation, v.endExclusive);
	a(v.constant, v.clampBeforeFirstKey);
	a(v.translations, v.rotations, v.scales, v.translationTangents, v.rotationTangents, v.scaleTangents, v.matrixRotations);
	a(v.translationInterpolation, v.rotationInterpolation, v.scaleInterpolation);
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
