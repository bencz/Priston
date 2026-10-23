#include <smLib3d/Library.h>
#include "Schema.h"
#include "ImportSupport.h"

#include <zstd.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>
#include <memory>
#include <type_traits>
#include <unordered_map>

namespace smLib3d
{
namespace
{
constexpr char ModelSignature[] = "SMD Model data Ver 2.00";
constexpr char StageSignature[] = "SMD Stage data Ver 2.00";
constexpr std::uint64_t HeaderSize = 64;
constexpr std::uint64_t DirectoryEntrySize = 32;
constexpr std::uint32_t ChunkCount = 9;
// The only layout of each chunk (by ID) this codec reads and writes.
constexpr std::uint32_t ChunkVersions[ChunkCount] = {6, 1, 6, 4, 4, 4, 1, 2, 1};
// Lights version 1 predates the source radii suffix; it still decodes, with
// point lights. Materials version 3 predates the layers suffix; it still
// decodes, without layers.
constexpr std::uint32_t LightsChunk = 8, LightsRadiusVersion = 2;
constexpr std::uint32_t MaterialsChunk = 4, MaterialsLayersVersion = 4;
bool AcceptedChunkVersion(std::uint64_t id, std::uint64_t version)
{
	return version == ChunkVersions[id - 1] || (id == LightsChunk && version == 1) ||
		(id == MaterialsChunk && version == 3);
}
constexpr std::size_t MatrixExtraIndices[] = {3, 7, 11, 12, 13, 14, 15};

// CRC-32 (reflected 0xedb88320), eight bytes per step.
std::uint32_t Checksum(const std::uint8_t *data, std::size_t size)
{
	static const auto tables = []
	{
		std::array<std::array<std::uint32_t, 256>, 8> result = {};
		for (std::uint32_t i = 0; i < 256; ++i)
		{
			std::uint32_t crc = i;
			for (int bit = 0; bit < 8; ++bit)
			{
				crc = (crc >> 1) ^ ((crc & 1) != 0 ? 0xedb88320u : 0);
			}
			result[0][i] = crc;
		}
		for (std::uint32_t i = 0; i < 256; ++i)
			for (std::size_t slice = 1; slice < 8; ++slice)
				result[slice][i] = (result[slice - 1][i] >> 8) ^ result[0][result[slice - 1][i] & 255];
		return result;
	}();
	std::uint32_t crc = 0xffffffffu;
	std::size_t i = 0;
	for (; i + 8 <= size; i += 8)
	{
		const std::uint32_t low = crc ^ (data[i] | data[i + 1] << 8 | data[i + 2] << 16 | static_cast<std::uint32_t>(data[i + 3]) << 24);
		const std::uint32_t high = data[i + 4] | data[i + 5] << 8 | data[i + 6] << 16 | static_cast<std::uint32_t>(data[i + 7]) << 24;
		crc = tables[7][low & 255] ^ tables[6][(low >> 8) & 255] ^ tables[5][(low >> 16) & 255] ^ tables[4][low >> 24] ^
			tables[3][high & 255] ^ tables[2][(high >> 8) & 255] ^ tables[1][(high >> 16) & 255] ^ tables[0][high >> 24];
	}
	for (; i < size; ++i)
	{
		crc = (crc >> 8) ^ tables[0][(crc ^ data[i]) & 255];
	}
	return ~crc;
}

// Chunks of at least this size are stored zstd-compressed when that saves space.
constexpr std::size_t CompressionThreshold = 512;
constexpr int CompressionLevel = 9;
constexpr std::uint32_t ChunkCompressed = 1;

std::vector<std::uint8_t> Compress(const std::vector<std::uint8_t> &data)
{
	std::unique_ptr<ZSTD_CCtx, decltype(&ZSTD_freeCCtx)> context(ZSTD_createCCtx(), ZSTD_freeCCtx);
	if (!context || ZSTD_isError(ZSTD_CCtx_setParameter(context.get(), ZSTD_c_compressionLevel, CompressionLevel)) ||
		ZSTD_isError(ZSTD_CCtx_setParameter(context.get(), ZSTD_c_checksumFlag, 1)) ||
		ZSTD_isError(ZSTD_CCtx_setParameter(context.get(), ZSTD_c_contentSizeFlag, 1)))
	{
		throw Error("Cannot configure chunk compression");
	}
	std::vector<std::uint8_t> packed(ZSTD_compressBound(data.size()));
	const auto size = ZSTD_compress2(context.get(), packed.data(), packed.size(), data.data(), data.size());
	if (ZSTD_isError(size))
	{
		throw Error("Chunk compression failed");
	}
	packed.resize(size);
	return packed;
}

bool SameBits(double a, double b)
{
	return std::memcmp(&a, &b, sizeof(double)) == 0;
}

// Real-number streams take the narrowest encoding that reproduces every value
// bit for bit. Fixed-point source data (byte colors, Q8 positions, Q15 planes,
// 4800 Hz key times) and float32 data keep their own width; the rest binary64.
struct RealEncoding
{
	std::uint8_t id;
	std::uint8_t bytes;
	bool floating;
	bool isSigned;
	double divisor;
};
constexpr RealEncoding RealEncodings[] = {
	{1, 1, false, false, 255},
	{2, 2, false, true, 255},
	{3, 2, false, true, 256},
	{4, 2, false, true, 32768},
	{5, 4, true, true, 0},
	{6, 4, false, true, 256},
	{7, 4, false, true, 4800},
	{8, 8, true, true, 0},
};

bool HostLittleEndian() noexcept
{
	static const bool little = [] {
		const std::uint16_t probe = 1;
		std::uint8_t first = 0;
		std::memcpy(&first, &probe, 1);
		return first == 1;
	}();
	return little;
}

// A little-endian value of the file at p.
template<class T> T Little(const std::uint8_t *p) noexcept
{
	std::uint8_t bytes[sizeof(T)];
	std::memcpy(bytes, p, sizeof(T));
	if (!HostLittleEndian()) std::reverse(std::begin(bytes), std::end(bytes));
	T value;
	std::memcpy(&value, bytes, sizeof(T));
	return value;
}

double Decoded(const RealEncoding &encoding, std::int64_t integer)
{
	return static_cast<double>(integer) / encoding.divisor;
}

// single: the value is held in a float, so the decoded value only has to round
// back to that same float (a stage color c/255 kept as float still fits 2 bytes).
bool Represents(const RealEncoding &encoding, double value, std::int64_t &integer, bool single = false)
{
	if (encoding.floating)
	{
		return encoding.bytes == 8 || single || SameBits(static_cast<double>(static_cast<float>(value)), value);
	}
	const double scaled = std::nearbyint(value * encoding.divisor);
	const double bits = encoding.bytes * 8.0;
	const double low = encoding.isSigned ? -std::ldexp(1.0, static_cast<int>(bits) - 1) : 0;
	const double high = encoding.isSigned ? std::ldexp(1.0, static_cast<int>(bits) - 1) - 1 : std::ldexp(1.0, static_cast<int>(bits)) - 1;
	if (!(scaled >= low && scaled <= high))
	{
		return false;
	}
	integer = static_cast<std::int64_t>(scaled);
	if (single)
	{
		const float decoded = static_cast<float>(Decoded(encoding, integer)), held = static_cast<float>(value);
		return std::memcmp(&decoded, &held, sizeof(float)) == 0;
	}
	return SameBits(Decoded(encoding, integer), value);
}

void Put(std::vector<double> &out, const Vec2f &v) { out.insert(out.end(), {double(v.x), double(v.y)}); }
void Put(std::vector<double> &out, const Vec3f &v) { out.insert(out.end(), {double(v.x), double(v.y), double(v.z)}); }
void Put(std::vector<double> &out, const Vec4f &v) { out.insert(out.end(), {double(v.x), double(v.y), double(v.z), double(v.w)}); }
void Get(const double *in, Vec2f &v) { v = {in[0], in[1]}; }
void Get(const double *in, Vec3f &v) { v = {in[0], in[1], in[2]}; }
void Get(const double *in, Vec4f &v) { v = {in[0], in[1], in[2], in[3]}; }
template<class V> constexpr bool Single()
{
	return std::is_same_v<V, Vec2f> || std::is_same_v<V, Vec3f> || std::is_same_v<V, Vec4f>;
}
void Put(std::vector<double> &out, const Vec2 &v) { out.insert(out.end(), {v.x, v.y}); }
void Put(std::vector<double> &out, const Vec3 &v) { out.insert(out.end(), {v.x, v.y, v.z}); }
void Put(std::vector<double> &out, const Vec4 &v) { out.insert(out.end(), {v.x, v.y, v.z, v.w}); }
void Put(std::vector<double> &out, const Quaternion &v) { out.insert(out.end(), {v.x, v.y, v.z, v.w}); }
void Get(const double *in, Vec2 &v) { v = {in[0], in[1]}; }
void Get(const double *in, Vec3 &v) { v = {in[0], in[1], in[2]}; }
void Get(const double *in, Vec4 &v) { v = {in[0], in[1], in[2], in[3]}; }
void Get(const double *in, Quaternion &v) { v = {in[0], in[1], in[2], in[3]}; }
template<class V> constexpr std::size_t Components()
{
	return std::is_same_v<V, Vec2> || std::is_same_v<V, Vec2f> ? 2 : std::is_same_v<V, Vec3> || std::is_same_v<V, Vec3f> ? 3 : 4;
}

bool DefaultExtras(const Matrix &matrix)
{
	for (const auto index : MatrixExtraIndices)
		if (!SameBits(matrix.values[index], index == 15 ? 1.0 : 0.0)) return false;
	return true;
}

// Stage rendering normals follow their triangle's collision plane. Files keep
// the vertices without normals; each corner becomes the first vertex seen with
// its stored vertex and its plane's normal. Returns the corner vertices; bases
// and normals receive one entry per resulting vertex.
std::vector<Index> SplitByPlane(const std::vector<Index> &corners, const std::vector<Vec3f> &planes,
	std::vector<Index> &bases, std::vector<Vec3f> &normals)
{
	// Each stored vertex chains the vertices split from it; there are only a few.
	const auto stored = corners.empty() ? Index{0} : *std::max_element(corners.begin(), corners.end()) + 1;
	std::vector<Index> first(static_cast<std::size_t>(stored), NoIndex), next;
	std::vector<Index> result;
	result.reserve(corners.size());
	next.reserve(corners.size());
	Vec3 normal;
	for (std::size_t k = 0; k < corners.size(); ++k)
	{
		if (k % 3 == 0) normal = detail::StageShadingNormal(planes[k / 3]);
		const auto base = corners[k];
		auto vertex = first[base];
		while (vertex != NoIndex && !(SameBits(normals[vertex].x, normal.x) && SameBits(normals[vertex].y, normal.y) &&
			SameBits(normals[vertex].z, normal.z)))
			vertex = next[vertex];
		if (vertex == NoIndex)
		{
			vertex = bases.size();
			bases.push_back(base);
			normals.push_back(normal);
			next.push_back(first[base]);
			first[base] = vertex;
		}
		result.push_back(vertex);
	}
	return result;
}

struct MatrixBits
{
	std::array<std::uint64_t, 16> bits;
	bool operator==(const MatrixBits &other) const noexcept { return bits == other.bits; }
};

struct MatrixBitsHash
{
	std::size_t operator()(const MatrixBits &key) const noexcept
	{
		std::uint64_t hash = 14695981039346656037ull;
		for (const auto value : key.bits) hash = (hash ^ value) * 1099511628211ull;
		return static_cast<std::size_t>(hash);
	}
};

class Writer
{
public:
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
	void Reals(const std::vector<double> &values, bool single = false)
	{
		Integer(values.size(), 8);
		const RealEncoding *chosen = &RealEncodings[std::size(RealEncodings) - 1];
		for (const auto &encoding : RealEncodings)
		{
			std::int64_t unused = 0;
			if (std::all_of(values.begin(), values.end(), [&](double value) { return Represents(encoding, value, unused, single); }))
			{
				chosen = &encoding;
				break;
			}
		}
		Integer(chosen->id, 1);
		for (const auto value : values)
		{
			if (chosen->floating && chosen->bytes == 4)
			{
				const float single = static_cast<float>(value);
				std::uint32_t bits = 0;
				std::memcpy(&bits, &single, 4);
				Integer(bits, 4);
			}
			else if (chosen->floating)
			{
				std::uint64_t bits = 0;
				std::memcpy(&bits, &value, 8);
				Integer(bits, 8);
			}
			else
			{
				std::int64_t integer = 0;
				Represents(*chosen, value, integer, single);
				Integer(static_cast<std::uint64_t>(integer), chosen->bytes);
			}
		}
	}
	template<class V> void Vectors(const std::vector<V> &values)
	{
		std::vector<double> flat;
		flat.reserve(values.size() * Components<V>());
		for (const auto &value : values) Put(flat, value);
		Reals(flat, Single<V>());
	}
	void Indices(const std::vector<Index> &values)
	{
		Integer(values.size(), 8);
		const auto largest = values.empty() ? 0 : *std::max_element(values.begin(), values.end());
		const std::size_t width = largest <= 0xffu ? 1 : largest <= 0xffffu ? 2 : largest <= 0xffffffffu ? 4 : 8;
		Integer(width, 1);
		for (const auto value : values) Integer(value, width);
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
		Write(*value); // Ownership is not part of the disk schema.
	}
	// True when splitting the mesh's vertices without normals by plane gives
	// back exactly its vertices and corners.
	static bool Planar(const Mesh &mesh, std::vector<Index> &classes, std::vector<Index> &sources)
	{
		if (mesh.normals.empty() || mesh.collisionNormals.size() * 3 != mesh.indices.size() || mesh.indices.empty())
		{
			return false;
		}
		for (std::size_t k = 0; k < mesh.indices.size(); ++k)
		{
			const auto normal = detail::StageShadingNormal(mesh.collisionNormals[k / 3]);
			const auto &stored = mesh.normals[mesh.indices[k]];
			if (!SameBits(stored.x, normal.x) || !SameBits(stored.y, normal.y) || !SameBits(stored.z, normal.z)) return false;
		}
		detail::VertexClasses(mesh, false, classes, sources);
		std::vector<Index> corners, bases;
		std::vector<Vec3f> normals;
		corners.reserve(mesh.indices.size());
		for (const auto index : mesh.indices) corners.push_back(classes[index]);
		return SplitByPlane(corners, mesh.collisionNormals, bases, normals) == mesh.indices && bases.size() == mesh.positions.size();
	}
	void Write(const Mesh &mesh)
	{
		std::vector<Index> classes, sources;
		const bool planar = Planar(mesh, classes, sources);
		Mesh base;
		std::vector<Index> corners;
		if (planar)
		{
			base = detail::GatherVertices(mesh, sources);
			base.normals.clear();
			corners.reserve(mesh.indices.size());
			for (const auto index : mesh.indices) corners.push_back(classes[index]);
		}
		const auto &stored = planar ? base : mesh;
		(*this)(mesh.name, mesh.node, mesh.colorEffect, mesh.clipFlags, mesh.vertexLighting, planar);
		Vectors(stored.positions);
		Vectors(stored.normals);
		Vectors(stored.tangents);
		Vectors(stored.colors);
		Integer(stored.uvSets.size(), 8);
		for (const auto &uv : stored.uvSets) Vectors(uv);
		Vectors(stored.lightingVectors);
		Indices(planar ? corners : mesh.indices);
		// Primitives partition the corners in order: index counts and materials (0 for none).
		std::vector<Index> lengths, materials;
		for (const auto &primitive : mesh.primitives)
		{
			lengths.push_back(primitive.indexCount);
			materials.push_back(primitive.material == NoIndex ? 0 : primitive.material + 1);
		}
		Indices(lengths);
		Indices(materials);
		// Skin: influence count per vertex, then joints and weights in vertex order.
		std::vector<Index> counts, joints;
		std::vector<double> weights;
		counts.reserve(stored.skin.size());
		for (const auto &range : stored.skin)
		{
			counts.push_back(range.count);
			for (Index i = range.first; i < range.first + range.count; ++i)
			{
				joints.push_back(stored.influences[i].joint);
				weights.push_back(stored.influences[i].weight);
			}
		}
		Indices(counts);
		Indices(joints);
		Reals(weights);
		Vectors(mesh.collisionNormals);
	}
	template<class Key, class Tangents> void Keys(const std::vector<Key> &keys, const std::vector<Tangents> &tangents)
	{
		Integer(keys.size(), 8);
		std::vector<double> times, values, incoming, outgoing;
		times.reserve(keys.size());
		for (const auto &key : keys)
		{
			times.push_back(key.time);
			Put(values, key.value);
		}
		for (const auto &tangent : tangents)
		{
			Put(incoming, tangent.in);
			Put(outgoing, tangent.out);
		}
		Reals(times);
		Reals(values);
		Integer(tangents.empty() ? 0 : 1, 1);
		if (!tangents.empty())
		{
			Reals(incoming);
			Reals(outgoing);
		}
	}
	// Segment matrices are pooled: a matrix shared by neighbouring segments or
	// repeated along a motion is stored once. A source rotation stores its start
	// matrix and quaternion; any other segment its start and end matrices.
	void Segments(const std::vector<MatrixSegment> &segments)
	{
		Integer(segments.size(), 8);
		std::vector<double> starts, ends, deltas;
		std::vector<Index> modes, kinds, from, to;
		std::vector<Matrix> pool;
		std::unordered_map<MatrixBits, Index, MatrixBitsHash> pooled;
		const auto intern = [&](const Matrix &matrix) {
			MatrixBits key;
			std::memcpy(key.bits.data(), matrix.values.data(), sizeof(key.bits));
			const auto found = pooled.emplace(key, pool.size());
			if (found.second) pool.push_back(matrix);
			return found.first->second;
		};
		for (const auto &segment : segments)
		{
			starts.push_back(segment.start);
			ends.push_back(segment.end);
			modes.push_back(static_cast<Index>(segment.interpolation));
			from.push_back(intern(segment.From()));
			if (const auto delta = segment.SourceDelta())
			{
				kinds.push_back(1);
				Put(deltas, *delta);
			}
			else
			{
				kinds.push_back(0);
				to.push_back(intern(segment.To()));
			}
		}
		Reals(starts);
		Reals(ends);
		Indices(modes);
		Indices(kinds);
		Integer(pool.size(), 8);
		std::vector<double> linear, extras;
		bool extra = false;
		for (const auto &matrix : pool)
		{
			for (std::size_t column = 0; column < 3; ++column)
				for (std::size_t row = 0; row < 3; ++row) linear.push_back(matrix.values[column * 4 + row]);
			extra = extra || !DefaultExtras(matrix);
		}
		Reals(linear);
		Integer(extra ? 1 : 0, 1);
		if (extra)
		{
			for (const auto &matrix : pool)
				for (const auto index : MatrixExtraIndices) extras.push_back(matrix.values[index]);
			Reals(extras);
		}
		Indices(from);
		Indices(to);
		Reals(deltas);
	}
	void Write(const NodeTrack &track)
	{
		(*this)(track.node, track.start, track.end, track.rest, track.restRotation, track.affineRotation, track.quantizedScale,
			track.scaleBeforeRotation, track.endExclusive, track.constant, track.clampBeforeFirstKey,
			track.translationInterpolation, track.rotationInterpolation, track.scaleInterpolation);
		Keys(track.translations, track.translationTangents);
		Keys(track.rotations, track.rotationTangents);
		Keys(track.scales, track.scaleTangents);
		Segments(track.matrixRotations);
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
	std::vector<double> Reals()
	{
		const auto count = Integer(8);
		const auto id = Integer(1);
		const auto *encoding = std::find_if(std::begin(RealEncodings), std::end(RealEncodings),
			[&](const RealEncoding &candidate) { return candidate.id == id; });
		if (encoding == std::end(RealEncodings))
		{
			throw Error("Invalid version-2 number encoding");
		}
		if (count > Remaining() / encoding->bytes)
		{
			throw Error("Truncated version-2 field");
		}
		Allocate(count, sizeof(double), false);
		std::vector<double> values(static_cast<std::size_t>(count));
		const auto *p = data_ + position_;
		position_ += count * encoding->bytes;
		const auto n = values.size();
		const auto divisor = encoding->divisor;
		switch (encoding->id)
		{
		case 1:
			for (std::size_t i = 0; i < n; ++i) values[i] = static_cast<double>(p[i]) / divisor;
			break;
		case 2: case 3: case 4:
			for (std::size_t i = 0; i < n; ++i) values[i] = static_cast<double>(Little<std::int16_t>(p + 2 * i)) / divisor;
			break;
		case 6: case 7:
			for (std::size_t i = 0; i < n; ++i) values[i] = static_cast<double>(Little<std::int32_t>(p + 4 * i)) / divisor;
			break;
		case 5:
			for (std::size_t i = 0; i < n; ++i) values[i] = Little<float>(p + 4 * i);
			break;
		default:
			for (std::size_t i = 0; i < n; ++i) values[i] = Little<double>(p + 8 * i);
			break;
		}
		if (encoding->floating && !std::all_of(values.begin(), values.end(), [](double value) { return std::isfinite(value); }))
		{
			throw Error("Non-finite version-2 number");
		}
		return values;
	}
	template<class V> void Vectors(std::vector<V> &values)
	{
		const auto flat = Reals();
		if (flat.size() % Components<V>() != 0)
		{
			throw Error("Version-2 vector stream has a partial element");
		}
		Allocate(flat.size() / Components<V>(), sizeof(V), false);
		values.resize(flat.size() / Components<V>());
		for (std::size_t i = 0; i < values.size(); ++i) Get(flat.data() + i * Components<V>(), values[i]);
	}
	std::vector<Index> Indices()
	{
		const auto count = Integer(8);
		const auto width = Integer(1);
		if (width != 1 && width != 2 && width != 4 && width != 8)
		{
			throw Error("Invalid version-2 index width");
		}
		if (count > Remaining() / width)
		{
			throw Error("Truncated version-2 field");
		}
		Allocate(count, sizeof(Index), false);
		std::vector<Index> values(static_cast<std::size_t>(count));
		const auto *p = data_ + position_;
		position_ += count * width;
		const auto n = values.size();
		switch (width)
		{
		case 1: for (std::size_t i = 0; i < n; ++i) values[i] = p[i]; break;
		case 2: for (std::size_t i = 0; i < n; ++i) values[i] = Little<std::uint16_t>(p + 2 * i); break;
		case 4: for (std::size_t i = 0; i < n; ++i) values[i] = Little<std::uint32_t>(p + 4 * i); break;
		default: for (std::size_t i = 0; i < n; ++i) values[i] = Little<std::uint64_t>(p + 8 * i); break;
		}
		return values;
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
	template<class T> void Read(std::shared_ptr<const T> &value)
	{
		Allocate(1, sizeof(T));
		auto track = std::make_shared<T>();
		Read(*track);
		value = std::move(track);
	}
	void Read(Mesh &mesh)
	{
		bool planar = false;
		(*this)(mesh.name, mesh.node, mesh.colorEffect, mesh.clipFlags, mesh.vertexLighting, planar);
		Vectors(mesh.positions);
		Vectors(mesh.normals);
		Vectors(mesh.tangents);
		Vectors(mesh.colors);
		const auto sets = Integer(8);
		Allocate(sets, sizeof(std::vector<Vec2f>));
		mesh.uvSets.resize(static_cast<std::size_t>(sets));
		for (auto &uv : mesh.uvSets) Vectors(uv);
		Vectors(mesh.lightingVectors);
		mesh.indices = Indices();
		const auto lengths = Indices();
		const auto materials = Indices();
		if (lengths.size() != materials.size())
		{
			throw Error("Version-2 primitive streams differ in length");
		}
		Allocate(lengths.size(), sizeof(Primitive), false);
		Index firstIndex = 0;
		for (std::size_t i = 0; i < lengths.size(); ++i)
		{
			if (lengths[i] > mesh.indices.size() - firstIndex)
			{
				throw Error("Version-2 primitives exceed their triangle stream");
			}
			mesh.primitives.push_back({firstIndex, lengths[i], materials[i] == 0 ? NoIndex : materials[i] - 1});
			firstIndex += lengths[i];
		}
		const auto counts = Indices();
		const auto joints = Indices();
		const auto weights = Reals();
		if (joints.size() != weights.size())
		{
			throw Error("Version-2 skin joints and weights differ in length");
		}
		Allocate(counts.size(), sizeof(InfluenceRange), false);
		Allocate(joints.size(), sizeof(Influence), false);
		mesh.skin.reserve(counts.size());
		mesh.influences.reserve(joints.size());
		Index first = 0;
		for (const auto count : counts)
		{
			if (count > joints.size() - first)
			{
				throw Error("Version-2 skin influence counts exceed their joints");
			}
			mesh.skin.push_back({first, count});
			first += count;
		}
		if (first != joints.size())
		{
			throw Error("Version-2 skin influence counts differ from their joints");
		}
		for (std::size_t i = 0; i < joints.size(); ++i) mesh.influences.push_back({joints[i], weights[i]});
		Vectors(mesh.collisionNormals);
		if (planar)
		{
			const auto count = mesh.positions.size();
			const auto matches = [count](std::size_t size) { return size == 0 || size == count; };
			bool streams = matches(mesh.tangents.size()) && matches(mesh.colors.size()) && matches(mesh.lightingVectors.size()) &&
				matches(mesh.skin.size());
			for (const auto &uv : mesh.uvSets) streams = streams && uv.size() == count;
			if (!mesh.normals.empty() || mesh.collisionNormals.size() * 3 != mesh.indices.size() || !streams)
			{
				throw Error("Invalid version-2 plane-derived normals");
			}
			for (const auto index : mesh.indices)
			{
				if (index >= mesh.positions.size())
				{
					throw Error("Vertex index is out of range");
				}
			}
			std::vector<Index> bases;
			std::vector<Vec3f> normals;
			auto corners = SplitByPlane(mesh.indices, mesh.collisionNormals, bases, normals);
			Allocate(bases.size(), sizeof(Vec3f) * 2 + sizeof(Vec3) + sizeof(Vec4f) * 2 + sizeof(Vec2f) * mesh.uvSets.size(), false);
			auto split = detail::GatherVertices(mesh, bases);
			normals.shrink_to_fit();
			split.normals = std::move(normals);
			split.indices = std::move(corners);
			mesh = std::move(split);
		}
	}
	template<class Key, class Tangents> void Keys(std::vector<Key> &keys, std::vector<Tangents> &tangentKeys)
	{
		const auto count = Integer(8);
		constexpr auto width = Components<decltype(Key::value)>();
		const auto times = Reals();
		const auto values = Reals();
		const auto tangents = Integer(1);
		if (tangents > 1)
		{
			throw Error("Invalid version-2 boolean");
		}
		const auto incoming = tangents ? Reals() : std::vector<double>{};
		const auto outgoing = tangents ? Reals() : std::vector<double>{};
		if (times.size() != count || values.size() != count * width ||
			(tangents && (incoming.size() != count * width || outgoing.size() != count * width)))
		{
			throw Error("Version-2 animation key streams differ in length");
		}
		Allocate(count, sizeof(Key), false);
		keys.resize(static_cast<std::size_t>(count));
		for (std::size_t i = 0; i < keys.size(); ++i)
		{
			keys[i].time = times[i];
			Get(values.data() + i * width, keys[i].value);
		}
		if (tangents)
		{
			Allocate(count, sizeof(Tangents), false);
			tangentKeys.resize(static_cast<std::size_t>(count));
			for (std::size_t i = 0; i < tangentKeys.size(); ++i)
			{
				Get(incoming.data() + i * width, tangentKeys[i].in);
				Get(outgoing.data() + i * width, tangentKeys[i].out);
			}
		}
	}
	void Segments(std::vector<MatrixSegment> &segments)
	{
		const auto count = Integer(8);
		const auto starts = Reals();
		const auto ends = Reals();
		const auto modes = Indices();
		const auto kinds = Indices();
		const auto poolCount = Integer(8);
		const auto linear = Reals();
		const auto extra = Integer(1);
		if (extra > 1)
		{
			throw Error("Invalid version-2 boolean");
		}
		const auto extras = extra ? Reals() : std::vector<double>{};
		const auto from = Indices();
		const auto to = Indices();
		const auto deltas = Reals();
		const auto sources = static_cast<std::size_t>(std::count(kinds.begin(), kinds.end(), Index{1}));
		if (starts.size() != count || ends.size() != count || modes.size() != count || kinds.size() != count ||
			from.size() != count || to.size() != count - sources || deltas.size() != sources * 4 ||
			poolCount > linear.size() || linear.size() != poolCount * 9 || (extra && extras.size() != poolCount * 7))
		{
			throw Error("Version-2 rotation segment streams differ in length");
		}
		const auto pooled = [&](Index index) {
			Matrix matrix;
			auto &values = matrix.values;
			const auto i = static_cast<std::size_t>(index);
			for (std::size_t column = 0; column < 3; ++column)
				for (std::size_t row = 0; row < 3; ++row) values[column * 4 + row] = linear[i * 9 + column * 3 + row];
			for (std::size_t k = 0; k < std::size(MatrixExtraIndices); ++k)
				values[MatrixExtraIndices[k]] = extra ? extras[i * 7 + k] : (MatrixExtraIndices[k] == 15 ? 1.0 : 0.0);
			return matrix;
		};
		Allocate(count, sizeof(MatrixSegment), false);
		segments.reserve(static_cast<std::size_t>(count));
		std::size_t complete = 0, source = 0;
		for (std::size_t i = 0; i < count; ++i)
		{
			if (kinds[i] > 1 || from[i] >= poolCount || modes[i] > static_cast<Index>(Interpolation::CubicSpline) ||
				(kinds[i] == 0 && to[complete] >= poolCount))
			{
				throw Error("Invalid version-2 rotation segment");
			}
			const auto a = pooled(from[i]);
			const auto mode = static_cast<Interpolation>(modes[i]);
			if (kinds[i] == 1)
			{
				const auto *q = deltas.data() + 4 * source++;
				auto segment = MatrixSegment::SourceRotation(starts[i], ends[i], a, {q[0], q[1], q[2], q[3]}, mode);
				if (segment.ExtraStorageBytes()) Allocate(1, segment.ExtraStorageBytes(), false);
				segments.push_back(std::move(segment));
			}
			else
			{
				Allocate(1, MatrixSegment::CompleteStorageBytes, false);
				segments.emplace_back(starts[i], ends[i], a, pooled(to[complete++]), mode);
			}
		}
	}
	void Read(NodeTrack &track)
	{
		(*this)(track.node, track.start, track.end, track.rest, track.restRotation, track.affineRotation, track.quantizedScale,
			track.scaleBeforeRotation, track.endExclusive, track.constant, track.clampBeforeFirstKey,
			track.translationInterpolation, track.rotationInterpolation, track.scaleInterpolation);
		Keys(track.translations, track.translationTangents);
		Keys(track.rotations, track.rotationTangents);
		Keys(track.scales, track.scaleTangents);
		Segments(track.matrixRotations);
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

std::uint64_t Field(const std::vector<std::uint8_t> &bytes, std::uint64_t offset, std::size_t width)
{
	std::uint64_t result = 0;
	for (std::size_t i = 0; i < width; ++i) result |= static_cast<std::uint64_t>(bytes[offset + i]) << (8 * i);
	return result;
}
}

bool IsVersion2(const std::vector<std::uint8_t> &bytes) noexcept
{
	return bytes.size() >= 24 && (std::memcmp(bytes.data(), ModelSignature, sizeof(ModelSignature)) == 0
		|| std::memcmp(bytes.data(), StageSignature, sizeof(StageSignature)) == 0);
}

bool detail::HasCurrentLayout(const std::vector<std::uint8_t> &bytes) noexcept
{
	if (!IsVersion2(bytes) || bytes.size() < HeaderSize + ChunkCount * DirectoryEntrySize ||
		Field(bytes, 40, 8) != HeaderSize || Field(bytes, 48, 8) != ChunkCount)
	{
		return false;
	}
	for (std::uint32_t i = 0; i < ChunkCount; ++i)
	{
		const auto entry = HeaderSize + i * DirectoryEntrySize;
		if (Field(bytes, entry, 4) != i + 1 || !AcceptedChunkVersion(i + 1, Field(bytes, entry + 4, 4))) return false;
	}
	return true;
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
		Writer chunk(limits);
		if (id == 2 && asset.skeleton)
		{
			const auto count = asset.skeleton->Data().nodes.size();
			chunk.Integer(asset.nodes.size() - count, 8);
			for (std::size_t node = count; node < asset.nodes.size(); ++node) chunk(asset.nodes[node]);
		}
		else if (id == 6 && asset.skeleton) chunk(asset.localAnimations);
		else Chunk(chunk, id, asset);
		if (id == 1)
		{
			if (asset.skeleton) chunk.Integer(0, 8); // Source ranges belong to the SMB.
			else chunk(asset.sourceMotionRanges);
			chunk(asset.authoredBounds, asset.hasAuthoredPivot, asset.authoredPivot);
			chunk(asset.skeletonReferences);
			chunk(asset.skeletonPath);
			chunk.Integer(asset.skeleton ? asset.skeleton->Data().nodes.size() : 0, 8);
			if (asset.skeleton)
				for (const auto &node : asset.skeleton->Data().nodes) chunk(node.name);
		}
		if (id == LightsChunk)
		{
			std::vector<double> radii;
			for (const auto &light : asset.lights) radii.push_back(light.radius);
			chunk(radii);
		}
		if (id == MaterialsChunk)
		{
			std::vector<MaterialLayers> layers;
			for (const auto &material : asset.materials) layers.push_back(material.layers);
			chunk(layers);
		}
		auto stored = std::move(chunk.bytes);
		std::uint32_t flags = 0;
		if (stored.size() >= CompressionThreshold)
		{
			auto packed = Compress(stored);
			if (packed.size() < stored.size() - stored.size() / 16)
			{
				stored = std::move(packed);
				flags = ChunkCompressed;
			}
		}
		while (output.bytes.size() % 16 != 0)
		{
			output.Integer(0, 1);
		}
		const std::uint64_t start = output.bytes.size();
		detail::Require(stored.size() <= limits.fileBytes - start, "Encoded file exceeds size budget");
		output.bytes.insert(output.bytes.end(), stored.begin(), stored.end());
		directory.Integer(id, 4);
		directory.Integer(ChunkVersions[id - 1], 4);
		directory.Integer(start, 8);
		directory.Integer(stored.size(), 8);
		directory.Integer(Checksum(stored.data(), stored.size()), 4);
		directory.Integer(flags, 4);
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
	if (!HasCurrentLayout(bytes))
	{
		throw Error("SMD/SMB written by an earlier converter; convert its original SMD/SMB/ASE/GLB again");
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
		const auto flags = directory.Integer(4);
		if (id != expected || !AcceptedChunkVersion(expected, version) || (flags & ~std::uint64_t{ChunkCompressed}) != 0 ||
			offset % 16 != 0 || offset < previousEnd || offset > bytes.size() || size > bytes.size() - offset)
		{
			throw Error("Invalid version-2 chunk directory entry");
		}
		if (crc != Checksum(bytes.data() + offset, static_cast<std::size_t>(size)))
		{
			throw Error("Version-2 chunk checksum mismatch");
		}
		const std::uint8_t *data = bytes.data() + offset;
		std::uint64_t length = size;
		std::vector<std::uint8_t> unpacked;
		if (flags & ChunkCompressed)
		{
			const auto content = ZSTD_getFrameContentSize(data, static_cast<std::size_t>(size));
			if (content == ZSTD_CONTENTSIZE_ERROR || content == ZSTD_CONTENTSIZE_UNKNOWN ||
				ZSTD_findFrameCompressedSize(data, static_cast<std::size_t>(size)) != size)
			{
				throw Error("Invalid version-2 compressed chunk");
			}
			if (content > limits.allocationBytes || content > limits.fileBytes)
			{
				throw Error("Version-2 compressed chunk exceeds its budget");
			}
			unpacked.resize(static_cast<std::size_t>(content));
			const auto written = ZSTD_decompress(unpacked.data(), unpacked.size(), data, static_cast<std::size_t>(size));
			if (ZSTD_isError(written) || written != unpacked.size())
			{
				throw Error("Version-2 compressed chunk is corrupt");
			}
			data = unpacked.data();
			length = unpacked.size();
		}
		Reader chunk(data, length, limits, allocated);
		Chunk(chunk, expected, asset);
		if (id == 1)
		{
			chunk(asset.sourceMotionRanges, asset.authoredBounds, asset.hasAuthoredPivot, asset.authoredPivot);
			chunk(asset.skeletonReferences, asset.skeletonPath, joints);
		}
		if (id == LightsChunk && version >= LightsRadiusVersion)
		{
			std::vector<double> radii;
			chunk(radii);
			if (radii.size() != asset.lights.size())
			{
				throw Error("Version-2 light radii differ from the lights");
			}
			for (std::size_t i = 0; i < radii.size(); ++i)
			{
				if (!(radii[i] >= 0) || !std::isfinite(radii[i]))
				{
					throw Error("Version-2 light radius is invalid");
				}
				asset.lights[i].radius = radii[i];
			}
		}
		if (id == MaterialsChunk && version >= MaterialsLayersVersion)
		{
			std::vector<MaterialLayers> layers;
			chunk(layers);
			if (layers.size() != asset.materials.size())
			{
				throw Error("Version-2 material layers differ from the materials");
			}
			for (std::size_t i = 0; i < layers.size(); ++i)
			{
				asset.materials[i].layers = layers[i];
			}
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
		detail::MakeRigNodeNamesUnique(asset);
		Validate(asset, limits);
	}
	return std::move(asset);
}

Asset Decode(const std::vector<std::uint8_t> &bytes, const Limits &limits, const SkeletonResolver &resolveSkeleton)
{
	return detail::DecodeBinary(bytes, limits).Resolve(limits, resolveSkeleton);
}
}
