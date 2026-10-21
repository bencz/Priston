#include "ImportSupport.h"

#include <set>

namespace smLib3d
{
namespace
{
using namespace detail;
constexpr std::uint64_t FileHeaderSize = 556;
constexpr std::uint64_t ObjectHeaderSize = 2236;
constexpr std::uint64_t StageHeaderSize = 262260;
constexpr double TicksPerSecond = 4800;

class Cursor
{
public:
	explicit Cursor(Bytes source, std::uint64_t offset = 0) : source_(source), position_(offset)
	{
	}
	Bytes Take(std::uint64_t length)
	{
		const auto result = source_.Slice(position_, length);
		position_ += length;
		return result;
	}
	std::uint64_t Position() const
	{
		return position_;
	}
private:
	Bytes source_;
	std::uint64_t position_;
};

using TextureNames = std::pair<std::string, std::string>;

bool ReadTextureName(Bytes bytes, std::uint64_t &offset, std::string &name)
{
	const auto begin = offset;
	while (offset < bytes.Size() && offset - begin < 64 && bytes.U8(offset) != 0)
	{
		++offset;
	}
	if (offset == bytes.Size() || offset - begin >= 64)
	{
		return false;
	}
	name = bytes.String(begin, offset - begin + 1);
	++offset;
	return true;
}

// Single-pair layouts some tools wrote: zero padding between the two names
// (ZeroPT), or an opacity path identical to the base path without its last
// character and terminator (MPThell/RPThell). No match returns nothing.
std::optional<TextureNames> PaddedTextureNames(Bytes bytes)
{
	std::uint64_t offset = 0;
	TextureNames names;
	if (!ReadTextureName(bytes, offset, names.first) || names.first.empty())
	{
		return std::nullopt;
	}
	while (offset < bytes.Size() && bytes.U8(offset) == 0)
	{
		++offset;
	}
	if (offset == bytes.Size())
	{
		return names;
	}
	const auto begin = offset;
	if (ReadTextureName(bytes, offset, names.second))
	{
		for (; offset < bytes.Size(); ++offset)
		{
			if (bytes.U8(offset) != 0) return std::nullopt;
		}
		return names;
	}
	if (bytes.Size() - begin + 1 != names.first.size())
	{
		return std::nullopt;
	}
	for (std::uint64_t i = begin; i < bytes.Size(); ++i)
	{
		if (bytes.U8(i) != static_cast<unsigned char>(names.first[i - begin])) return std::nullopt;
	}
	names.second = names.first;
	return names;
}

std::vector<TextureNames> ReadTextureNames(Bytes bytes, std::uint64_t count)
{
	// An empty block names no texture (itda266-itda270 declare one); the
	// original reader drew such materials untextured.
	if (bytes.Size() == 0)
	{
		return std::vector<TextureNames>(static_cast<std::size_t>(count));
	}
	std::vector<TextureNames> result;
	result.reserve(static_cast<std::size_t>(count));
	std::uint64_t offset = 0;
	for (std::uint64_t i = 0; i < count; ++i)
	{
		TextureNames names;
		if (!ReadTextureName(bytes, offset, names.first) || !ReadTextureName(bytes, offset, names.second))
		{
			break;
		}
		result.push_back(std::move(names));
	}
	if (result.size() == count && offset == bytes.Size())
	{
		return result;
	}
	// Padding cannot be told from the next pair's empty opacity name when
	// several textures are present, so only a single pair may use those forms.
	if (count == 1)
	{
		if (auto names = PaddedTextureNames(bytes)) return {std::move(*names)};
	}
	// The original reader took the pairs in sequence and never looked past
	// them. Some exporters left stale bytes after the last name: the DA397 and
	// DA497 dragon armor bodies end "..._TGA1.tga\0_01.tga\0".
	// Every pair must name a texture: padding read as empty names is ambiguous.
	Require(result.size() == count && std::all_of(result.begin(), result.end(),
		[](const TextureNames &names) { return !names.first.empty(); }), "Invalid source texture name pairs");
	return result;
}

void ReadMaterials(Cursor &cursor, Asset &asset, std::uint64_t expected, ImportBudget &budget)
{
	if (expected == 0)
	{
		return;
	}
	const auto group = cursor.Take(88);
	const std::uint64_t count = group.U32(8);
	Require(count == expected, "Source material count differs from file header");
	budget.Claim(count, sizeof(Material) + 4096);
	asset.materials.reserve(static_cast<std::size_t>(count));
	for (std::uint64_t i = 0; i < count; ++i)
	{
		const auto record = cursor.Take(320);
		Material material;
		material.name = "material_" + std::to_string(i);
		material.model = MaterialModel::Priston;
		material.enabled = record.U32(0) != 0;
		if (!material.enabled)
		{
			asset.materials.push_back(std::move(material));
			continue;
		}
		material.opacityMap = record.U32(108) != 0;
		material.textureMode = record.U32(112);
		material.shading = record.U32(120);
		material.serial = record.U32(128);
		material.textureClip = record.U32(160);
		material.animationMask = record.U32(308);
		material.animationFrame = record.U32(316) == 0x100 ? NoIndex : record.U32(316);
		material.baseColor = {record.F32(132), record.F32(136), record.F32(140), 1 - record.F32(144)};
		const auto illumination = record.F32(148);
		material.emissive = {illumination, illumination, illumination};
		material.blend = static_cast<BlendMode>(record.U32(116));
		material.doubleSided = record.U32(124) != 0;
		material.renderFlags = record.U32(164);
		material.surfaceFlags = record.U32(168);
		material.displacementEffect = record.U32(172);
		const auto shift = record.U32(312);
		Require(shift < 32, "Invalid source texture animation shift");
		material.textureFrameSeconds = std::ldexp(0.001, static_cast<int>(shift));
		const auto textureCount = record.U32(4);
		const auto animationCount = record.U32(304);
		Require(textureCount <= 8 && animationCount <= 32, "Source texture count exceeds its record capacity");
		if (record.U32(0) != 0)
		{
			const auto nameSize = cursor.Take(4).U32(0);
			Require(nameSize <= 1024 * 1024, "Source texture name block exceeds limit");
			const auto names = ReadTextureNames(cursor.Take(nameSize), textureCount + animationCount);
			for (std::uint64_t texture = 0; texture < textureCount + animationCount; ++texture)
			{
				const auto &path = names[texture].first;
				auto opacity = names[texture].second;
				if (!opacity.empty() && opacity[0] == 1)
				{
					opacity.clear();
				}
				if (path.empty())
				{
					continue;
				}
				const Index index = AddTexture(asset, path, opacity);
				if (texture < textureCount)
				{
					TextureBinding binding;
					binding.texture = index;
					binding.uvSet = texture;
					binding.semantic = texture == 0 ? TextureSemantic::BaseColor : TextureSemantic::Layer;
					binding.blendOperation = record.U32(40 + texture * 4);
					binding.coordinateEffect = record.U32(72 + texture * 4);
					material.textures.push_back(binding);
				}
				else
				{
					material.animationTextures.push_back(index);
				}
			}
		}
		asset.materials.push_back(std::move(material));
	}
}

struct SourceObject
{
	Bytes header;
	Bytes vertices;
	Bytes faces;
	Bytes links;
	Bytes rotations;
	Bytes translations;
	Bytes scales;
	Bytes previousRotations;
	Bytes boneNames;
	Index node;
	std::string parent;
	Matrix bind;
};

std::vector<std::uint64_t> TextureLinks(const Bytes &links, std::uint32_t base, std::uint32_t pointer)
{
	std::vector<std::uint64_t> result;
	while (pointer != 0)
	{
		Require(pointer >= base && (pointer - base) % 32 == 0, "Source UV link is not a valid relative record address");
		const std::uint64_t offset = pointer - base;
		Require(offset < links.Size() && std::find(result.begin(), result.end(), offset) == result.end(), "Source UV link is out of bounds or cyclic");
		result.push_back(offset);
		pointer = links.U32(offset + 28);
	}
	return result;
}

std::size_t UvCount(const Asset &asset)
{
	std::size_t count = 1;
	for (const auto &material : asset.materials)
	{
		for (const auto &binding : material.textures)
		{
			count = std::max(count, static_cast<std::size_t>(binding.uvSet + 1));
		}
	}
	return count;
}

void AddObjectMesh(Asset &asset, const SourceObject &object, ImportBudget &budget)
{
	const auto vertexCount = object.header.U32(84);
	const auto faceCount = object.header.U32(88);
	if (faceCount == 0)
	{
		return;
	}
	const auto uvCount = UvCount(asset);
	budget.Claim(std::uint64_t(faceCount) * 3, 152 + uvCount * sizeof(Vec2));
	Mesh mesh;
	mesh.name = asset.nodes[object.node].name;
	mesh.node = object.node;
	mesh.colorEffect = object.header.U32(96);
	mesh.clipFlags = object.header.U32(100);
	mesh.uvSets.resize(uvCount);
	const bool skin = object.header.U32(16) != 0;
	const bool endpoints = (object.header.U32(0) & 0x80000000u) != 0;
	mesh.vertexLighting = endpoints ? VertexLighting::PristonEndpoint : VertexLighting::PristonVector;
	const auto nodes = NodeMap(asset);
	std::vector<Matrix> bindWorld(asset.nodes.size());
	for (const auto index : HierarchyOrder(asset))
	{
		const auto &node = asset.nodes[index];
		bindWorld[index] = node.parent == NoIndex ? node.local : Multiply(bindWorld[node.parent], node.local);
	}
	for (std::uint64_t face = 0; face < faceCount; ++face)
	{
		const auto record = object.faces.Slice(face * 36, 36);
		const Index material = asset.materials.empty() ? NoIndex : record.U16(6);
		Require(material == NoIndex || material < asset.materials.size(), "Source face material out of bounds");
		AppendPrimitive(mesh, material);
		const auto links = TextureLinks(object.links, object.header.U32(12), record.U32(32));
		Require(links.size() <= uvCount, "Source face has more UV layers than its materials declare");
		for (std::uint64_t corner = 0; corner < 3; ++corner)
		{
			const auto vertexIndex = record.U16(corner * 2);
			Require(vertexIndex < vertexCount, "Source face vertex out of bounds");
			const auto vertex = object.vertices.Slice(std::uint64_t(vertexIndex) * 24, 24);
			const Vec3 sourcePosition = {double(vertex.I32(0)), double(vertex.I32(4)), double(vertex.I32(8))};
			Vec3 position = SwapAxes(sourcePosition) * (1 / SourcePositionScale);
			Vec3 normal = {double(vertex.I32(12)), double(vertex.I32(16)), double(vertex.I32(20))};
			if (endpoints)
			{
				normal = normal - sourcePosition;
			}
			Vec3 lighting = SwapAxes(normal) * (1 / SourcePositionScale);
			normal = Normalize(SwapAxes(normal));
			if (skin)
			{
				const auto name = object.boneNames.String(std::uint64_t(vertexIndex) * 32, 32);
				const auto joint = nodes.find(Fold(name));
				Require(joint != nodes.end(), "Missing skeleton joint: " + name);
				asset.nodes[joint->second].joint = true;
				const auto &bind = bindWorld[joint->second];
				const auto inverse = Inverse(bind);
				Require(inverse.has_value(), "Singular source joint bind matrix");
				asset.nodes[joint->second].inverseBind = *inverse;
				position = TransformPoint(bind, position);
				if (endpoints) lighting = TransformVector(bind, lighting);
				normal = TransformNormal(*inverse, normal);
				mesh.skin.push_back({mesh.influences.size(), 1});
				mesh.influences.push_back({joint->second, 1});
			}
			mesh.indices.push_back(mesh.positions.size());
			mesh.positions.push_back(position);
			mesh.normals.push_back(normal);
			mesh.lightingVectors.push_back(lighting);
			for (std::size_t uv = 0; uv < uvCount; ++uv)
			{
				Vec2 coordinate;
				if (uv < links.size())
				{
					coordinate = {object.links.F32(links[uv] + corner * 4), object.links.F32(links[uv] + 12 + corner * 4)};
				}
				else if (uv == 0 && links.empty())
				{
					// Linked UVs supersede the inline cache. Old files may contain
					// uninitialized inline values, which must not be decoded when unused.
					// The original renderer read only linked UVs, so a non-finite
					// inline value (dailymodel.smd stores 0xffffffff) is no coordinate.
					const auto cached = [&](std::uint64_t offset) {
						const auto bits = record.U32(offset);
						float value = 0;
						std::memcpy(&value, &bits, 4);
						return std::isfinite(value) ? double(value) : 0.0;
					};
					coordinate = {cached(8 + corner * 8), cached(12 + corner * 8)};
				}
				mesh.uvSets[uv].push_back(coordinate);
			}
		}
	}
	asset.meshes.push_back(std::move(mesh));
}

Matrix SourceRelativeBind(const Bytes &bind, const Bytes &parent)
{
	Matrix result;
	constexpr std::size_t axes[] = {0, 2, 1, 3};
	for (std::size_t row = 0; row < 4; ++row)
	{
		for (std::size_t column = 0; column < 4; ++column)
		{
			std::int64_t sum = 0;
			for (std::size_t component = 0; component < 4; ++component)
			{
				// The source truncates each wrapped 32-bit product before adding.
				// Resolve this once on import; runtime matrices remain pointer-free doubles.
				const auto product = bind.U32(240 + (axes[column] * 4 + component) * 4)
					* parent.U32(304 + (component * 4 + axes[row]) * 4);
				const auto signedProduct = product < 0x80000000u ? std::int64_t(product) : std::int64_t(product) - 0x100000000ll;
				sum += static_cast<std::int64_t>(std::floor(static_cast<double>(signedProduct) / 256));
			}
			result(row, column) = static_cast<double>(sum) / 256;
		}
	}
	return result;
}

void ReadAnimation(AnimationClip &clip, const SourceObject &object, const Matrix &inactiveLocal, bool talk = false)
{
	const auto rotationCount = object.header.U32(684);
	const auto positionCount = object.header.U32(688);
	const auto scaleCount = object.header.U32(692);
	NodeTrack inactive;
	inactive.node = object.node;
	inactive.constant = true;
	inactive.affineRotation = true;
	inactive.restRotation = talk ? Matrix{} : inactiveLocal;
	inactive.rest.translation = talk ? Vec3{} : Vec3{inactiveLocal(0, 3), inactiveLocal(1, 3), inactiveLocal(2, 3)};
	inactive.restRotation(0, 3) = 0;
	inactive.restRotation(1, 3) = 0;
	inactive.restRotation(2, 3) = 0;
	clip.tracks.push_back(std::make_shared<const smLib3d::NodeTrack>(std::move(inactive)));
	if (std::uint64_t(rotationCount) + positionCount + scaleCount == 0)
	{
		return;
	}
	struct KeyRange
	{
		double start;
		double end;
		Index first;
		Index count;
	};
	const auto frameCount = object.header.U32(2232);
	Require(frameCount <= 32, "Source animation range count exceeds its record capacity");
	// Speech replaces the body's local transform, with identity outside a
	// declared active range. A source without a range table has no talk motion.
	// The ordinary source clip is retained for portrait anchors and merging.
	if (talk && frameCount == 0)
	{
		return;
	}
	if (frameCount == 0)
	{
		NodeTrack fallback;
		fallback.node = object.node;
		fallback.affineRotation = true;
		fallback.constant = true;
		fallback.rest.translation = SwapAxes({double(object.header.I32(656)), double(object.header.I32(660)), double(object.header.I32(664))}) * (1 / SourcePositionScale);
		fallback.restRotation = SourceMatrix(object.header, 432, true);
		clip.tracks.push_back(std::make_shared<const smLib3d::NodeTrack>(std::move(fallback)));
	}
	std::array<std::vector<KeyRange>, 3> ranges;
	const Index counts[] = {rotationCount, positionCount, scaleCount};
	const Index tableOffsets[] = {696, 1208, 1720};
	const Bytes streams[] = {object.rotations, object.translations, object.scales};
	const Index strides[] = {20, 16, 16};
	std::set<double> boundaries = {0};
	for (std::size_t channel = 0; channel < 3; ++channel)
	{
		if (counts[channel] == 0)
		{
			continue;
		}
		if (frameCount == 0)
		{
			const double end = streams[channel].I32((counts[channel] - 1) * strides[channel]) / TicksPerSecond;
			ranges[channel].push_back({0, end, 0, counts[channel]});
			boundaries.insert(end);
		}
		else
		{
			for (Index i = 0; i < frameCount; ++i)
			{
				const auto record = object.header.Slice(tableOffsets[channel] + i * 16, 16);
				if (record.U32(12) == 0)
				{
					continue;
				}
				KeyRange range{record.I32(0) / TicksPerSecond, record.I32(4) / TicksPerSecond, record.U32(8), record.U32(12)};
				Require(range.start >= 0 && range.end >= range.start && range.first <= counts[channel]
					&& range.count <= counts[channel] - range.first, "Invalid source animation key range");
				ranges[channel].push_back(range);
				boundaries.insert(range.start);
				boundaries.insert(range.end);
			}
		}
	}
	if (boundaries.size() < 2)
	{
		return;
	}
	clip.duration = std::max(clip.duration, *boundaries.rbegin());
	for (auto boundary = boundaries.begin(); std::next(boundary) != boundaries.end(); ++boundary)
	{
		const double start = *boundary;
		const double end = *std::next(boundary);
		std::array<const KeyRange *, 3> selected = {};
		for (std::size_t channel = 0; channel < 3; ++channel)
		{
			for (const auto &range : ranges[channel])
			{
				if (range.start <= start && range.end > start)
				{
					selected[channel] = &range;
					break;
				}
			}
		}
		// Preserve the original active-range rule, including its scale index > 0 test.
		if (frameCount != 0 && selected[0] == nullptr && selected[1] == nullptr && (selected[2] == nullptr || selected[2]->first == 0))
		{
			continue;
		}
		NodeTrack track;
		track.node = object.node;
		track.start = start;
		track.end = end;
		track.affineRotation = true;
		track.quantizedScale = true;
		track.scaleBeforeRotation = true;
		track.endExclusive = true;
		track.clampBeforeFirstKey = false;
		track.rest.translation = SwapAxes({double(object.header.I32(656)), double(object.header.I32(660)), double(object.header.I32(664))}) * (1 / SourcePositionScale);
		track.restRotation = SourceMatrix(object.header, 432, true);
		if (selected[0] != nullptr)
		{
			track.restRotation = Matrix{};
		}
		if (selected[1] != nullptr)
		{
			track.rest.translation = {};
		}
		for (std::size_t channel = 1; channel < 3; ++channel)
		{
			if (selected[channel] == nullptr)
			{
				continue;
			}
			const auto &range = *selected[channel];
			auto &keys = channel == 1 ? track.translations : track.scales;
			Index keyEnd = range.first + range.count;
			// Range counts locate the stream, but the original sampler also reads
			// its next key. Short channels can interpolate into the next source
			// before this motion's declared end. Keep that bracketing key bounded.
			while (keyEnd < counts[channel] && streams[channel].I32((keyEnd - 1) * strides[channel]) / TicksPerSecond < range.end)
				++keyEnd;
			for (Index key = range.first; key < keyEnd; ++key)
			{
				const auto record = streams[channel].Slice(key * 16, 16);
				const double time = record.I32(0) / TicksPerSecond;
				Vec3 value;
				if (channel == 1)
				{
					value = SwapAxes({record.F32(4), record.F32(8), record.F32(12)});
				}
				else
				{
					value = SwapAxes({double(record.I32(4)), double(record.I32(8)), double(record.I32(12))}) * (1 / 256.0);
				}
				if (!keys.empty() && keys.back().time == time)
				{
					keys.back().value = value;
				}
				else
				{
					keys.push_back({time, value});
				}
				clip.duration = std::max(clip.duration, time);
			}
		}
		if (selected[0] != nullptr)
		{
			const auto &range = *selected[0];
			Index keyEnd = range.first + range.count;
			while (keyEnd < rotationCount && object.rotations.I32((keyEnd - 1) * 20) / TicksPerSecond < range.end)
				++keyEnd;
			for (Index key = range.first; key + 1 < keyEnd; ++key)
			{
				const auto current = object.rotations.Slice(key * 20, 20);
				const auto next = object.rotations.Slice((key + 1) * 20, 20);
				const double start = current.I32(0) / TicksPerSecond;
				const double end = next.I32(0) / TicksPerSecond;
				if (end <= start)
				{
					continue;
				}
				const Matrix from = SourceMatrix(object.previousRotations, key * 64, false);
				const Quaternion delta{next.F32(4), next.F32(8), next.F32(12), next.F32(16)};
				track.matrixRotations.push_back(MatrixSegment::SourceRotation(start, end, from, delta, Interpolation::SineSquared));
				clip.duration = std::max(clip.duration, end);
			}
		}
		clip.tracks.push_back(std::make_shared<const smLib3d::NodeTrack>(std::move(track)));
	}
}

Asset ReadModel(Bytes source, const Asset *skeleton, ImportBudget &budget, const Limits &limits, ImportRole role)
{
	const auto header = source.Slice(0, FileHeaderSize);
	const auto count = header.U32(24);
	budget.Claim(count, sizeof(SourceObject) + sizeof(Node) + sizeof(Matrix));
	Asset asset;
	asset.sourceRole = static_cast<std::uint32_t>(role);
	asset.kind = role == ImportRole::Stage ? AssetKind::Stage : AssetKind::Model;
	const auto rangeCount = header.U32(40);
	Require(rangeCount <= 32, "Source animation range table exceeds file header");
	for (std::uint32_t range = 0; range < rangeCount; ++range)
	{
		asset.sourceMotionRanges.push_back({header.I32(44 + range * 16) / TicksPerSecond, header.I32(48 + range * 16) / TicksPerSecond});
	}
	if (skeleton != nullptr)
	{
		asset.nodes = skeleton->nodes;
		for (auto &node : asset.nodes)
		{
			node.joint = true;
		}
	}
	const auto table = source.Slice(FileHeaderSize, std::uint64_t(count) * 40);
	Cursor cursor(source, FileHeaderSize + table.Size());
	ReadMaterials(cursor, asset, header.U32(28), budget);
	std::vector<SourceObject> objects;
	objects.reserve(count);
	std::uint64_t previousEnd = cursor.Position();
	for (std::uint64_t i = 0; i < count; ++i)
	{
		const auto info = table.Slice(i * 40, 40);
		const auto size = info.U32(32);
		const auto offset = info.U32(36);
		Require(offset >= previousEnd && size >= ObjectHeaderSize, "Source object ranges overlap or are invalid");
		Cursor objectCursor(source.Slice(offset, size));
		const auto record = objectCursor.Take(ObjectHeaderSize);
		if (role == ImportRole::Model)
		{
			// FILE32 stores these before inverse-bind vertex rebasing. Rebuilding
			// them from skinned geometry changes the game's collision dimensions.
			const Vec3 radius = {record.I32(60) / 256.0, record.I32(52) / 256.0, record.I32(44) / 256.0};
			Require(radius.x >= 0 && radius.y >= 0 && radius.z >= 0, "Negative source model dimensions");
			asset.authoredBounds.Include(radius);
			asset.authoredBounds.Include(radius * -1);
		}
		const std::uint64_t vertexCount = record.U32(84);
		const std::uint64_t faceCount = record.U32(88);
		const std::uint64_t linkCount = record.U32(92);
		const std::uint64_t rotations = record.U32(684);
		const std::uint64_t positions = record.U32(688);
		const std::uint64_t scales = record.U32(692);
		budget.Claim(vertexCount + faceCount + linkCount, 16);
		budget.Claim(rotations + positions + scales, sizeof(MatrixSegment));
		Node node;
		node.name = record.String(172, 32);
		node.local = SourceMatrix(record, 240, true);
		if (i == 0 && role == ImportRole::Model)
		{
			asset.hasAuthoredPivot = true;
			asset.authoredPivot = {node.local(0, 3), node.local(1, 3), node.local(2, 3)};
		}
		node.joint = faceCount == 0 || role == ImportRole::Skeleton || role == ImportRole::Talk;
		const Index nodeIndex = asset.nodes.size();
		asset.nodes.push_back(node);
		SourceObject object{record, objectCursor.Take(vertexCount * 24), objectCursor.Take(faceCount * 36), objectCursor.Take(linkCount * 32),
			objectCursor.Take(rotations * 20), objectCursor.Take(positions * 16), objectCursor.Take(scales * 16), objectCursor.Take(rotations * 64),
			objectCursor.Take(record.U32(16) != 0 ? vertexCount * 32 : 0), nodeIndex, record.String(204, 32), node.local};
		if (role == ImportRole::Skeleton || role == ImportRole::Talk)
		{
			SkeletonReference reference;
			reference.parent = object.parent;
			reference.world = object.bind;
			reference.inverse = SourceMatrix(record, 304, true);
			reference.animation = SourceMatrix(record, 432, true);
			const auto position = SwapAxes({double(record.I32(656)), double(record.I32(660)), double(record.I32(664))}) * (1 / SourcePositionScale);
			reference.animation(0, 3) = position.x;
			reference.animation(1, 3) = position.y;
			reference.animation(2, 3) = position.z;
			reference.motionEnd = positions ? object.translations.I32((positions - 1) * 16) / TicksPerSecond :
				rotations ? object.rotations.I32((rotations - 1) * 20) / TicksPerSecond : 0;
			asset.skeletonReferences.push_back(std::move(reference));
		}
		objects.push_back(std::move(object));
		previousEnd = std::uint64_t(offset) + size;
	}
	std::unordered_map<std::string, const SourceObject *> parents;
	for (const auto &object : objects)
	{
		parents.emplace(Fold(asset.nodes[object.node].name), &object);
	}
	std::vector<Matrix> originalWorld(asset.nodes.size());
	AnimationClip talk;
	talk.name = "talk";
	if (skeleton != nullptr)
	{
		for (const auto node : HierarchyOrder(*skeleton, limits))
		{
			const auto parent = skeleton->nodes[node].parent;
			originalWorld[node] = parent == NoIndex ? skeleton->nodes[node].local : Multiply(originalWorld[parent], skeleton->nodes[node].local);
		}
	}
	for (const auto &object : objects)
	{
		originalWorld[object.node] = object.bind;
	}
	for (const auto &object : objects)
	{
		auto &node = asset.nodes[object.node];
		Matrix inactiveLocal = object.bind;
		if (!object.parent.empty())
		{
			const auto parent = parents.find(Fold(object.parent));
			// Partial skeleton exports intentionally omit some parents. The source
			// LinkObject leaves those nodes unattached; retain their world transform.
			if (parent != parents.end())
			{
				node.parent = parent->second->node;
				inactiveLocal = SourceRelativeBind(object.header, parent->second->header);
				const auto inverse = Inverse(originalWorld[node.parent]);
				// Zero-scale helper chains are present in shipped skeletons. Their
				// serialized relative transform remains defined by Tm * TmInvert,
				// even when the parent's bind matrix has no mathematical inverse.
				node.local = inverse ? Multiply(*inverse, object.bind) : inactiveLocal;
			}
		}
		const auto inverse = Inverse(object.bind);
		if (inverse)
		{
			node.inverseBind = *inverse;
		}
		if (asset.animations.empty())
		{
			asset.animations.push_back({"source", 0, {}, {}});
		}
		ReadAnimation(asset.animations.front(), object, inactiveLocal);
		if (role == ImportRole::Talk)
		{
			ReadAnimation(talk, object, inactiveLocal, true);
		}
	}
	if (role == ImportRole::Talk)
	{
		talk.duration = asset.animations.empty() ? 0 : asset.animations.front().duration;
		asset.animations.push_back(std::move(talk));
	}
	HierarchyOrder(asset, limits);
	for (const auto &object : objects)
	{
		if (role != ImportRole::Skeleton && role != ImportRole::Talk)
		{
			AddObjectMesh(asset, object, budget);
		}
	}
	if (role == ImportRole::Skeleton || role == ImportRole::Talk)
	{
		asset.materials.clear();
		asset.textures.clear();
	}
	return asset;
}

Asset ReadStage(Bytes source, ImportBudget &budget)
{
	const auto header = source.Slice(0, FileHeaderSize);
	Cursor cursor(source, FileHeaderSize);
	const auto stage = cursor.Take(StageHeaderSize);
	Asset asset;
	asset.kind = AssetKind::Stage;
	asset.sourceRole = static_cast<std::uint32_t>(ImportRole::Stage);
	asset.sourceContrast = stage.I32(262216);
	asset.sourceBrightness = stage.I32(262220);
	asset.sourceLightDirection = {double(stage.I32(262224)), double(stage.I32(262228)), double(stage.I32(262232))};
	ReadMaterials(cursor, asset, header.U32(28), budget);
	const std::uint64_t vertexCount = stage.U32(262196);
	const std::uint64_t faceCount = stage.U32(262200);
	const std::uint64_t linkCount = stage.U32(262204);
	const std::uint64_t lightCount = stage.U32(262208);
	const auto vertices = cursor.Take(vertexCount * 28);
	if (vertexCount)
	{
		double minimumY = vertices.I32(12) / SourcePositionScale;
		double maximumY = minimumY;
		for (std::uint64_t vertex = 1; vertex < vertexCount; ++vertex)
		{
			const double y = vertices.I32(vertex * 28 + 12) / SourcePositionScale;
			minimumY = std::min(minimumY, y);
			maximumY = std::max(maximumY, y);
		}
		// Minimap mapping uses the authored stage rectangle, including vertices
		// not referenced by a drawable face. It is not a render culling bound.
		asset.authoredBounds.empty = false;
		asset.authoredBounds.minimum = {stage.I32(262244) / SourcePositionScale, minimumY, stage.I32(262248) / SourcePositionScale};
		asset.authoredBounds.maximum = {stage.I32(262252) / SourcePositionScale, maximumY, stage.I32(262256) / SourcePositionScale};
	}
	const auto faces = cursor.Take(faceCount * 28);
	const auto links = cursor.Take(linkCount * 32);
	const auto lights = cursor.Take(lightCount * 28);
	const auto uvCount = UvCount(asset);
	budget.Claim(faceCount * 3, 136 + uvCount * sizeof(Vec2));
	budget.Claim(lightCount, sizeof(Light));
	Mesh mesh;
	mesh.name = "stage";
	mesh.uvSets.resize(uvCount);
	for (std::uint64_t face = 0; face < faceCount; ++face)
	{
		const auto record = faces.Slice(face * 28, 28);
		const Vec3 plane = {record.I16(20) / 32768.0, record.I16(22) / 32768.0, record.I16(24) / 32768.0};
		mesh.collisionNormals.push_back(plane);
		// The stage's collision planes point inward. Rendering uses outward normals
		// without changing those authored plane coefficients or face order.
		const Vec3 shading = StageShadingNormal(plane);
		const Index material = asset.materials.empty() ? NoIndex : record.U16(14);
		Require(material == NoIndex || material < asset.materials.size(), "Source stage material out of bounds");
		AppendPrimitive(mesh, material);
		const auto coordinates = TextureLinks(links, stage.U32(262176), record.U32(16));
		Require(coordinates.size() <= uvCount, "Source stage UV layers exceed material layers");
		for (std::uint64_t corner = 0; corner < 3; ++corner)
		{
			const auto index = record.U16(8 + corner * 2);
			Require(index < vertexCount, "Source stage vertex out of bounds");
			const auto vertex = vertices.Slice(std::uint64_t(index) * 28, 28);
			mesh.indices.push_back(mesh.positions.size());
			mesh.positions.push_back(Vec3{double(vertex.I32(8)), double(vertex.I32(12)), double(vertex.I32(16))} * (1 / SourcePositionScale));
			mesh.normals.push_back(shading);
			mesh.colors.push_back({vertex.I16(24) / 255.0, vertex.I16(22) / 255.0, vertex.I16(20) / 255.0, vertex.I16(26) / 255.0});
			for (std::size_t uv = 0; uv < uvCount; ++uv)
			{
				Vec2 coordinate;
				if (uv < coordinates.size())
				{
					coordinate = {links.F32(coordinates[uv] + corner * 4), links.F32(coordinates[uv] + 12 + corner * 4)};
				}
				mesh.uvSets[uv].push_back(coordinate);
			}
		}
	}
	asset.meshes.push_back(std::move(mesh));
	for (std::uint64_t i = 0; i < lightCount; ++i)
	{
		const auto light = lights.Slice(i * 28, 28);
		asset.lights.push_back({"light_" + std::to_string(i), Vec3{double(light.I32(4)), double(light.I32(8)), double(light.I32(12))} * (1 / SourcePositionScale),
			{light.I16(20) / 255.0, light.I16(22) / 255.0, light.I16(24) / 255.0}, light.I32(16) / (SourcePositionScale * SourcePositionScale), light.U32(0)});
	}
	return asset;
}
}

Asset ImportVersion1(const std::vector<std::uint8_t> &bytes, std::shared_ptr<const Model> skeleton, const Limits &limits, ImportRole role)
{
	detail::Require(bytes.size() >= FileHeaderSize && bytes.size() <= limits.fileBytes, "Source SMD/SMB exceeds size limit or is truncated");
	detail::Bytes source(bytes);
	detail::ImportBudget budget(limits);
	constexpr std::uint8_t protectedSignature[] = {0xa5, 0x82, 0xac, 0x58, 0x15, 0x98, 0x29, 0x8c, 0x85, 0x9f, 0x12, 0xc8,
		0x84, 0x1f, 0x74, 0x8c, 0x8f, 0x42, 0x8f, 0xa8, 0x1b, 0x84, 0xaa, 0x00};
	Asset asset;
	if (source.Starts("SMD Model data Ver 0.62") || source.Matches(protectedSignature, sizeof(protectedSignature)))
	{
		asset = ReadModel(source, skeleton ? &skeleton->Data() : nullptr, budget, limits, role);
	}
	else if (source.Starts("SMD Stage data Ver 0.72") || source.Starts("SMD Stage data Ver 0.73"))
	{
		asset = ReadStage(source, budget);
	}
	else
	{
		throw Error("Unsupported SMD/SMB source signature");
	}
	detail::PrepareForStorage(asset);
	if (skeleton)
	{
		detail::Require(role == ImportRole::Model && asset.kind == AssetKind::Model,
			"External skeletons are supported only for models");
		std::vector<std::string> joints;
		for (const auto &node : skeleton->Data().nodes) joints.push_back(node.name);
		asset.nodes.erase(asset.nodes.begin(), asset.nodes.begin() + joints.size());
		BindSkeleton(asset, std::move(skeleton), joints, limits);
	}
	else
	{
		detail::MakeRigNodeNamesUnique(asset);
		Validate(asset, limits);
	}
	return asset;
}
}
