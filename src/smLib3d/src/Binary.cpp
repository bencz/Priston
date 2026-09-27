#include <smLib3d/Library.h>
#include "Schema.h"
#include "ImportSupport.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <type_traits>

namespace smLib3d
{
namespace
{
constexpr char ModelSignature[] = "SMD Model data Ver 2.00";
constexpr char StageSignature[] = "SMD Stage data Ver 2.00";
constexpr std::uint64_t HeaderSize = 64;
constexpr std::uint64_t DirectoryEntrySize = 32;
constexpr std::uint32_t ChunkCount = 9;

std::uint32_t Checksum(const std::uint8_t *data, std::size_t size)
{
	static const auto table = []
	{
		std::array<std::uint32_t, 256> result = {};
		for (std::uint32_t i = 0; i < result.size(); ++i)
		{
			std::uint32_t crc = i;
			for (int bit = 0; bit < 8; ++bit)
			{
				crc = (crc >> 1) ^ ((crc & 1) != 0 ? 0xedb88320u : 0);
			}
			result[i] = crc;
		}
		return result;
	}();
	std::uint32_t crc = 0xffffffffu;
	for (std::size_t i = 0; i < size; ++i)
	{
		crc = (crc >> 8) ^ table[(crc ^ data[i]) & 255];
	}
	return ~crc;
}

class Writer
{
public:
	std::uint32_t SchemaVersion() const noexcept
	{
		return 4;
	}
	explicit Writer(const Limits &limits) : limits_(limits)
	{
	}
	std::vector<std::uint8_t> bytes;
	template<class... T> void operator()(const T &...values)
	{
		(Write(values), ...);
	}
	void Integer(std::uint64_t value, std::size_t width)
	{
		if (bytes.size() > limits_.fileBytes || width > limits_.fileBytes - bytes.size())
		{
			throw Error("Encoded file exceeds size budget");
		}
		for (std::size_t i = 0; i < width; ++i)
		{
			bytes.push_back(static_cast<std::uint8_t>(value >> (i * 8)));
		}
	}
private:
	void Write(const std::string &value)
	{
		Integer(value.size(), 8);
		if (value.size() > limits_.fileBytes - bytes.size())
		{
			throw Error("Encoded string exceeds size budget");
		}
		bytes.insert(bytes.end(), value.begin(), value.end());
	}
	template<class T> void Write(const std::vector<T> &values)
	{
		Integer(values.size(), 8);
		for (const auto &value : values)
		{
			Write(value);
		}
	}
	template<class T> void Write(const std::shared_ptr<const T> &value)
	{
		Write(*value); // Ownership is not part of the frozen disk schema.
	}
	static bool FloatExact(double value)
	{
		return static_cast<double>(static_cast<float>(value)) == value;
	}
	void Float(double value)
	{
		const float single = static_cast<float>(value);
		std::uint32_t bits = 0;
		std::memcpy(&bits, &single, 4);
		Integer(bits, 4);
	}
	template<class T> void Write(const detail::CompactStream<T> &stream)
	{
		const auto &values = stream.values;
		Integer(values.size(), 8);
		if constexpr (std::is_same_v<T, Index>)
		{
			const bool narrow = std::all_of(values.begin(), values.end(), [](Index value) { return value <= 0xffffffffu; });
			Integer(narrow ? 4 : 8, 1);
			for (const auto value : values) Integer(value, narrow ? 4 : 8);
		}
		else
		{
			bool single = true;
			for (const auto &value : values)
				detail::Components(value, [&](double component) { single = single && FloatExact(component); });
			Integer(single ? 4 : 8, 1);
			for (const auto &value : values)
				detail::Components(value, [&](double component) { if (single) Float(component); else Write(component); });
		}
	}
	void Write(const detail::CompactSets &stream)
	{
		Integer(stream.sets.size(), 8);
		for (auto &set : stream.sets) Write(detail::Compact(set));
	}
	template<class T> void Write(const T &value)
	{
		if constexpr (std::is_same_v<T, double>)
		{
			static_assert(sizeof(double) == 8 && std::numeric_limits<double>::is_iec559);
			std::uint64_t bits = 0;
			std::memcpy(&bits, &value, 8);
			Integer(bits, 8);
		}
		else if constexpr (std::is_enum_v<T>)
		{
			Integer(static_cast<std::uint32_t>(value), 4);
		}
		else if constexpr (std::is_same_v<T, bool>)
		{
			Integer(value ? 1 : 0, 1);
		}
		else if constexpr (std::is_integral_v<T>)
		{
			Integer(static_cast<std::uint64_t>(value), sizeof(T));
		}
		else
		{
			detail::Fields(*this, const_cast<T &>(value));
		}
	}
	const Limits &limits_;
};

class Reader
{
public:
	std::uint32_t schemaVersion = 1;
	std::uint32_t SchemaVersion() const noexcept
	{
		return schemaVersion;
	}
	Reader(const std::uint8_t *data, std::uint64_t size, const Limits &limits, std::uint64_t &allocated)
		: data_(data), size_(size), limits_(limits), allocated_(allocated)
	{
	}
	template<class... T> void operator()(T &...values)
	{
		(Read(values), ...);
	}
	std::uint64_t Remaining() const
	{
		return size_ - position_;
	}
	std::uint64_t Integer(std::size_t width)
	{
		if (width > Remaining())
		{
			throw Error("Truncated version-2 field");
		}
		std::uint64_t result = 0;
		for (std::size_t i = 0; i < width; ++i)
		{
			result |= static_cast<std::uint64_t>(data_[position_++]) << (8 * i);
		}
		return result;
	}
private:
	void Allocate(std::uint64_t count, std::uint64_t stride, bool payload = true)
	{
		if (count > limits_.elements || (payload && count > Remaining()) || count > (limits_.allocationBytes - allocated_) / stride
			|| count > std::numeric_limits<std::size_t>::max() / stride)
		{
			throw Error("Version-2 allocation exceeds file or memory budget");
		}
		allocated_ += count * stride;
	}
	void Read(MatrixSegment &value)
	{
		double start, end;
		Matrix from, to;
		Interpolation interpolation;
		(*this)(start, end, from, to, interpolation);
		const auto extra = MatrixSegment::ExtraStorageBytes(from, to);
		if (extra) Allocate(1, extra, false);
		value = MatrixSegment(start, end, from, to, interpolation);
	}
	void Read(std::string &value)
	{
		const auto count = Integer(8);
		if (count > limits_.stringBytes)
		{
			throw Error("Version-2 string exceeds limit");
		}
		Allocate(count, 1);
		value.assign(reinterpret_cast<const char *>(data_ + position_), static_cast<std::size_t>(count));
		position_ += count;
	}
	template<class T> void Read(std::vector<T> &values)
	{
		const auto count = Integer(8);
		Allocate(count, sizeof(T));
		values.resize(static_cast<std::size_t>(count));
		for (auto &value : values)
		{
			Read(value);
		}
	}
	template<class T> void Read(detail::CompactStream<T> &stream)
	{
		auto &values = stream.values;
		const auto count = Integer(8);
		const auto width = Integer(1);
		Allocate(count, sizeof(T), false);
		if constexpr (std::is_same_v<T, Index>)
		{
			if (width != 4 && width != 8) throw Error("Invalid version-2 index width");
			if (count > Remaining() / width) throw Error("Truncated version-2 field");
			values.resize(static_cast<std::size_t>(count));
			for (auto &value : values) value = Integer(static_cast<std::size_t>(width));
		}
		else
		{
			if (width != 4 && width != 8) throw Error("Invalid version-2 stream precision");
			values.resize(static_cast<std::size_t>(count));
			for (auto &value : values)
				detail::Components(value, [&](double &component) {
					if (width == 8) { Read(component); return; }
					const auto bits = static_cast<std::uint32_t>(Integer(4));
					float single = 0;
					std::memcpy(&single, &bits, 4);
					if (!std::isfinite(single)) throw Error("Non-finite version-2 number");
					component = single;
				});
		}
	}
	void Read(detail::CompactSets &stream)
	{
		const auto count = Integer(8);
		Allocate(count, sizeof(std::vector<Vec2>), false);
		stream.sets.resize(static_cast<std::size_t>(count));
		for (auto &set : stream.sets)
		{
			auto compact = detail::Compact(set);
			Read(compact);
		}
	}
	template<class T> void Read(std::shared_ptr<const T> &value)
	{
		Allocate(1, sizeof(T));
		auto track = std::make_shared<T>();
		Read(*track);
		value = std::move(track);
	}
	template<class T> void Read(T &value)
	{
		if constexpr (std::is_same_v<T, double>)
		{
			const auto bits = Integer(8);
			std::memcpy(&value, &bits, 8);
			if (!std::isfinite(value))
			{
				throw Error("Non-finite version-2 number");
			}
		}
		else if constexpr (std::is_same_v<T, bool>)
		{
			const auto bit = Integer(1);
			if (bit > 1)
			{
				throw Error("Invalid version-2 boolean");
			}
			value = bit != 0;
		}
		else if constexpr (std::is_enum_v<T>)
		{
			value = static_cast<T>(Integer(4));
		}
		else if constexpr (std::is_integral_v<T>)
		{
			value = static_cast<T>(Integer(sizeof(T)));
		}
		else
		{
			detail::Fields(*this, value);
		}
	}
	const std::uint8_t *data_;
	std::uint64_t size_;
	std::uint64_t position_ = 0;
	const Limits &limits_;
	std::uint64_t &allocated_;
};

template<class Archive, class T> void Chunk(Archive &archive, std::uint32_t id, T &asset)
{
	switch (id)
	{
	case 1:
		archive(asset.name, asset.origin, asset.sourceLightDirection, asset.sourceContrast, asset.sourceBrightness);
		archive(asset.sourceDigest, asset.dependencyDigest, asset.sourceRole, asset.texturesMigrated);
		break;
	case 2:
		archive(asset.nodes);
		break;
	case 3:
		archive(asset.meshes);
		break;
	case 4:
		archive(asset.materials);
		break;
	case 5:
		archive(asset.textures);
		break;
	case 6:
		archive(asset.animations);
		break;
	case 7:
		archive(asset.instances);
		break;
	case 8:
		archive(asset.lights);
		break;
	case 9:
		archive(asset.cameras);
		break;
	default:
		throw Error("Unsupported required chunk");
	}
}
}

bool IsVersion2(const std::vector<std::uint8_t> &bytes) noexcept
{
	return bytes.size() >= 24 && (std::memcmp(bytes.data(), ModelSignature, sizeof(ModelSignature)) == 0
		|| std::memcmp(bytes.data(), StageSignature, sizeof(StageSignature)) == 0);
}

std::vector<std::uint8_t> Encode(const Asset &asset, const Limits &limits)
{
	Validate(asset, limits);
	detail::Require(!asset.skeleton || !asset.skeletonPath.empty(), "Saving a bound SMD requires its SMB path");
	Writer output(limits);
	output.bytes.resize(HeaderSize + ChunkCount * DirectoryEntrySize, 0);
	Writer directory(limits);
	for (std::uint32_t id = 1; id <= ChunkCount; ++id)
	{
		while (output.bytes.size() % 16 != 0)
		{
			output.Integer(0, 1);
		}
		const std::uint64_t start = output.bytes.size();
		if (id == 2 && asset.skeleton)
		{
			const auto count = asset.skeleton->Data().nodes.size();
			output.Integer(asset.nodes.size() - count, 8);
			for (std::size_t node = count; node < asset.nodes.size(); ++node) output(asset.nodes[node]);
		}
		else if (id == 6 && asset.skeleton) output(asset.localAnimations);
		else Chunk(output, id, asset);
		if (id == 1)
		{
			if (asset.skeleton) output.Integer(0, 8); // Source ranges belong to the SMB.
			else output(asset.sourceMotionRanges);
			output(asset.authoredBounds, asset.hasAuthoredPivot, asset.authoredPivot);
			output(asset.skeletonReferences);
			output(asset.skeletonPath);
			output.Integer(asset.skeleton ? asset.skeleton->Data().nodes.size() : 0, 8);
			if (asset.skeleton)
				for (const auto &node : asset.skeleton->Data().nodes) output(node.name);
		}
		const std::uint64_t size = output.bytes.size() - start;
		directory.Integer(id, 4);
		directory.Integer(id == 1 ? 6 : id == 5 ? 4 : id == 3 ? 4 : (id == 4 || id == 6) ? 2 : 1, 4);
		directory.Integer(start, 8);
		directory.Integer(size, 8);
		directory.Integer(Checksum(output.bytes.data() + start, static_cast<std::size_t>(size)), 4);
		directory.Integer(0, 4);
	}
	Writer header(limits);
	header.bytes.resize(24, 0);
	const char *signature = asset.kind == AssetKind::Model ? ModelSignature : StageSignature;
	std::memcpy(header.bytes.data(), signature, sizeof(ModelSignature));
	header.Integer(0x01020304, 4);
	header.Integer(HeaderSize, 4);
	header.Integer(output.bytes.size(), 8);
	header.Integer(HeaderSize, 8);
	header.Integer(ChunkCount, 8);
	header.Integer(Checksum(directory.bytes.data(), directory.bytes.size()), 4);
	header.Integer(Checksum(header.bytes.data(), header.bytes.size()), 4);
	std::copy(header.bytes.begin(), header.bytes.end(), output.bytes.begin());
	std::copy(directory.bytes.begin(), directory.bytes.end(), output.bytes.begin() + HeaderSize);
	return std::move(output.bytes);
}

detail::BinaryAsset detail::DecodeBinary(const std::vector<std::uint8_t> &bytes, const Limits &limits)
{
	if (!IsVersion2(bytes) || bytes.size() < HeaderSize || bytes.size() > limits.fileBytes)
	{
		throw Error("Not a supported version-2 SMD/SMB file");
	}
	std::uint64_t allocated = 0;
	Reader header(bytes.data() + 24, HeaderSize - 24, limits, allocated);
	const auto endian = header.Integer(4);
	const auto headerSize = header.Integer(4);
	const auto fileSize = header.Integer(8);
	const auto directoryOffset = header.Integer(8);
	const auto count = header.Integer(8);
	const auto directoryCrc = header.Integer(4);
	const auto headerCrc = header.Integer(4);
	if (endian != 0x01020304 || headerSize != HeaderSize || fileSize != bytes.size() || directoryOffset != HeaderSize
		|| count != ChunkCount || count * DirectoryEntrySize > bytes.size() - HeaderSize || headerCrc != Checksum(bytes.data(), 60))
	{
		throw Error("Invalid version-2 header");
	}
	if (directoryCrc != Checksum(bytes.data() + directoryOffset, static_cast<std::size_t>(count * DirectoryEntrySize)))
	{
		throw Error("Version-2 directory checksum mismatch");
	}
	BinaryAsset decoded;
	auto &asset = decoded.asset;
	auto &joints = decoded.joints;
	asset.kind = std::memcmp(bytes.data(), ModelSignature, sizeof(ModelSignature)) == 0 ? AssetKind::Model : AssetKind::Stage;
	Reader directory(bytes.data() + directoryOffset, count * DirectoryEntrySize, limits, allocated);
	std::uint64_t previousEnd = HeaderSize + count * DirectoryEntrySize;
	for (std::uint32_t expected = 1; expected <= ChunkCount; ++expected)
	{
		const auto id = directory.Integer(4);
		const auto version = directory.Integer(4);
		const auto offset = directory.Integer(8);
		const auto size = directory.Integer(8);
		const auto crc = directory.Integer(4);
		const auto reserved = directory.Integer(4);
		const bool supportedVersion = version == 1 ||
			(version == 2 && (id == 1 || (id >= 3 && id <= 6))) || ((id == 1 || id == 3 || id == 5) && version == 3) ||
			(id == 1 && (version == 4 || version == 5 || version == 6)) || ((id == 3 || id == 5) && version == 4);
		if (id != expected || !supportedVersion || reserved != 0 || offset % 16 != 0 || offset < previousEnd
			|| offset > bytes.size() || size > bytes.size() - offset)
		{
			throw Error("Invalid version-2 chunk directory entry");
		}
		if (crc != Checksum(bytes.data() + offset, static_cast<std::size_t>(size)))
		{
			throw Error("Version-2 chunk checksum mismatch");
		}
		Reader chunk(bytes.data() + offset, size, limits, allocated);
		chunk.schemaVersion = static_cast<std::uint32_t>(version);
		Chunk(chunk, expected, asset);
		if (id == 5 && version < 3)
		{
			for (auto &texture : asset.textures)
				texture.alphaCoverage = detail::SourceTextureCoverage(texture.path, texture.opacityPath);
		}
		if (id == 1 && version >= 2)
		{
			chunk(asset.sourceMotionRanges);
		}
		if (id == 1 && version >= 3)
		{
			chunk(asset.authoredBounds);
		}
		if (id == 1 && version >= 4)
		{
			chunk(asset.hasAuthoredPivot, asset.authoredPivot);
		}
		if (id == 1 && version >= 5)
		{
			chunk(asset.skeletonReferences);
		}
		if (id == 1 && version >= 6)
		{
			chunk(asset.skeletonPath, joints);
		}
		if (chunk.Remaining() != 0)
		{
			throw Error("Unexpected trailing chunk data");
		}
		previousEnd = offset + size;
	}
	if (previousEnd != bytes.size())
	{
		throw Error("Unexpected trailing file data");
	}
	return decoded;
}

Asset detail::BinaryAsset::Resolve(const Limits &limits, const SkeletonResolver &resolveSkeleton)
{
	if (!asset.skeletonPath.empty())
	{
		detail::Require(asset.sourceMotionRanges.empty() && asset.skeletonReferences.empty(),
			"An externally bound SMD must not contain SMB-owned metadata");
		detail::Require(static_cast<bool>(resolveSkeleton), "This SMD requires its external SMB: " + asset.skeletonPath);
		BindSkeleton(asset, resolveSkeleton(asset.skeletonPath), joints, limits);
	}
	else
	{
		detail::Require(joints.empty(), "Skeleton bindings have no SMB path");
		Validate(asset, limits);
	}
	return std::move(asset);
}

Asset Decode(const std::vector<std::uint8_t> &bytes, const Limits &limits, const SkeletonResolver &resolveSkeleton)
{
	return detail::DecodeBinary(bytes, limits).Resolve(limits, resolveSkeleton);
}
}
