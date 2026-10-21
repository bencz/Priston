#pragma once

#include <smLib3d/Library.h>
#include "core/GameMath.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <unordered_map>

namespace smLib3d::detail
{
inline void Require(bool condition, const std::string &message)
{
	if (!condition)
	{
		throw Error(message);
	}
}

inline std::string Fold(std::string value)
{
	for (char &character : value)
	{
		if (character >= 'A' && character <= 'Z')
		{
			character = static_cast<char>(character - 'A' + 'a');
		}
		if (character == '\\')
		{
			character = '/';
		}
	}
	return value;
}

class Bytes
{
public:
	Bytes(const std::uint8_t *data, std::uint64_t size) : data_(data), size_(size)
	{
	}
	explicit Bytes(const std::vector<std::uint8_t> &data) : Bytes(data.data(), data.size())
	{
	}
	std::uint64_t Size() const
	{
		return size_;
	}
	std::uint8_t U8(std::uint64_t offset) const
	{
		return *Slice(offset, 1).data_;
	}
	Bytes Slice(std::uint64_t offset, std::uint64_t length) const
	{
		Require(offset <= size_ && length <= size_ - offset, "Truncated source record");
		return Bytes(data_ + offset, length);
	}
	std::uint32_t U32(std::uint64_t offset) const
	{
		const auto bytes = Slice(offset, 4).data_;
		return bytes[0] | (std::uint32_t(bytes[1]) << 8) | (std::uint32_t(bytes[2]) << 16) | (std::uint32_t(bytes[3]) << 24);
	}
	std::uint16_t U16(std::uint64_t offset) const
	{
		const auto bytes = Slice(offset, 2).data_;
		return static_cast<std::uint16_t>(bytes[0] | (std::uint16_t(bytes[1]) << 8));
	}
	std::int32_t I32(std::uint64_t offset) const
	{
		const auto bits = U32(offset);
		std::int32_t value = 0;
		std::memcpy(&value, &bits, 4);
		return value;
	}
	std::int16_t I16(std::uint64_t offset) const
	{
		const auto bits = U16(offset);
		std::int16_t value = 0;
		std::memcpy(&value, &bits, 2);
		return value;
	}
	double F32(std::uint64_t offset) const
	{
		const auto bits = U32(offset);
		float value = 0;
		std::memcpy(&value, &bits, 4);
		Require(std::isfinite(value), "Source contains a non-finite float");
		return value;
	}
	std::string String(std::uint64_t offset, std::uint64_t maximum) const
	{
		const auto start = reinterpret_cast<const char *>(Slice(offset, maximum).data_);
		const auto end = static_cast<const char *>(std::memchr(start, 0, static_cast<std::size_t>(maximum)));
		Require(end != nullptr, "Unterminated source string");
		return std::string(start, end);
	}
	bool Starts(const char *signature) const
	{
		const auto size = std::strlen(signature);
		return size_ >= size && std::memcmp(data_, signature, size) == 0;
	}
	bool Matches(const std::uint8_t *signature, std::size_t length) const
	{
		return size_ >= length && std::memcmp(data_, signature, length) == 0;
	}
private:
	const std::uint8_t *data_;
	std::uint64_t size_;
};

class ImportBudget
{
public:
	explicit ImportBudget(const Limits &limits) : limits_(limits)
	{
	}
	void Claim(std::uint64_t count, std::uint64_t stride)
	{
		Require(count <= limits_.elements && count <= (limits_.allocationBytes - used_) / stride, "Import exceeds allocation budget");
		used_ += count * stride;
	}
private:
	const Limits &limits_;
	std::uint64_t used_ = 0;
};

// Source Q8 arithmetic is confined to asset import/composition. Runtime poses
// and GPU palettes use the native floating-point matrices.
inline std::int32_t SourceInteger(double value)
{
	Require(std::isfinite(value) && value >= std::numeric_limits<std::int32_t>::min() &&
		value <= std::numeric_limits<std::int32_t>::max(), "Value exceeds source integer range");
	return static_cast<std::int32_t>(value);
}

inline smMATRIX SourceBind(const Matrix &matrix)
{
	int values[16];
	constexpr unsigned axes[] = {0, 2, 1, 3};
	for (unsigned row = 0; row < 4; ++row)
		for (unsigned column = 0; column < 4; ++column)
			values[axes[column] * 4 + axes[row]] = SourceInteger(matrix(row, column) * 256);
	smMATRIX result;
	std::memcpy(&result, values, sizeof(result));
	return result;
}

inline Matrix ImportedBind(const smMATRIX &matrix)
{
	int values[16];
	std::memcpy(values, &matrix, sizeof(matrix));
	constexpr unsigned axes[] = {0, 2, 1, 3};
	Matrix result;
	for (unsigned row = 0; row < 4; ++row)
		for (unsigned column = 0; column < 4; ++column)
			result(row, column) = values[axes[column] * 4 + axes[row]] / 256.0;
	return result;
}

inline Matrix SourceRelativeBind(const Matrix &world, const Matrix &parentInverse)
{
	auto bind = SourceBind(world), inverse = SourceBind(parentInverse);
	smMATRIX relative;
	smMatrixMult(relative, bind, inverse);
	return ImportedBind(relative);
}

inline Vec3 SwapAxes(Vec3 value)
{
	return {value.x, value.z, value.y};
}

inline Matrix SourceMatrix(const Bytes &bytes, std::uint64_t offset, bool fixed)
{
	Matrix result;
	constexpr std::size_t axes[] = {0, 2, 1, 3};
	for (std::size_t row = 0; row < 4; ++row)
	{
		for (std::size_t column = 0; column < 4; ++column)
		{
			const auto position = offset + (axes[column] * 4 + axes[row]) * 4;
			result(row, column) = fixed ? bytes.I32(position) / SourcePositionScale : bytes.F32(position);
		}
	}
	return result;
}

inline Matrix SourceQuaternion(double x, double y, double z, double w)
{
	// The reference stores a column-style quaternion matrix but applies it to
	// row vectors. Transpose and change axes without normalizing its magnitude.
	const double raw[4][4] = {
		{1 - 2 * (y * y + z * z), 2 * (x * y - w * z), 2 * (x * z + w * y), 0},
		{2 * (x * y + w * z), 1 - 2 * (x * x + z * z), 2 * (y * z - w * x), 0},
		{2 * (x * z - w * y), 2 * (y * z + w * x), 1 - 2 * (x * x + y * y), 0},
		{0, 0, 0, 1}};
	constexpr std::size_t axes[] = {0, 2, 1, 3};
	Matrix result;
	for (std::size_t row = 0; row < 4; ++row)
	{
		for (std::size_t column = 0; column < 4; ++column)
		{
			result(row, column) = raw[axes[column]][axes[row]];
		}
	}
	return result;
}

inline bool SourceTextureCoverage(const std::string &path, const std::string &opacity)
{
	// FILE32 authoring paths can contain legacy bytes. Coverage depends on the
    // ASCII suffix, not conversion of the entire path to a native Unicode path.
    return !opacity.empty() || (path.size() >= 4 && Fold(path.substr(path.size() - 4)) == ".tga");
}

inline Index AddTexture(Asset &asset, std::string path, std::string opacity = {}, ColorSpace color = ColorSpace::Srgb)
{
	std::replace(path.begin(), path.end(), '\\', '/');
	std::replace(opacity.begin(), opacity.end(), '\\', '/');
	for (Index i = 0; i < asset.textures.size(); ++i)
	{
		const auto &texture = asset.textures[i];
		if (Fold(texture.path) == Fold(path) && Fold(texture.opacityPath) == Fold(opacity) && texture.colorSpace == color)
		{
			return i;
		}
	}
	const bool alphaCoverage = SourceTextureCoverage(path, opacity);
	asset.textures.push_back({std::move(path), std::move(opacity), color, {}, alphaCoverage});
	return asset.textures.size() - 1;
}

inline void AppendPrimitive(Mesh &mesh, Index material)
{
	if (mesh.primitives.empty() || mesh.primitives.back().material != material)
	{
		mesh.primitives.push_back({mesh.indices.size(), 0, material});
	}
	mesh.primitives.back().indexCount += 3;
}

// A stage corner's rendering normal: its triangle's inward collision plane
// reversed, or up for a zero plane, at the renderer's float precision.
inline Vec3 StageShadingNormal(const Vec3 &plane)
{
	const Vec3 normal = Dot(plane, plane) > 0 ? Normalize(plane * -1) : Vec3{0, 1, 0};
	return {static_cast<float>(normal.x), static_cast<float>(normal.y), static_cast<float>(normal.z)};
}

// Vertex classes of a mesh by first use: map[v] is the class of vertex v and
// sources[c] its first vertex. Normals take part unless excluded.
void VertexClasses(const Mesh &mesh, bool normals, std::vector<Index> &map, std::vector<Index> &sources);

// Copies the attributes of the listed vertices into a new vertex set with the
// same primitives and collision planes and no indices.
Mesh GatherVertices(const Mesh &mesh, const std::vector<Index> &sources);

// Merges corners whose every attribute is identical; triangle order is kept.
void WeldVertices(Mesh &mesh);

// Shared last step of every importer: unused materials go, tangents exist only
// for normal/height mapped meshes (MikkTSpace), streams take the renderer's
// float precision and equal corners share one vertex.
void PrepareForStorage(Asset &asset);

// Skeleton joints bind by name, and some original SMBs repeat a bone name
// (MonWolverin's two "Bip mBs"). A rig (an asset without meshes) keeps its first
// node of a name and renames later ones "name#2", "name#3", ... in node order;
// BindSkeleton binds a repeated joint name to the next unused such node.
std::string RepeatedNodeName(const std::string &name, std::size_t occurrence);
void MakeRigNodeNamesUnique(Asset &asset);

inline std::unordered_map<std::string, Index> NodeMap(const Asset &asset)
{
	std::unordered_map<std::string, Index> result;
	for (Index i = 0; i < asset.nodes.size(); ++i)
	{
		// Source lookup is case-insensitive and selects the first matching node.
		// Names are labels, not identities: repeated scene objects remain distinct.
		result.emplace(Fold(asset.nodes[i].name), i);
	}
	return result;
}
}
