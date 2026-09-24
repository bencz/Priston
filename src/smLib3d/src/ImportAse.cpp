#include "ImportSupport.h"

#include <charconv>
#include <map>
#include <iomanip>
#include <sstream>
#include <string_view>

namespace smLib3d
{
namespace
{
using namespace detail;

struct Entry
{
	std::string_view name;
	std::vector<std::string_view> arguments;
	std::vector<Entry> children;
};

class Parser
{
public:
	Parser(std::string_view text, const Limits &limits) : text_(text), limits_(limits), budget_(limits)
	{
		Next();
	}
	Entry Parse()
	{
		Entry root;
		root.children = Block(0, false);
		return root;
	}
private:
	void Next()
	{
		while (position_ < text_.size() && static_cast<unsigned char>(text_[position_]) <= 32)
		{
			++position_;
		}
		if (position_ == text_.size())
		{
			token_ = {};
			return;
		}
		const auto start = position_++;
		if (text_[start] == '{' || text_[start] == '}')
		{
			token_ = text_.substr(start, 1);
		}
		else if (text_[start] == '"')
		{
			while (position_ < text_.size() && text_[position_] != '"' &&
				text_[position_] != '\r' && text_[position_] != '\n')
			{
				++position_;
			}
			Require(position_ < text_.size(), "Unterminated ASE quoted string");
			// Priston's line-based GetString also terminates at CR/LF. Some
			// shipped exports omit a closing quote on a physique assignment;
			// consuming the next line changes both the joint name and its vertex.
			if (text_[position_] == '"') ++position_;
			token_ = text_.substr(start, position_ - start);
		}
		else
		{
			while (position_ < text_.size() && static_cast<unsigned char>(text_[position_]) > 32 && text_[position_] != '{' && text_[position_] != '}')
			{
				++position_;
			}
			token_ = text_.substr(start, position_ - start);
		}
		Require(token_.size() <= limits_.stringBytes, "ASE token exceeds string budget");
	}
	std::vector<Entry> Block(std::size_t depth, bool nested)
	{
		Require(depth <= std::min<std::uint64_t>(limits_.hierarchyDepth, 256), "ASE syntax nesting exceeds parser budget");
		std::vector<Entry> entries;
		while (!token_.empty() && token_ != "}")
		{
			Require(token_.front() == '*', "Expected an ASE property name");
			budget_.Claim(1, sizeof(Entry));
			Entry entry;
			entry.name = token_;
			Next();
			while (!token_.empty() && token_.front() != '*' && token_ != "{" && token_ != "}")
			{
				budget_.Claim(1, sizeof(std::string_view));
				entry.arguments.push_back(token_);
				Next();
			}
			if (token_ == "{")
			{
				Next();
				entry.children = Block(depth + 1, true);
			}
			entries.push_back(std::move(entry));
		}
		Require(!nested || token_ == "}", "Unclosed ASE block");
		Require(nested || token_.empty(), "Unexpected ASE closing brace");
		if (nested)
		{
			Next();
		}
		return entries;
	}
	std::string_view text_;
	std::string_view token_;
	std::size_t position_ = 0;
	const Limits &limits_;
	ImportBudget budget_;
};

const Entry *Find(const Entry &entry, std::string_view name)
{
	const auto found = std::find_if(entry.children.begin(), entry.children.end(), [name](const Entry &child)
	{
		return child.name == name;
	});
	return found == entry.children.end() ? nullptr : &*found;
}

std::string Text(std::string_view value)
{
	if (!value.empty() && value.front() == '"')
	{
		value.remove_prefix(1);
		if (!value.empty() && value.back() == '"') value.remove_suffix(1);
	}
	return std::string(value);
}

double Number(std::string_view text)
{
	double value = 0;
	if (!text.empty() && text.back() == ':')
	{
		text.remove_suffix(1);
	}
	const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
	Require(result.ec == std::errc{} && result.ptr == text.data() + text.size() && std::isfinite(value), "Invalid ASE number: " + std::string(text));
	return value;
}

double Argument(const Entry &entry, std::size_t index)
{
	Require(index < entry.arguments.size(), "Missing ASE argument for " + std::string(entry.name));
	return Number(entry.arguments[index]);
}

Index Integer(const Entry &entry, std::size_t index)
{
	const double value = Argument(entry, index);
	Require(value >= 0 && value < 9007199254740992.0 && value == std::floor(value), "Invalid ASE index");
	return static_cast<Index>(value);
}

double Value(const Entry &entry, std::string_view name, double fallback)
{
	const auto child = Find(entry, name);
	return child == nullptr || child->arguments.empty() ? fallback : Argument(*child, 0);
}

std::string String(const Entry &entry, std::string_view name, std::string fallback = {})
{
	const auto child = Find(entry, name);
	return child == nullptr || child->arguments.empty() ? fallback : Text(child->arguments[0]);
}

Vec3 Vector(const Entry &entry, std::size_t offset = 0)
{
	return {Argument(entry, offset), Argument(entry, offset + 1), Argument(entry, offset + 2)};
}

template<class Function> void Visit(const Entry &entry, const Function &function)
{
	function(entry);
	for (const auto &child : entry.children)
	{
		Visit(child, function);
	}
}

struct UvTransform
{
	Vec2 offset;
	Vec2 scale = {1, 1};
	double angle = 0;
	Index channel = 1;
};

struct ImportedMaterial
{
	Index index = NoIndex;
	std::vector<UvTransform> transforms;
};

struct MaterialGroup : std::map<Index, ImportedMaterial>
{
	bool multi = true;
};

using MaterialGroups = std::map<Index, MaterialGroup>;

void ApplyScript(Material &material, const std::string &script)
{
	const auto name = Fold(script);
	const std::pair<const char *, std::uint32_t> tags[] = {
		{"wind:", 1}, {"wind_z1:", 0x20}, {"wind_z2:", 0x40}, {"wind_x1:", 0x80}, {"wind_x2:", 0x100},
		{"water:", 0x200}, {"wall:", 0x400}, {"pass:", 0x800}, {"notpass:", 0x1000}, {"render_latter:", 0x2000},
		{"blink_color:", 0x4000}, {"ice:", 0x8000}, {"orgwater:", 0x10000}};
	for (const auto &tag : tags)
	{
		// A tag starts at a word boundary: "notpass:" must not also match "pass:".
		const auto position = name.find(tag.first);
		if (position != std::string::npos && (position == 0 || name[position - 1] == ' ' || name[position - 1] == ';' || name[position - 1] == ':'))
		{
			material.renderFlags |= tag.second;
		}
	}
	material.surfaceFlags = material.baseColor.w == 1 ? 1 : 0;
	for (const std::uint32_t flag : {1u, 0x80u, 0x100u, 0x20u, 0x40u, 0x200u})
	{
		if ((material.renderFlags & flag) != 0)
		{
			material.displacementEffect = flag == 1 ? 0x20 : flag;
			material.surfaceFlags = 0;
		}
	}
	if ((material.renderFlags & 0x1000) != 0)
	{
		material.surfaceFlags = 1;
	}
	else if ((material.renderFlags & 0x800) != 0)
	{
		material.surfaceFlags = 0;
	}
	material.surfaceFlags |= material.renderFlags & (0x2000 | 0x8000);
	if ((material.renderFlags & 0x10000) != 0)
	{
		material.surfaceFlags = 0x10000;
	}
	if ((material.renderFlags & 0x4000) != 0 && material.displacementEffect == 0)
	{
		material.displacementEffect = 9;
		for (std::uint32_t i = 1; i <= 8; ++i)
		{
			if (name.find("blink_time" + std::to_string(i) + ':') != std::string::npos)
			{
				material.displacementEffect = i + 8;
				break;
			}
		}
	}
	const std::pair<const char *, BlendMode> blends[] = {{"blend_alpha:", BlendMode::Alpha}, {"blend_color:", BlendMode::Color},
		{"blend_shadow:", BlendMode::Shadow}, {"blend_lamp:", BlendMode::Lamp}, {"blend_addcolor:", BlendMode::Add}, {"blend_invshadow:", BlendMode::InverseShadow}};
	for (const auto &blend : blends)
	{
		if (name.find(blend.first) != std::string::npos)
		{
			material.blend = blend.second;
		}
	}
}

void ApplyMapScript(TextureBinding &binding, const std::string &script)
{
	const auto name = Fold(script);
	const char *blendTags[] = {"bs_modulate:", "bs_modulate2x:", "bs_modulate4x:", "bs_add:", "bs_addsigned:", "bs_addsigned2x:", "bs_subtract:"};
	binding.blendOperation = 0;
	for (std::uint32_t i = 0; i < std::size(blendTags); ++i)
	{
		if (name.find(blendTags[i]) != std::string::npos)
		{
			binding.blendOperation = i + 4;
			break;
		}
	}
	const char *formTags[] = {"fs_none:", "fs_formx:", "fs_formy:", "fs_formz:", "fs_scroll:", "fs_reflex:",
		"fs_scroll2:", "fs_scroll3:", "fs_scroll4:", "fs_scroll5:", "fs_scroll6:", "fs_scroll7:", "fs_scroll8:", "fs_scroll9:", "fs_scroll10:",
		"fs_scrollslow1:", "fs_scrollslow2:", "fs_scrollslow3:", "fs_scrollslow4:"};
	for (std::uint32_t i = 0; i < std::size(formTags); ++i)
	{
		if (name.find(formTags[i]) != std::string::npos)
		{
			binding.coordinateEffect = i;
			break;
		}
	}
}

std::string AnimationTextureName(const std::string &pattern, unsigned frame)
{
	const auto marker = pattern.find('%');
	Require(marker != std::string::npos, "ASE animation texture template is missing an integer placeholder");
	std::size_t end = marker + 1;
	char padding = ' ';
	if (end < pattern.size() && pattern[end] == '0')
	{
		padding = '0';
		++end;
	}
	unsigned width = 0;
	while (end < pattern.size() && pattern[end] >= '0' && pattern[end] <= '9')
	{
		width = width * 10 + static_cast<unsigned>(pattern[end++] - '0');
		Require(width <= 32, "ASE animation texture padding exceeds limit");
	}
	Require(end < pattern.size() && (pattern[end] == 'd' || pattern[end] == 'u') && pattern.find('%', end) == std::string::npos,
		"ASE animation textures only support one %d or %u placeholder with optional padding");
	std::ostringstream result;
	result << pattern.substr(0, marker) << std::setw(static_cast<int>(width)) << std::setfill(padding) << frame << pattern.substr(end + 1);
	return result.str();
}

void ReadTextureAnimation(Material &material, Asset &asset)
{
	const auto script = Fold(material.name);
	for (unsigned count : {2u, 4u, 8u, 16u})
	{
		const std::string tag = "anim" + std::to_string(count) + ':';
		const auto position = script.find(tag);
		if (position == std::string::npos)
		{
			continue;
		}
		Require(!material.textures.empty(), "ASE texture animation requires a source texture directory");
		const auto start = position + tag.size();
		const auto separator = material.name.find(':', start);
		auto pattern = material.name.substr(start, separator - start);
		unsigned shift = 6;
		if (separator != std::string::npos)
		{
			const auto speedEnd = material.name.find_first_of(" ;", separator + 1);
			const double value = Number(std::string_view(material.name).substr(separator + 1, speedEnd - separator - 1));
			Require(value >= 0 && value <= 30 && value == std::floor(value), "Invalid ASE texture animation speed");
			if (value != 0)
			{
				shift = static_cast<unsigned>(value);
			}
		}
		const auto &source = asset.textures[material.textures.front().texture].path;
		const auto directory = std::filesystem::u8path(source).parent_path();
		material.animationTextures.clear();
		for (unsigned frame = 0; frame < count; ++frame)
		{
			const auto name = (directory / std::filesystem::u8path(AnimationTextureName(pattern, frame))).generic_u8string();
			material.animationTextures.push_back(AddTexture(asset, name));
		}
		material.animationMask = count - 1;
		material.animationFrame = NoIndex;
		material.textureFrameSeconds = std::ldexp(0.001, static_cast<int>(shift));
		material.textureMode = 1;
		material.opacityMap = false;
		// ChangeMaterialToAnimation clears the source render flags after deriving
		// the surface/displacement settings. Preserve that ordering explicitly.
		material.renderFlags = 0;
		break;
	}
}

ImportedMaterial ReadMaterial(const Entry &entry, Asset &asset)
{
	ImportedMaterial imported;
	imported.index = asset.materials.size();
	Material material;
	material.name = String(entry, "*MATERIAL_NAME", "material_" + std::to_string(imported.index));
	material.model = MaterialModel::Priston;
	material.blend = BlendMode::Alpha;
	if (const auto diffuse = Find(entry, "*MATERIAL_DIFFUSE"))
	{
		const auto color = Vector(*diffuse);
		material.baseColor = {color.x, color.y, color.z, 1};
	}
	material.baseColor.w = 1 - Value(entry, "*MATERIAL_TRANSPARENCY", 0);
	const double illumination = Value(entry, "*MATERIAL_SELFILLUM", 0);
	material.emissive = {illumination, illumination, illumination};
	material.doubleSided = Find(entry, "*MATERIAL_TWOSIDED") != nullptr;
	material.shading = 0;
	ApplyScript(material, material.name);
	std::string opacity;
	if (const auto map = Find(entry, "*MAP_OPACITY"))
	{
		opacity = String(*map, "*BITMAP");
	}
	std::vector<std::pair<const Entry *, std::string_view>> maps;
	for (const auto &map : entry.children)
	{
		if (map.name.substr(0, 5) != "*MAP_" || map.name == "*MAP_OPACITY")
		{
			continue;
		}
		// The source parser collects bitmap layers in traversal order, including
		// bitmaps inside Mix/Composite maps. Preserve their individual UV transforms.
		Visit(map, [&](const Entry &layer)
		{
			if (Find(layer, "*BITMAP") != nullptr)
			{
				maps.push_back({&layer, map.name});
			}
		});
	}
	for (const auto &layer : maps)
	{
		const auto &map = *layer.first;
		const auto semantic = layer.second;
		const auto path = String(map, "*BITMAP");
		if (path.empty())
		{
			continue;
		}
		TextureBinding binding;
		ApplyMapScript(binding, String(map, "*MAP_NAME"));
		binding.semantic = material.textures.empty() ? TextureSemantic::BaseColor : TextureSemantic::Layer;
		ColorSpace color = ColorSpace::Srgb;
		const auto stem = Fold(std::filesystem::u8path(path).stem().u8string());
		const auto suffix = stem.size() >= 2 ? stem.substr(stem.size() - 2) : std::string{};
		if (semantic == "*MAP_ROUGHNESS" || suffix == "_r")
		{
			binding.semantic = TextureSemantic::Roughness;
			color = ColorSpace::Linear;
		}
		else if (semantic == "*MAP_DISPLACEMENT" || suffix == "_h")
		{
			binding.semantic = TextureSemantic::Height;
			color = ColorSpace::Linear;
		}
		else if (semantic == "*MAP_NORMAL")
		{
			binding.semantic = TextureSemantic::Normal;
			color = ColorSpace::Linear;
		}
		else if (semantic == "*MAP_BUMP")
		{
			binding.semantic = TextureSemantic::Height;
			color = ColorSpace::Linear;
		}
		else if (semantic == "*MAP_AMBIENT")
		{
			binding.semantic = TextureSemantic::Occlusion;
			color = ColorSpace::Linear;
		}
		else if (semantic == "*MAP_METALLIC")
		{
			binding.semantic = TextureSemantic::Metallic;
			color = ColorSpace::Linear;
		}
		else if (semantic == "*MAP_SELFILLUM")
		{
			binding.semantic = TextureSemantic::Emissive;
		}
		binding.texture = AddTexture(asset, path, binding.semantic == TextureSemantic::BaseColor ? opacity : std::string{}, color);
		binding.uvSet = imported.transforms.size();
		UvTransform transform;
		transform.offset = {Value(map, "*UVW_U_OFFSET", 0), Value(map, "*UVW_V_OFFSET", 0)};
		transform.scale = {Value(map, "*UVW_U_TILING", 1), Value(map, "*UVW_V_TILING", 1)};
		transform.angle = Value(map, "*UVW_ANGLE", 0);
		const double channel = Value(map, "*MAP_CHANNEL", 1);
		Require(channel >= 1 && channel <= 65536 && channel == std::floor(channel), "Invalid ASE UV channel");
		transform.channel = static_cast<Index>(channel);
		material.textures.push_back(binding);
		imported.transforms.push_back(transform);
	}
	material.opacityMap = !opacity.empty();
	ReadTextureAnimation(material, asset);
	asset.materials.push_back(std::move(material));
	return imported;
}

MaterialGroups ReadMaterials(const Entry &root, Asset &asset)
{
	MaterialGroups groups;
	if (const auto list = Find(root, "*MATERIAL_LIST"))
	{
		for (const auto &material : list->children)
		{
			if (material.name != "*MATERIAL")
			{
				continue;
			}
			auto &group = groups[Integer(material, 0)];
			if (String(material, "*MATERIAL_NAME").find("*LM_") != std::string::npos)
			{
				const Entry *base = nullptr;
				const Entry *lightmap = nullptr;
				for (const auto &sub : material.children)
				{
					if (sub.name == "*SUBMATERIAL" && Integer(sub, 0) == 0)
					{
						base = &sub;
					}
					else if (sub.name == "*SUBMATERIAL" && Integer(sub, 0) == 1)
					{
						lightmap = &sub;
					}
				}
				Require(base != nullptr && lightmap != nullptr, "ASE lightmap material requires base and lightmap submaterials");
				const auto lm = ReadMaterial(*lightmap, asset);
				Require(asset.materials[lm.index].textures.size() == 1, "ASE compound lightmap must provide one texture");
				for (const auto &sub : base->children)
				{
					if (sub.name != "*SUBMATERIAL")
					{
						continue;
					}
					auto imported = ReadMaterial(sub, asset);
					auto binding = asset.materials[lm.index].textures.front();
					binding.semantic = TextureSemantic::Lightmap;
					binding.uvSet = imported.transforms.size();
					asset.materials[imported.index].textures.push_back(binding);
					auto transform = lm.transforms.front();
					transform.channel = 2;
					imported.transforms.push_back(transform);
					group.emplace(Integer(sub, 0), std::move(imported));
				}
				Require(!group.empty(), "ASE lightmap base requires its indexed submaterials");
				continue;
			}
			for (const auto &sub : material.children)
			{
				if (sub.name == "*SUBMATERIAL")
				{
					group.emplace(Integer(sub, 0), ReadMaterial(sub, asset));
				}
			}
			if (group.empty())
			{
				group.multi = false;
				group.emplace(0, ReadMaterial(material, asset));
			}
		}
	}
	return groups;
}


Matrix NodeMatrix(const Entry &object)
{
	Matrix result;
	if (const auto tm = Find(object, "*NODE_TM"))
	{
		constexpr std::size_t axes[] = {0, 2, 1, 3};
		for (std::size_t row = 0; row < 4; ++row)
		{
			if (const auto record = Find(*tm, "*TM_ROW" + std::to_string(row)))
			{
				const Vec3 value = Vector(*record);
				const double components[] = {value.x, value.y, value.z};
				for (std::size_t column = 0; column < 3; ++column)
				{
					result(axes[column], axes[row]) = components[column];
				}
			}
		}
	}
	return result;
}


struct Face
{
	std::array<Index, 3> vertices = {};
	Index material = 0;
};

std::vector<Vec3> IndexedVectors(const Entry *list, std::string_view tag, Index count)
{
	std::vector<Vec3> values(static_cast<std::size_t>(count));
	std::vector<bool> assigned(static_cast<std::size_t>(count));
	if (list != nullptr)
	{
		for (const auto &entry : list->children)
		{
			if (entry.name != tag)
			{
				continue;
			}
			const auto index = Integer(entry, 0);
			Require(index < count && !assigned[index], "Duplicate or invalid ASE vector index");
			values[index] = Vector(entry, 1);
			assigned[index] = true;
		}
	}
	Require(std::all_of(assigned.begin(), assigned.end(), [](bool value)
	{
		return value;
	}), "Incomplete ASE vector stream");
	return values;
}

struct UvChannel
{
	std::vector<Vec3> vertices;
	std::vector<std::array<Index, 3>> faces;
};

UvChannel ReadUv(const Entry &entry, Index faceCount, ImportBudget &budget)
{
	UvChannel channel;
	const auto countEntry = Find(entry, "*MESH_NUMTVERTEX");
	if (countEntry == nullptr)
	{
		return channel;
	}
	const auto count = Integer(*countEntry, 0);
	if (count == 0)
	{
		return channel;
	}
	budget.Claim(count, sizeof(Vec3));
	budget.Claim(faceCount, sizeof(std::array<Index, 3>));
	channel.vertices = IndexedVectors(Find(entry, "*MESH_TVERTLIST"), "*MESH_TVERT", count);
	channel.faces.resize(static_cast<std::size_t>(faceCount));
	// Edited Priston exports can retain more UV faces than geometry, or declare
	// fewer UV faces. The old reader zero-initialized the geometry-sized mapping
	// (unmapped corners select TVERT 0), but wrote excess UV records past it.
	// Validate the complete declared stream independently and copy its overlap.
	const auto faceCountEntry = Find(entry, "*MESH_NUMTVFACES");
	const auto uvFaceCount = faceCountEntry ? Integer(*faceCountEntry, 0) : faceCount;
	budget.Claim(uvFaceCount, sizeof(bool));
	std::vector<bool> assigned(static_cast<std::size_t>(uvFaceCount));
	if (const auto list = Find(entry, "*MESH_TFACELIST"))
	{
		for (const auto &face : list->children)
		{
			if (face.name != "*MESH_TFACE")
			{
				continue;
			}
			const auto index = Integer(face, 0);
			Require(index < uvFaceCount && !assigned[index], "Invalid ASE UV face index");
			for (std::size_t corner = 0; corner < 3; ++corner)
			{
				const auto vertex = Integer(face, corner + 1);
				Require(vertex < count, "ASE UV vertex index out of range");
				if (index < faceCount) channel.faces[index][corner] = vertex;
			}
			assigned[index] = true;
		}
	}
	Require(std::all_of(assigned.begin(), assigned.end(), [](bool value)
	{
		return value;
	}), "Incomplete ASE UV face stream");
	return channel;
}

Vec2 ApplyUv(Vec3 coordinate, const UvTransform &transform, AssetKind kind)
{
	double u = coordinate.x - 0.5;
	double v = coordinate.y;
	if (kind == AssetKind::Stage)
	{
		v = -v;
	}
	v -= 0.5;
	// Preserve the source UV rotation's 4096-angle table quantization.
	const auto angle = static_cast<std::int64_t>(transform.angle * (4096 / (2 * Pi)));
	const double radians = AngleRadians(static_cast<std::uint32_t>(angle));
	const double cosine = std::trunc(std::cos(radians) * 65536) / 65536;
	const double sine = std::trunc(std::sin(radians) * 65536) / 65536;
	const double rotatedU = u * cosine + v * sine;
	const double rotatedV = v * cosine - u * sine;
	u = (rotatedU - transform.offset.x) * transform.scale.x + 0.5;
	v = (rotatedV - transform.offset.y) * transform.scale.y + 0.5;
	return {u, kind == AssetKind::Model ? 1 - v : v};
}


Vec3 SourceFaceNormal(Vec3 cross)
{
	const float x = static_cast<float>(cross.x), y = static_cast<float>(cross.y), z = static_cast<float>(cross.z);
	const float length = static_cast<float>(std::sqrt(static_cast<double>(x * x + y * y + z * z)));
	Require(std::isfinite(length), "ASE face normal exceeds finite range");
	return length > 0 ? Vec3{std::trunc(x / length * 32767),
		std::trunc(y / length * 32767), std::trunc(z / length * 32767)} : Vec3{};
}

Light ReadStageLight(const Entry &object)
{
	Light light;
	light.name = String(object, "*NODE_NAME");
	// The original field exporter interprets only the first 31 name bytes.
	const auto tags = light.name.substr(0, 31);
	for (const auto &tag : {std::pair{"dynamic:", LightDynamic}, {"night:", LightNight},
		{"lens:", LightLens}, {"obj:", LightObject}})
		if (tags.find(tag.first) != std::string::npos) light.flags |= LightDynamic | tag.second;
	std::array<std::int32_t, 3> color{};
	std::int32_t intensity = 0, range = 0;
	Visit(object, [&](const Entry &property) {
		if (property.name == "*LIGHT_COLOR")
			for (unsigned axis = 0; axis < 3; ++axis) color[axis] = SourceInteger(Argument(property, axis) * 255);
		else if (property.name == "*LIGHT_INTENS") intensity = SourceInteger(Argument(property, 0) * 256);
		else if (property.name == "*TM_POS" || property.name == "*TM_ROW3")
			light.position = {SourceInteger(Argument(property, 0) * 256) / 256.0,
				SourceInteger(Argument(property, 2) * 256) / 256.0, SourceInteger(Argument(property, 1) * 256) / 256.0};
		else if (property.name == "*LIGHT_MAPRANGE") range = SourceInteger(Argument(property, 0) * 16384);
		else if (property.name == "*LIGHT_ATTNEND") range = SourceInteger(Argument(property, 0) * 256);
	});
	if (intensity)
	{
		if (intensity > 0 && intensity < 64) intensity = 64;
		if (intensity < 0 && intensity > -64) intensity = -64;
		for (auto &channel : color) channel = SourceInteger((static_cast<std::int64_t>(channel) * intensity) >> 8);
	}
	// Dynamic source records store signed 16-bit colors and a Q16 range.
	if (light.flags & LightDynamic)
		for (auto &channel : color) channel = static_cast<std::int16_t>(channel);
	light.color = {color[0] / 255.0, color[1] / 255.0, color[2] / 255.0};
	light.range = range / 65536.0;
	return light;
}

std::vector<Vec4> BakeStageColors(const std::vector<Vec3> &positions, const std::vector<Face> &faces,
	const std::vector<Index> &materials, const std::vector<Vec3> &authoredColors,
	const Asset &asset, const AseStageLighting &settings, std::vector<Vec3> &planes, ImportBudget &budget)
{
	Require(settings.contrast != 0, "ASE stage lighting contrast cannot be zero");
	budget.Claim(positions.size(), sizeof(Vec3) * 2 + sizeof(Index) + sizeof(Vec4));
	budget.Claim(faces.size(), sizeof(Vec3));
	std::vector<Vec3> whole, sums(positions.size());
	std::vector<Index> counts(positions.size());
	for (const auto &p : positions) whole.push_back({std::floor(p.x), std::floor(p.y), std::floor(p.z)});
	for (const auto &face : faces)
	{
		const auto a = whole[face.vertices[0]];
		const auto plane = SourceFaceNormal(Cross(whole[face.vertices[1]] - a, whole[face.vertices[2]] - a));
		planes.push_back(plane * (1.0 / 32768));
		for (const auto v : face.vertices) { sums[v] = sums[v] + plane; ++counts[v]; }
	}
	const bool lightmapped = std::any_of(asset.materials.begin(), asset.materials.end(), [](const Material &m) {
		return std::any_of(m.textures.begin(), m.textures.end(), [](const TextureBinding &t) { return t.semantic == TextureSemantic::Lightmap; });
	});
	std::vector<Vec4> colors;
	colors.reserve(positions.size());
	for (Index vertex = 0; vertex < positions.size(); ++vertex)
	{
		const auto n = counts[vertex] ? sums[vertex] * (1.0 / counts[vertex]) : Vec3{};
		const auto authored = authoredColors.empty() ? Vec3{1,1,1} : authoredColors[vertex];
		std::array<std::int64_t,3> rgb{std::llround(authored.x * 255), std::llround(authored.y * 255), std::llround(authored.z * 255)};
		if (!lightmapped)
		{
			const auto dot = static_cast<std::int64_t>(n.x) * settings.direction[0] +
				static_cast<std::int64_t>(n.y) * settings.direction[1] + static_cast<std::int64_t>(n.z) * settings.direction[2];
			const auto shade = (dot >> 8) / settings.contrast + settings.brightness;
			for (auto &channel : rgb) channel = static_cast<std::int16_t>((channel * shade) >> 8);
		}
		for (const auto &light : asset.lights)
		{
			if (light.flags & LightDynamic) continue;
			const auto range = static_cast<std::int64_t>(std::llround(light.range * 65536));
			const auto radius = ((range / 256) * 72) >> 8;
			const auto squaredRadius = radius * radius;
			if (range <= 0 || squaredRadius <= 0) continue;
			const auto delta = light.position - positions[vertex];
			const auto x = static_cast<std::int64_t>(std::floor(delta.x)), y = static_cast<std::int64_t>(std::floor(delta.y)), z = static_cast<std::int64_t>(std::floor(delta.z));
			const auto squaredDistance = x*x + y*y + z*z;
			if (squaredDistance >= squaredRadius) continue;
			const auto distance = static_cast<std::int64_t>(std::sqrt(static_cast<long double>(squaredDistance)));
			const auto amount = 256 - (((range >> 8) - distance) * 256 / squaredRadius);
			const std::int64_t source[3] = {std::llround(light.color.x * 255), std::llround(light.color.y * 255), std::llround(light.color.z * 255)};
			for (unsigned axis = 0; axis < 3; ++axis)
				rgb[axis] = std::min<int>(360, static_cast<std::int16_t>(rgb[axis] + ((source[axis] * amount) >> 8)));
		}
		colors.push_back({rgb[0]/255.0, rgb[1]/255.0, rgb[2]/255.0, 1});
	}
	// Transparency is assigned on shared source vertices, in face order, before UV splits.
	for (Index face = 0; face < faces.size(); ++face)
	{
		if (materials[face] == NoIndex) continue;
		const float transparency = static_cast<float>(1 - asset.materials[materials[face]].baseColor.w);
		if (transparency > 0)
			for (const auto vertex : faces[face].vertices)
				colors[vertex].w = (255 - static_cast<std::uint8_t>(SourceInteger(transparency * 255))) / 255.0;
	}
	return colors;
}

// Priston base light averages equal-length face vectors on Q8 position topology.
// It is independent of authored corner normals and the tangent frame used by PBR.
std::vector<Vec3> ReadModelLighting(const std::vector<Vec3> &positions,
	const std::vector<Face> &faces, ImportBudget &budget)
{
	budget.Claim(positions.size(), sizeof(Vec3) * 2 + sizeof(Index) * 2 + 96);
	std::map<std::array<double, 3>, Index> shared;
	std::vector<Index> canonical(positions.size());
	std::vector<Vec3> fixedPositions, sums(positions.size());
	std::vector<Index> counts(positions.size());
	fixedPositions.reserve(positions.size());
	for (Index vertex = 0; vertex < positions.size(); ++vertex)
	{
		const auto &position = positions[vertex];
		const Vec3 fixed = {std::trunc(position.x * 256), std::trunc(position.y * 256),
			std::trunc(position.z * 256)};
		Require(std::isfinite(fixed.x) && std::isfinite(fixed.y) && std::isfinite(fixed.z),
			"ASE model lighting position exceeds finite fixed-point range");
		fixedPositions.push_back(fixed);
		canonical[vertex] = shared.emplace(std::array<double, 3>{fixed.x, fixed.y, fixed.z}, vertex).first->second;
	}
	for (const auto &face : faces)
	{
		const auto first = fixedPositions[face.vertices[0]];
		const auto cross = Cross(fixedPositions[face.vertices[1]] - first,
			fixedPositions[face.vertices[2]] - first);
		// Retain the source float normalization and integer contribution rounding.
		// Degenerate faces contribute zero instead of converting NaN to an integer.
		const auto normal = SourceFaceNormal(cross);
		for (const auto vertex : face.vertices)
		{
			sums[canonical[vertex]] = sums[canonical[vertex]] + normal;
			++counts[canonical[vertex]];
		}
	}
	std::vector<Vec3> result;
	result.reserve(positions.size());
	for (const auto vertex : canonical)
	{
		const auto mean = counts[vertex] ? sums[vertex] * (1.0 / counts[vertex]) : Vec3{};
		result.push_back(SwapAxes({std::trunc(mean.x), std::trunc(mean.y), std::trunc(mean.z)}) * (1.0 / 256));
	}
	return result;
}

void ReadMesh(const Entry &object, Index nodeIndex, const Matrix &bind, const MaterialGroups &groups, Asset &asset, ImportBudget &budget, const AseStageLighting &stageLighting)
{
	const auto entry = Find(object, "*MESH");
	if (entry == nullptr)
	{
		return;
	}
	const auto verticesEntry = Find(*entry, "*MESH_NUMVERTEX");
	const auto facesEntry = Find(*entry, "*MESH_NUMFACES");
	Require(verticesEntry != nullptr && facesEntry != nullptr, "ASE mesh is missing its counts");
	const auto vertexCount = Integer(*verticesEntry, 0);
	const auto faceCount = Integer(*facesEntry, 0);
	if (asset.kind == AssetKind::Stage && (!vertexCount || !faceCount)) return;
	budget.Claim(vertexCount, sizeof(Vec3) * 4 + sizeof(std::vector<Influence>));
	budget.Claim(faceCount, sizeof(Face));
	const auto positions = IndexedVectors(Find(*entry, "*MESH_VERTEX_LIST"), "*MESH_VERTEX", vertexCount);
	if (asset.kind == AssetKind::Model)
	{
		for (const auto &position : positions)
		{
			// The authored Priston dimensions use truncation to fixed units,
			// before inverse-bind rebasing. Geometry retains full precision.
			const auto point = SwapAxes(position);
			const Vec3 radius = {std::abs(std::trunc(point.x * 256)) / 256,
				std::abs(std::trunc(point.y * 256)) / 256, std::abs(std::trunc(point.z * 256)) / 256};
			asset.authoredBounds.Include(radius);
			asset.authoredBounds.Include(radius * -1);
		}
	}
	else
	{
		for (const auto &position : positions)
		{
			const auto point = SwapAxes(position);
			asset.authoredBounds.Include(Vec3{std::trunc(point.x * 256) / 256,
				std::trunc(point.y * 256) / 256, std::trunc(point.z * 256) / 256});
		}
	}
	std::vector<Face> faces(static_cast<std::size_t>(faceCount));
	std::vector<bool> assigned(static_cast<std::size_t>(faceCount));
	if (const auto list = Find(*entry, "*MESH_FACE_LIST"))
	{
		Index current = NoIndex;
		for (const auto &record : list->children)
		{
			if (record.name == "*MESH_FACE")
			{
				current = Integer(record, 0);
				Require(current < faceCount && !assigned[current], "Duplicate or invalid ASE face index");
				assigned[current] = true;
				for (std::size_t corner = 0; corner < 3; ++corner)
				{
					faces[current].vertices[corner] = Integer(record, 2 + corner * 2);
					Require(faces[current].vertices[corner] < vertexCount, "ASE face vertex index out of range");
				}
			}
			else if (record.name == "*MESH_MTLID")
			{
				Require(current != NoIndex, "ASE material ID without a face");
				faces[current].material = Integer(record, 0);
			}
		}
	}
	Require(std::all_of(assigned.begin(), assigned.end(), [](bool value)
	{
		return value;
	}), "Incomplete ASE face stream");
	std::map<Index, UvChannel> channels;
	channels.emplace(1, ReadUv(*entry, faceCount, budget));
	// The source stage reader assigned material slot zero and zero UVs when
	// MESH_NUMTVERTEX was absent/zero, independently of MATERIAL_REF/MTLID.
	const bool stageWithoutBaseUv = asset.kind == AssetKind::Stage && channels.at(1).vertices.empty();
	for (const auto &channel : entry->children)
	{
		if (channel.name == "*MESH_MAPPINGCHANNEL")
		{
			channels[Integer(channel, 0)] = ReadUv(channel, faceCount, budget);
		}
	}
	const auto materialEntry = Find(object, "*MATERIAL_REF");
	const auto group = groups.find(materialEntry == nullptr ? 0 : Integer(*materialEntry, 0));
	std::size_t uvCount = 1;
	if (stageWithoutBaseUv && !asset.materials.empty())
	{
		for (const auto &binding : asset.materials.front().textures)
			uvCount = std::max(uvCount, static_cast<std::size_t>(binding.uvSet + 1));
	}
	else if (group != groups.end())
	{
		for (const auto &material : group->second)
		{
			uvCount = std::max(uvCount, material.second.transforms.size());
		}
	}
	const std::size_t materialUvCount = uvCount;
	// Retain authored mapping channels even when no current material binds them.
	// Material-transformed sets precede raw channels; raw sets are ordered by ID.
	uvCount += channels.size();
	budget.Claim(faceCount * 3, 184 + uvCount * sizeof(Vec2));
	std::vector<std::vector<Influence>> weights(static_cast<std::size_t>(vertexCount));
	const auto nodes = NodeMap(asset);
	Index skinVertex = NoIndex;
	Visit(object, [&](const Entry &property)
	{
		if (asset.kind == AssetKind::Stage) return;
		if (property.name == "*PHYSIQUE_VERTEXASSIGNMENT_NONBLENDED_RIGIDTYPE")
		{
			skinVertex = Integer(property, 0);
			Require(skinVertex < vertexCount && property.arguments.size() >= 2, "Invalid ASE rigid skin assignment");
			const auto joint = nodes.find(Fold(Text(property.arguments[1])));
			Require(joint != nodes.end(), "ASE skin refers to a missing joint: " + Text(property.arguments[1]));
			weights[skinVertex].push_back({joint->second, 1});
		}
		else if (property.name == "*PHYSIQUE_VERTEXASSIGNMENT_BLENDED_RIGIDTYPE")
		{
			skinVertex = Integer(property, 0);
			Require(skinVertex < vertexCount, "ASE blended skin vertex out of range");
		}
		else if (property.name == "*PHYSIQUE_VERTEXASSIGNMENT_NODE")
		{
			Require(skinVertex < vertexCount && property.arguments.size() >= 3, "Invalid ASE blended skin assignment");
			const auto joint = nodes.find(Fold(Text(property.arguments[2])));
			Require(joint != nodes.end(), "ASE blended skin refers to a missing joint: " + Text(property.arguments[2]));
			const double weight = Argument(property, 1);
			Require(weight >= 0, "Negative ASE skin weight");
			weights[skinVertex].push_back({joint->second, weight});
		}
	});
	const bool skinned = asset.kind != AssetKind::Stage && std::any_of(weights.begin(), weights.end(), [](const auto &value)
	{
		return !value.empty();
	});
	for (auto &vertexWeights : weights)
	{
		if (!skinned)
		{
			break;
		}
		double total = 0;
		for (const auto &influence : vertexWeights)
		{
			total += influence.weight;
			asset.nodes[influence.joint].joint = true;
		}
		Require(total > 0, "ASE skinned mesh contains an unweighted vertex");
		for (auto &influence : vertexWeights)
		{
			influence.weight /= total;
		}
	}
	const auto inverse = Inverse(bind);
	Require(asset.kind == AssetKind::Stage || inverse.has_value(), "Singular ASE mesh transform");
	Mesh mesh;
	mesh.name = asset.nodes[nodeIndex].name;
	mesh.node = asset.kind == AssetKind::Stage ? NoIndex : nodeIndex;
	mesh.uvSets.resize(uvCount);
	const auto lighting = asset.kind == AssetKind::Model ? ReadModelLighting(positions, faces, budget) : std::vector<Vec3>{};
	if (asset.kind == AssetKind::Model) mesh.vertexLighting = VertexLighting::PristonEndpoint;
	// Generate smooth normals on the original position topology before UV splits.
	Mesh normalMesh;
	normalMesh.positions.reserve(positions.size());
	for (const auto position : positions)
	{
		const auto p = SwapAxes(position);
		normalMesh.positions.push_back(asset.kind == AssetKind::Stage ? Vec3{SourceInteger(p.x * 256) / 256.0,
			SourceInteger(p.y * 256) / 256.0, SourceInteger(p.z * 256) / 256.0} : p);
	}
	for (const auto &face : faces)
	{
		normalMesh.indices.insert(normalMesh.indices.end(), face.vertices.begin(), face.vertices.end());
	}
	GenerateNormals(normalMesh);
	std::vector<Vec3> cornerNormals;
	if (const auto normals = Find(*entry, "*MESH_NORMALS"))
	{
		cornerNormals.resize(static_cast<std::size_t>(faceCount * 3));
		std::vector<bool> normalAssigned(cornerNormals.size());
		Index currentFace = NoIndex;
		std::size_t currentCorner = 0;
		for (const auto &record : normals->children)
		{
			if (record.name == "*MESH_FACENORMAL")
			{
				currentFace = Integer(record, 0);
				currentCorner = 0;
				Require(currentFace < faceCount, "ASE face normal index out of range");
			}
			else if (record.name == "*MESH_VERTEXNORMAL")
			{
				Require(currentFace < faceCount && currentCorner < 3, "ASE vertex normal without a valid face/corner");
				const auto vertex = Integer(record, 0);
				Require(vertex == faces[currentFace].vertices[currentCorner], "ASE corner normal order differs from face vertices");
				const auto index = currentFace * 3 + currentCorner++;
				cornerNormals[index] = Normalize(SwapAxes(Vector(record, 1)));
				normalAssigned[index] = true;
			}
		}
		Require(std::all_of(normalAssigned.begin(), normalAssigned.end(), [](bool value)
		{
			return value;
		}), "Incomplete authored ASE normal stream");
	}
	std::vector<Vec3> cornerColors;
	std::vector<Vec3> stageColors;
	if (const auto colorCountEntry = Find(*entry, "*MESH_NUMCVERTEX"))
	{
		const Index count = Integer(*colorCountEntry, 0);
		if (count > 0)
		{
			budget.Claim(count + faceCount * 3 + vertexCount, sizeof(Vec3));
			const auto colors = IndexedVectors(Find(*entry, "*MESH_CVERTLIST"), "*MESH_VERTCOL", count);
			const auto list = Find(*entry, "*MESH_CFACELIST");
			Require(list != nullptr, "ASE colors have no face assignments");
			cornerColors.resize(static_cast<std::size_t>(faceCount * 3));
			std::vector<bool> colorAssigned(static_cast<std::size_t>(faceCount));
			stageColors.assign(static_cast<std::size_t>(vertexCount), {1, 1, 1});
			std::vector<Index> contributions(static_cast<std::size_t>(vertexCount), 1);
			for (const auto &record : list->children)
			{
				if (record.name != "*MESH_CFACE")
				{
					continue;
				}
				const Index face = Integer(record, 0);
				Require(face < faceCount && !colorAssigned[face], "Duplicate or invalid ASE color face");
				colorAssigned[face] = true;
				for (std::size_t corner = 0; corner < 3; ++corner)
				{
					const auto index = Integer(record, corner + 1);
					Require(index < colors.size(), "ASE color vertex index out of range");
					cornerColors[face * 3 + corner] = colors[index];
					const auto vertex = faces[face].vertices[corner];
					stageColors[vertex] = {static_cast<float>(stageColors[vertex].x) + static_cast<float>(colors[index].x),
						static_cast<float>(stageColors[vertex].y) + static_cast<float>(colors[index].y),
						static_cast<float>(stageColors[vertex].z) + static_cast<float>(colors[index].z)};
					++contributions[vertex];
				}
			}
			Require(std::all_of(colorAssigned.begin(), colorAssigned.end(), [](bool value)
			{
				return value;
			}), "Incomplete ASE color face assignments");
			for (Index vertex = 0; vertex < vertexCount; ++vertex)
			{
				const float count = static_cast<float>(contributions[vertex]);
				const auto channel = [count](double value) { return static_cast<std::uint8_t>(SourceInteger(static_cast<float>(value) / count * 255)) / 255.0; };
				stageColors[vertex] = {channel(stageColors[vertex].x), channel(stageColors[vertex].y), channel(stageColors[vertex].z)};
			}
		}
	}
	budget.Claim(faceCount, sizeof(Index));
	std::vector<Index> materialIndices;
	for (const auto &face : faces)
	{
		ImportedMaterial imported;
		if (stageWithoutBaseUv)
			imported.index = asset.materials.empty() ? NoIndex : 0;
		else if (group != groups.end())
		{
			const auto found = group->second.find(group->second.multi ? face.material : 0);
			Require(found != group->second.end(), "ASE face refers to a missing submaterial");
			imported = found->second;
		}
		materialIndices.push_back(imported.index);
	}
	const auto bakedColors = asset.kind == AssetKind::Stage ? BakeStageColors(normalMesh.positions, faces,
		materialIndices, stageColors, asset, stageLighting, mesh.collisionNormals, budget) : std::vector<Vec4>{};
	for (Index faceIndex = 0; faceIndex < faceCount; ++faceIndex)
	{
		const auto &face = faces[faceIndex];
		ImportedMaterial imported;
		if (!stageWithoutBaseUv && group != groups.end())
			imported = group->second.at(group->second.multi ? face.material : 0);
		AppendPrimitive(mesh, materialIndices[faceIndex]);
		for (std::size_t corner = 0; corner < 3; ++corner)
		{
			const auto vertex = face.vertices[corner];
			Vec3 position = normalMesh.positions[vertex];
			Vec3 normal = asset.kind == AssetKind::Stage ? Normalize(mesh.collisionNormals[faceIndex] * -1) : normalMesh.normals[vertex];
			if (asset.kind == AssetKind::Stage && Dot(normal, normal) == 0) normal = {0, 1, 0};
			if (!cornerNormals.empty())
			{
				normal = cornerNormals[faceIndex * 3 + corner];
			}
			if (asset.kind != AssetKind::Stage && !skinned)
			{
				position = TransformPoint(*inverse, position);
				normal = TransformNormal(bind, normal);
			}
			else if (skinned)
			{
				mesh.skin.push_back({mesh.influences.size(), weights[vertex].size()});
				mesh.influences.insert(mesh.influences.end(), weights[vertex].begin(), weights[vertex].end());
			}
			mesh.indices.push_back(mesh.positions.size());
			mesh.positions.push_back(position);
			mesh.normals.push_back(normal);
			if (!lighting.empty())
				mesh.lightingVectors.push_back(skinned ? lighting[vertex] : TransformVector(*inverse, lighting[vertex]));
			if (!bakedColors.empty()) mesh.colors.push_back(bakedColors[vertex]);
			else if (!cornerColors.empty())
			{
				const auto color = asset.kind == AssetKind::Stage ? stageColors[vertex] : cornerColors[faceIndex * 3 + corner];
				mesh.colors.push_back({color.x, color.y, color.z, 1});
			}
			for (std::size_t uv = 0; uv < materialUvCount; ++uv)
			{
				const auto transform = uv < imported.transforms.size() ? imported.transforms[uv] : UvTransform{};
				const auto channel = channels.find(transform.channel);
				Vec3 coordinate;
				if (channel != channels.end() && !channel->second.vertices.empty())
				{
					coordinate = channel->second.vertices[channel->second.faces[faceIndex][corner]];
				}
				mesh.uvSets[uv].push_back(stageWithoutBaseUv ? Vec2{} : ApplyUv(coordinate, transform, asset.kind));
			}
			std::size_t uv = materialUvCount;
			for (const auto &channel : channels)
			{
				Vec3 coordinate;
				if (!channel.second.vertices.empty())
				{
					coordinate = channel.second.vertices[channel.second.faces[faceIndex][corner]];
				}
				mesh.uvSets[uv++].push_back(ApplyUv(coordinate, {}, asset.kind));
			}
		}
	}
	GenerateTangents(mesh);
	asset.meshes.push_back(std::move(mesh));
}

void ReadTracks(const Entry &object, Index node, double tickRate, double duration, Asset &asset,
	const Matrix &inactiveLocal)
{
	if (asset.kind != AssetKind::Stage)
	{
		// Static nodes use Tm * parent.TmInvert, whose Q8 product differs from
		// the mathematical bind inverse used by native mesh skinning.
		if (asset.animations.empty()) asset.animations.push_back({"source", duration, {}, {}});
		NodeTrack inactive;
		inactive.node = node;
		inactive.constant = true;
		inactive.affineRotation = true;
		inactive.restRotation = inactiveLocal;
		inactive.rest.translation = {inactiveLocal(0, 3), inactiveLocal(1, 3), inactiveLocal(2, 3)};
		for (unsigned axis = 0; axis < 3; ++axis) inactive.restRotation(axis, 3) = 0;
		asset.animations.front().tracks.push_back(std::make_shared<const smLib3d::NodeTrack>(std::move(inactive)));
	}
	const auto animation = Find(object, "*TM_ANIMATION");
	NodeTrack track;
	track.node = node;
	track.affineRotation = true;
	track.scaleBeforeRotation = true;
	track.end = duration;
	const bool sourceGeometry = asset.kind != AssetKind::Stage && object.name == "*GEOMOBJECT";
	if (const auto tm = Find(object, "*NODE_TM"))
	{
		if (const auto position = Find(*tm, "*TM_POS"))
		{
			const auto value = SwapAxes(Vector(*position));
			track.rest.translation = sourceGeometry ? Vec3{SourceInteger(value.x * 256) / 256.0,
				SourceInteger(value.y * 256) / 256.0, SourceInteger(value.z * 256) / 256.0} : value;
		}
		if (const auto axis = Find(*tm, "*TM_ROTAXIS"))
		{
			const auto vector = Vector(*axis);
			if (sourceGeometry)
			{
				float x = static_cast<float>(vector.x), y = static_cast<float>(vector.y), z = static_cast<float>(vector.z);
				float angle = static_cast<float>(Value(*tm, "*TM_ROTANGLE", 0));
				smQuaternionFromAxis(x, y, z, angle);
				smMATRIX rotation;
				smMatrixFromQuaternion(rotation, x, y, z, angle);
				track.restRotation = ImportedBind(rotation);
			}
			else
			{
				const double angle = Value(*tm, "*TM_ROTANGLE", 0) * 0.5;
				track.restRotation = SourceQuaternion(vector.x * std::sin(angle), vector.y * std::sin(angle), vector.z * std::sin(angle), std::cos(angle));
			}
		}
	}
	if (!asset.skeletonReferences.empty())
	{
		auto &reference = asset.skeletonReferences[node];
		reference.animation = track.restRotation;
		reference.animation(0, 3) = track.rest.translation.x;
		reference.animation(1, 3) = track.rest.translation.y;
		reference.animation(2, 3) = track.rest.translation.z;
	}
	if (animation == nullptr) return;
	std::vector<std::pair<double, Matrix>> rotations;
	Visit(*animation, [&](const Entry &entry)
	{
		if (entry.name == "*CONTROL_POS_SAMPLE" || entry.name == "*CONTROL_TCB_POS_KEY" || entry.name == "*CONTROL_BEZIER_POS_KEY")
		{
			track.translations.push_back({Argument(entry, 0) / tickRate, SwapAxes(Vector(entry, 1))});
		}
		else if (entry.name == "*CONTROL_SCALE_SAMPLE" || entry.name == "*CONTROL_TCB_SCALE_KEY" || entry.name == "*CONTROL_BEZIER_SCALE_KEY")
		{
			const auto value = SwapAxes(Vector(entry, 1));
			track.scales.push_back({Argument(entry, 0) / tickRate,
				{SourceInteger(value.x * 256) / 256.0, SourceInteger(value.y * 256) / 256.0, SourceInteger(value.z * 256) / 256.0}});
		}
		else if (entry.name == "*CONTROL_ROT_SAMPLE" || entry.name == "*CONTROL_TCB_ROT_KEY")
		{
			const auto axis = Vector(entry, 1);
			const double angle = Argument(entry, 4) * 0.5;
			rotations.push_back({Argument(entry, 0) / tickRate, SourceQuaternion(axis.x * std::sin(angle), axis.y * std::sin(angle), axis.z * std::sin(angle), std::cos(angle))});
		}
	});
	if (rotations.empty() && track.translations.empty() && track.scales.empty())
	{
		// An empty TM_ANIMATION does not replace the node's static local matrix.
		return;
	}
	for (auto *keys : {&track.translations, &track.scales})
	{
		if (!keys->empty() && keys->back().time < duration)
		{
			keys->push_back({duration, keys->back().value});
		}
	}
	if (!rotations.empty() && rotations.back().first < duration)
	{
		rotations.push_back({duration, rotations.back().second});
	}
	if (!asset.skeletonReferences.empty())
	{
		// AddObject takes the last position key when present, otherwise the
		// last rotation key. A static reference contributes no timeline duration.
		asset.skeletonReferences[node].motionEnd = !track.translations.empty() ? track.translations.back().time :
			!rotations.empty() ? rotations.back().first : 0;
	}
	Matrix accumulated;
	for (std::size_t i = 0; i < rotations.size(); ++i)
	{
		accumulated = Multiply(rotations[i].second, accumulated);
		if (i + 1 < rotations.size())
		{
			track.matrixRotations.push_back({rotations[i].first, rotations[i + 1].first, accumulated,
				Multiply(rotations[i + 1].second, accumulated), Interpolation::SineSquared});
		}
		track.end = std::max(track.end, rotations[i].first);
	}
	if (!track.translations.empty())
	{
		track.end = std::max(track.end, track.translations.back().time);
	}
	if (!track.scales.empty())
	{
		track.end = std::max(track.end, track.scales.back().time);
	}
	if (asset.animations.empty())
	{
		asset.animations.push_back({"source", track.end, {}, {}});
	}
	asset.animations.front().duration = std::max(asset.animations.front().duration, track.end);
	NodeTrack fallback;
	fallback.node = node;
	fallback.affineRotation = true;
	fallback.constant = true;
	fallback.rest = track.rest;
	fallback.restRotation = track.restRotation;
	asset.animations.front().tracks.push_back(std::make_shared<const smLib3d::NodeTrack>(std::move(fallback)));
	const double rotationEnd = rotations.empty() ? 0 : rotations.back().first;
	const double translationEnd = track.translations.empty() ? 0 : track.translations.back().time;
	const double scaleEnd = track.scales.empty() ? 0 : track.scales.back().time;
	std::vector<double> boundaries{0, rotationEnd, translationEnd, scaleEnd};
	std::sort(boundaries.begin(), boundaries.end());
	boundaries.erase(std::unique(boundaries.begin(), boundaries.end()), boundaries.end());
	for (std::size_t i = 0; i + 1 < boundaries.size(); ++i)
	{
		NodeTrack active = track;
		active.start = boundaries[i];
		active.end = boundaries[i + 1];
		active.endExclusive = true;
		active.clampBeforeFirstKey = false;
		active.quantizedScale = true;
		// The unmerged source tests each channel's final tick with strict >.
		// A channel ends independently; the others can continue on this node.
		if (active.start < rotationEnd) active.restRotation = Matrix{};
		else active.matrixRotations.clear();
		if (active.start < translationEnd) active.rest.translation = {};
		else active.translations.clear();
		if (active.start >= scaleEnd) active.scales.clear();
		asset.animations.front().tracks.push_back(std::make_shared<const smLib3d::NodeTrack>(std::move(active)));
	}
}
}

Asset ImportAse(const std::string &text, AssetKind kind, std::shared_ptr<const Model> skeletonModel, const Limits &limits, ImportRole role, const AseStageLighting &stageLighting)
{
	const Asset *skeleton = skeletonModel ? &skeletonModel->Data() : nullptr;
	detail::Require(text.size() <= limits.fileBytes, "ASE file exceeds size budget");
	Parser parser(text, limits);
	const auto root = parser.Parse();
	detail::Require(Find(root, "*3DSMAX_ASCIIEXPORT") != nullptr, "Missing ASE signature");
	ImportBudget budget(limits);
	Asset asset;
	asset.kind = kind;
	asset.sourceRole = static_cast<std::uint32_t>(role);
	if (skeleton != nullptr)
	{
		asset.nodes = skeleton->nodes;
	}
	const auto groups = ReadMaterials(root, asset);
	if (kind == AssetKind::Stage)
	{
		asset.sourceLightDirection = {double(stageLighting.direction[0]), double(stageLighting.direction[1]), double(stageLighting.direction[2])};
		asset.sourceBrightness = stageLighting.brightness;
		asset.sourceContrast = stageLighting.contrast;
		Visit(root, [&](const Entry &entry) { if (entry.name == "*LIGHTOBJECT") asset.lights.push_back(ReadStageLight(entry)); });
	}
	double tickRate = 4800;
	double duration = 0;
	if (const auto scene = Find(root, "*SCENE"))
	{
		const double fps = Value(*scene, "*SCENE_FRAMESPEED", 30);
		tickRate = fps * Value(*scene, "*SCENE_TICKSPERFRAME", 160);
		Require(fps > 0 && tickRate > 0 && std::isfinite(tickRate), "Invalid ASE animation rate");
		duration = Value(*scene, "*SCENE_LASTFRAME", 0) / fps;
	}
	std::vector<std::pair<const Entry *, Index>> objects;
	std::vector<Index> portraitHeads;
	std::vector<Matrix> bindWorld(asset.nodes.size());
	if (skeleton != nullptr)
	{
		for (const auto node : HierarchyOrder(*skeleton, limits))
		{
			const auto &data = skeleton->nodes[node];
			bindWorld[node] = data.parent == NoIndex ? data.local : Multiply(bindWorld[data.parent], data.local);
		}
	}
	Visit(root, [&](const Entry &entry)
	{
		if (entry.name != "*GEOMOBJECT" && entry.name != "*HELPEROBJECT" && entry.name != "*LIGHTOBJECT" && entry.name != "*CAMERAOBJECT")
		{
			return;
		}
		budget.Claim(1, sizeof(Node) + sizeof(Matrix));
		Node node;
		node.name = String(entry, "*NODE_NAME", "node_" + std::to_string(asset.nodes.size()));
		// An external Priston skeleton owns Bip geometry and its animation.
		// The model export can repeat those authoring nodes; importing them
		// again would duplicate identities and replace the merged motion ranges.
		if (skeleton != nullptr && role == ImportRole::Model && entry.name == "*GEOMOBJECT" &&
			node.name.compare(0, 3, "Bip") == 0) return;
		if (role == ImportRole::Skeleton && (entry.name != "*GEOMOBJECT" || node.name.compare(0, 3, "Bip") != 0))
			return;
		if (role == ImportRole::Talk)
		{
			// The speech export contains only animated Bip geometry and an
			// optional static head anchor. Helpers/mesh geometry must not turn
			// into replacement tracks for the entire character skeleton.
			if (entry.name != "*GEOMOBJECT" || node.name.compare(0, 3, "Bip") != 0) return;
			bool animated = false;
			if (const auto animation = Find(entry, "*TM_ANIMATION"))
				Visit(*animation, [&](const Entry &key) {
					animated |= key.name == "*CONTROL_POS_SAMPLE" || key.name == "*CONTROL_TCB_POS_KEY" ||
						key.name == "*CONTROL_BEZIER_POS_KEY" || key.name == "*CONTROL_ROT_SAMPLE" ||
						key.name == "*CONTROL_TCB_ROT_KEY";
				});
			if (!animated)
			{
				const auto head = node.name.find(" Head");
				if (head == std::string::npos || (head + 5 != node.name.size() && node.name[head + 5] != ' ')) return;
				portraitHeads.push_back(asset.nodes.size());
			}
		}
		node.local = NodeMatrix(entry);
		if (!asset.hasAuthoredPivot && role == ImportRole::Model && entry.name == "*GEOMOBJECT" &&
			node.name.compare(0, 3, "Bip") != 0)
		{
			asset.hasAuthoredPivot = true;
			asset.authoredPivot = {std::trunc(node.local(0, 3) * 256) / 256,
				std::trunc(node.local(1, 3) * 256) / 256, std::trunc(node.local(2, 3) * 256) / 256};
		}
		node.joint = Fold(node.name).substr(0, 3) == "bip" || entry.name == "*HELPEROBJECT";
		if (role == ImportRole::Skeleton || role == ImportRole::Talk)
		{
			node.joint = true;
		}
		const auto inverse = Inverse(node.local);
		if (inverse)
		{
			node.inverseBind = *inverse;
		}
		objects.push_back({&entry, asset.nodes.size()});
		bindWorld.push_back(node.local);
		asset.nodes.push_back(std::move(node));
	});
	if (role == ImportRole::Skeleton || role == ImportRole::Talk)
		asset.skeletonReferences.resize(asset.nodes.size());
	const auto names = NodeMap(asset);
	for (const auto &object : objects)
	{
		const auto parentName = String(*object.first, "*NODE_PARENT");
		auto &node = asset.nodes[object.second];
		if (!asset.skeletonReferences.empty() &&
			std::find(portraitHeads.begin(), portraitHeads.end(), object.second) == portraitHeads.end())
			asset.skeletonReferences[object.second].parent = parentName;
		if (!parentName.empty() && std::find(portraitHeads.begin(), portraitHeads.end(), object.second) == portraitHeads.end())
		{
			const auto parent = names.find(Fold(parentName));
			if (parent == names.end())
			{
				// Partial exports (for example a talk skeleton) retain the name of
				// an omitted parent. LinkObject leaves these nodes at the root.
				continue;
			}
			node.parent = parent->second;
		}
	}
	HierarchyOrder(asset, limits);
	budget.Claim(asset.nodes.size(), sizeof(Matrix));
	std::vector<Matrix> inactiveLocal = bindWorld;
	if (kind != AssetKind::Stage)
	{
		budget.Claim(asset.nodes.size(), sizeof(smMATRIX) * 2 + sizeof(std::int32_t) + sizeof(bool));
		std::vector<smMATRIX> sourceBind(asset.nodes.size()), sourceInverse(asset.nodes.size());
		std::vector<std::int32_t> scales(asset.nodes.size(), 256);
		std::vector<bool> sourceGeometry(asset.nodes.size(), false);
		for (const auto &object : objects)
		{
			sourceGeometry[object.second] = object.first->name == "*GEOMOBJECT";
			if (!sourceGeometry[object.second]) continue;
			sourceBind[object.second] = SourceBind(bindWorld[object.second]);
			if (const auto tm = Find(*object.first, "*NODE_TM"))
				if (const auto scale = Find(*tm, "*TM_SCALE"))
				{
					const auto value = Vector(*scale);
					const auto sum = std::int64_t(SourceInteger(value.x * 256)) + SourceInteger(value.y * 256) + SourceInteger(value.z * 256);
					scales[object.second] = static_cast<std::int32_t>(sum / 3);
				}
		}
		for (const auto &object : objects)
		{
			if (!sourceGeometry[object.second]) continue;
			auto &node = asset.nodes[object.second];
			const auto scale = scales[node.parent == NoIndex ? object.second : node.parent];
			int matrix[16];
			std::memcpy(matrix, &sourceBind[object.second], sizeof(matrix));
			if (scale != 0)
				for (unsigned row = 0; row < 3; ++row)
					for (unsigned column = 0; column < 3; ++column)
						matrix[row * 4 + column] = SourceInteger(std::int64_t(matrix[row * 4 + column]) * 256 / scale);
			std::memcpy(&sourceBind[object.second], matrix, sizeof(matrix));
			bindWorld[object.second] = ImportedBind(sourceBind[object.second]);
			node.local = bindWorld[object.second];
			node.inverseBind = Inverse(node.local).value_or(Matrix{});
		}
		for (const auto &object : objects)
			if (sourceGeometry[object.second])
				Require(smMatrixInvert(sourceInverse[object.second], sourceBind[object.second]) != 0, "Invalid ASE affine bind transform");
		if (!asset.skeletonReferences.empty())
			for (const auto &object : objects)
			{
				auto &reference = asset.skeletonReferences[object.second];
				reference.world = bindWorld[object.second];
				reference.inverse = ImportedBind(sourceInverse[object.second]);
			}
		for (const auto &object : objects)
		{
			const auto parent = asset.nodes[object.second].parent;
			if (sourceGeometry[object.second] && (parent == NoIndex || sourceGeometry[parent]))
			{
				smMATRIX relative = sourceBind[object.second];
				if (parent != NoIndex) smMatrixMult(relative, sourceBind[object.second], sourceInverse[parent]);
				inactiveLocal[object.second] = ImportedBind(relative);
			}
			else if (parent != NoIndex)
			{
				const auto inverse = Inverse(bindWorld[parent]);
				if (inverse) inactiveLocal[object.second] = Multiply(*inverse, bindWorld[object.second]);
				else { inactiveLocal[object.second].values.fill(0); inactiveLocal[object.second](3, 3) = 1; }
			}
		}
	}
	for (const auto &object : objects)
	{
		auto &node = asset.nodes[object.second];
		if (node.parent != NoIndex)
		{
			const auto inverse = Inverse(bindWorld[node.parent]);
			if (!inverse && kind == AssetKind::Stage)
			{
				inactiveLocal[object.second].values.fill(0);
				inactiveLocal[object.second](3, 3) = 1;
			}
			node.local = inverse ? Multiply(*inverse, bindWorld[object.second]) : inactiveLocal[object.second];
		}
	}
	for (const auto &object : objects)
	{
		if (role != ImportRole::Skeleton && role != ImportRole::Talk && (kind == AssetKind::Stage || !asset.nodes[object.second].joint))
		{
			try
			{
				ReadMesh(*object.first, object.second, bindWorld[object.second], groups, asset, budget, stageLighting);
			}
			catch (const Error &error)
			{
				throw Error("ASE mesh '" + asset.nodes[object.second].name + "': " + error.what());
			}
		}
		ReadTracks(*object.first, object.second, tickRate, duration, asset, inactiveLocal[object.second]);
		if (kind != AssetKind::Stage && object.first->name == "*LIGHTOBJECT")
		{
			Light light;
			light.name = asset.nodes[object.second].name;
			light.position = TransformPoint(bindWorld[object.second], {});
			if (const auto settings = Find(*object.first, "*LIGHT_SETTINGS"))
			{
				if (const auto color = Find(*settings, "*LIGHT_COLOR"))
				{
					light.color = Vector(*color) * Value(*settings, "*LIGHT_INTENS", 1);
				}
				light.range = Value(*settings, "*LIGHT_ATTNEND", 100);
			}
			asset.lights.push_back(std::move(light));
		}
		if (object.first->name == "*CAMERAOBJECT")
		{
			Camera camera;
			camera.name = asset.nodes[object.second].name;
			camera.transform = bindWorld[object.second];
			if (const auto settings = Find(*object.first, "*CAMERA_SETTINGS"))
			{
				camera.verticalFov = Value(*settings, "*CAMERA_FOV", Pi / 3);
				camera.nearPlane = Value(*settings, "*CAMERA_NEAR", 0.1);
				camera.farPlane = Value(*settings, "*CAMERA_FAR", 10000);
				if (camera.nearPlane == 0)
				{
					// Max exports zero for the disabled manual near clipping plane.
					camera.nearPlane = 0.1;
				}
			}
			asset.cameras.push_back(std::move(camera));
		}
	}
	if (role == ImportRole::Talk)
	{
		if (!portraitHeads.empty()) asset.nodes[portraitHeads.back()].name = "Head";
		if (asset.animations.empty()) asset.animations.push_back({"source", duration, {}, {}});
		AnimationClip talk;
		talk.name = "talk";
		talk.duration = asset.animations.front().duration;
		// ASE has no per-object merged range table. Direct speech evaluation
		// is identity; MergeSkeletons builds active ranges from the source clip.
		for (Index node = 0; node < asset.nodes.size(); ++node)
		{
			NodeTrack track;
			track.node = node;
			track.constant = true;
			talk.tracks.push_back(std::make_shared<const smLib3d::NodeTrack>(std::move(track)));
		}
		asset.animations.push_back(std::move(talk));
	}
	if (role == ImportRole::Skeleton || role == ImportRole::Talk)
	{
		asset.materials.clear();
		asset.textures.clear();
		Require(!asset.nodes.empty(), "ASE contains no skeleton nodes");
	}
	if (kind == AssetKind::Stage) asset.lights.erase(std::remove_if(asset.lights.begin(), asset.lights.end(),
		[](const Light &light) { return !(light.flags & LightDynamic); }), asset.lights.end());
	if (skeletonModel)
	{
		Require(role == ImportRole::Model && kind == AssetKind::Model,
			"External skeletons are supported only for models");
		std::vector<std::string> joints;
		for (const auto &node : skeleton->nodes) joints.push_back(node.name);
		asset.nodes.erase(asset.nodes.begin(), asset.nodes.begin() + joints.size());
		BindSkeleton(asset, std::move(skeletonModel), joints, limits);
	}
	else Validate(asset, limits);
	return asset;
}
}
