#include "ImportSupport.h"
#include "../third_party/cgltf/cgltf.h"

#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <map>
#include <optional>
#include <string_view>

namespace smLib3d
{
namespace
{
using detail::Require;

// Engine semantics are authored as glTF "extras" members named priston_*
// (Blender exports custom properties there). Other members are ignored.
class Extras
{
public:
	Extras(const cgltf_data &data, const cgltf_extras &extras, std::string owner) : owner_(std::move(owner))
	{
		if (extras.end_offset <= extras.start_offset)
		{
			return;
		}
		Require(data.json && extras.end_offset <= data.json_size, owner_ + ": extras lie outside the glTF JSON");
		text_ = std::string_view(data.json + extras.start_offset, extras.end_offset - extras.start_offset);
		if (!Take('{'))
		{
			Skip(0);
			End();
			return;
		}
		if (Take('}'))
		{
			End();
			return;
		}
		do
		{
			const auto key = String();
			Require(Take(':'), owner_ + ": malformed extras");
			if (key.rfind("priston_", 0) != 0)
			{
				Skip(0);
				continue;
			}
			Require(members_.find(key) == members_.end(), owner_ + ": duplicate extras member " + key);
			Space();
			Member member;
			if (Peek() == '"')
			{
				member.text = String();
				member.type = Type::Text;
			}
			else if (Literal("true"))
			{
				member.flag = true;
				member.type = Type::Flag;
			}
			else if (Literal("false"))
			{
				member.type = Type::Flag;
			}
			else if (Peek() == '[')
			{
				const auto start = position_;
				Skip(0);
				member.type = Type::Numbers;
				std::size_t at = start + 1;
				while (member.type == Type::Numbers)
				{
					while (at < position_ && std::strchr(" \t\r\n,", text_[at]))
					{
						++at;
					}
					if (at + 1 >= position_)
					{
						break;
					}
					const std::string rest(text_.substr(at, position_ - 1 - at));
					char *end = nullptr;
					const double value = std::strtod(rest.c_str(), &end);
					if (end == rest.c_str() || !std::isfinite(value) || (*end && !std::strchr(" \t\r\n,", *end)))
					{
						member.type = Type::Other;
						break;
					}
					member.numbers.push_back(value);
					at += static_cast<std::size_t>(end - rest.c_str());
				}
			}
			else
			{
				const auto start = position_;
				Skip(0);
				const std::string number(text_.substr(start, position_ - start));
				char *end = nullptr;
				member.number = std::strtod(number.c_str(), &end);
				if (end && *end == '\0' && std::isfinite(member.number))
				{
					member.type = Type::Number;
				}
			}
			members_.emplace(key, std::move(member));
		} while (Take(','));
		Require(Take('}'), owner_ + ": malformed extras");
		End();
	}

	std::optional<std::size_t> Choice(const std::string &key, std::initializer_list<const char *> values)
	{
		const auto found = members_.find(key);
		if (found == members_.end())
		{
			return std::nullopt;
		}
		found->second.used = true;
		std::string allowed;
		std::size_t index = 0;
		for (const auto *value : values)
		{
			if (found->second.type == Type::Text && found->second.text == value)
			{
				return index;
			}
			allowed += (index++ ? ", \"" : "\"") + std::string(value) + '"';
		}
		throw Error(owner_ + ": " + key + " must be one of " + allowed);
	}

	bool Flag(const std::string &key)
	{
		const auto found = members_.find(key);
		if (found == members_.end())
		{
			return false;
		}
		found->second.used = true;
		Require(found->second.type == Type::Flag, owner_ + ": " + key + " must be true or false");
		return found->second.flag;
	}

	std::optional<std::uint64_t> Integer(const std::string &key)
	{
		const auto found = members_.find(key);
		if (found == members_.end())
		{
			return std::nullopt;
		}
		found->second.used = true;
		const auto value = found->second.number;
		Require(found->second.type == Type::Number && value >= 0 && value <= 4294967295.0 && std::floor(value) == value,
			owner_ + ": " + key + " must be a non-negative integer");
		return static_cast<std::uint64_t>(value);
	}

	std::optional<double> Real(const std::string &key)
	{
		const auto found = members_.find(key);
		if (found == members_.end())
		{
			return std::nullopt;
		}
		found->second.used = true;
		Require(found->second.type == Type::Number, owner_ + ": " + key + " must be a number");
		return found->second.number;
	}

	// A flat array of finite numbers whose length is a multiple of group.
	std::optional<std::vector<double>> Numbers(const std::string &key, std::size_t group)
	{
		const auto found = members_.find(key);
		if (found == members_.end())
		{
			return std::nullopt;
		}
		found->second.used = true;
		Require(found->second.type == Type::Numbers && found->second.numbers.size() % group == 0,
			owner_ + ": " + key + " must be an array of numbers in groups of " + std::to_string(group));
		return found->second.numbers;
	}

	// Misspelled or misplaced engine properties must not be silently ignored.
	void Finish(const std::string &context) const
	{
		for (const auto &member : members_)
		{
			Require(member.second.used, owner_ + ": " + member.first + " is not a " + context);
		}
	}

private:
	enum class Type { Other, Text, Flag, Number, Numbers };
	struct Member
	{
		Type type = Type::Other;
		std::string text;
		double number = 0;
		std::vector<double> numbers;
		bool flag = false;
		bool used = false;
	};

	void Space()
	{
		while (position_ < text_.size() && std::strchr(" \t\r\n", text_[position_]))
		{
			++position_;
		}
	}
	char Peek() const
	{
		return position_ < text_.size() ? text_[position_] : '\0';
	}
	bool Take(char expected)
	{
		Space();
		if (Peek() != expected)
		{
			return false;
		}
		++position_;
		return true;
	}
	bool Literal(std::string_view literal)
	{
		if (text_.substr(position_, literal.size()) != literal)
		{
			return false;
		}
		position_ += literal.size();
		return true;
	}
	void End()
	{
		Space();
		Require(position_ == text_.size(), owner_ + ": malformed extras");
	}
	std::string String()
	{
		Require(Take('"'), owner_ + ": malformed extras");
		std::string result;
		for (;;)
		{
			Require(position_ < text_.size(), owner_ + ": unterminated extras string");
			const char c = text_[position_++];
			if (c == '"')
			{
				return result;
			}
			if (c != '\\')
			{
				result += c;
				continue;
			}
			Require(position_ < text_.size(), owner_ + ": unterminated extras string");
			const char escaped = text_[position_++];
			switch (escaped)
			{
			case '"': case '\\': case '/': result += escaped; break;
			case 'b': result += '\b'; break;
			case 'f': result += '\f'; break;
			case 'n': result += '\n'; break;
			case 'r': result += '\r'; break;
			case 't': result += '\t'; break;
			case 'u':
			{
				// Engine keys and values are ASCII; other code points never match them.
				const auto digits = text_.substr(position_, 4);
				Require(digits.size() == 4 && digits.find_first_not_of("0123456789abcdefABCDEF") == std::string_view::npos,
					owner_ + ": malformed extras escape");
				const auto code = std::stoul(std::string(digits), nullptr, 16);
				position_ += 4;
				result += code < 0x80 ? static_cast<char>(code) : '\x7f';
				break;
			}
			default: throw Error(owner_ + ": malformed extras escape");
			}
		}
	}
	void Skip(unsigned depth)
	{
		Require(depth < 64, owner_ + ": extras nest too deeply");
		Space();
		const char c = Peek();
		if (c == '"')
		{
			String();
		}
		else if (c == '{' || c == '[')
		{
			++position_;
			const char close = c == '{' ? '}' : ']';
			if (Take(close))
			{
				return;
			}
			do
			{
				if (c == '{')
				{
					String();
					Require(Take(':'), owner_ + ": malformed extras");
				}
				Skip(depth + 1);
			} while (Take(','));
			Require(Take(close), owner_ + ": malformed extras");
		}
		else
		{
			const auto start = position_;
			while (position_ < text_.size() && std::strchr("+-.0123456789eEtruefalsn", text_[position_]))
			{
				++position_;
			}
			Require(position_ > start, owner_ + ": malformed extras");
		}
	}

	std::string owner_;
	std::string_view text_;
	std::size_t position_ = 0;
	std::map<std::string, Member> members_;
};

// Collision, water, ice and draw order, as the ASE material scripts pass:,
// orgwater:, ice:, render_latter: and wall: select them for classic stages.
void ApplySurface(Material &material, Extras &extras)
{
	const auto collision = extras.Choice("priston_collision", {"solid", "none"});
	const auto surface = extras.Choice("priston_surface", {"ground", "ice", "water"});
	const auto render = extras.Choice("priston_render", {"normal", "late", "hidden"});
	extras.Finish("material property");
	const auto owner = "GLB material '" + material.name + "': ";
	const bool passable = collision == std::size_t{1};
	if (surface == std::size_t{2})
	{
		Require(collision != std::size_t{0}, owner + "a water surface cannot be solid");
		material.surfaceFlags = SurfaceWater;
	}
	else if (passable)
	{
		material.surfaceFlags &= ~SurfaceSolid;
	}
	if (surface == std::size_t{1})
	{
		Require(!passable, owner + "an ice surface must be solid");
		material.surfaceFlags |= SurfaceIce;
	}
	if (render == std::size_t{1})
	{
		material.surfaceFlags |= SurfaceRenderLatter;
	}
	else if (render == std::size_t{2})
	{
		Require((material.surfaceFlags & SurfaceSolid) != 0, owner + "a hidden surface must be solid");
		material.renderFlags |= RenderHidden;
	}
}

struct ImportBudget
{
	const Limits &limits;
	std::uint64_t used = 0;

	void Consume(std::uint64_t count, std::size_t stride)
	{
		Require(count <= limits.elements && count <= (limits.allocationBytes - used) / stride, "GLB import exceeds memory or element budget");
		used += count * stride;
	}
};

void *Allocate(void *context, cgltf_size size)
{
	auto &budget = *static_cast<ImportBudget *>(context);
	if (size > budget.limits.allocationBytes - budget.used)
	{
		return nullptr;
	}
	void *memory = std::malloc(size);
	if (memory)
	{
		budget.used += size;
	}
	return memory;
}

void Release(void *, void *memory)
{
	std::free(memory);
}

std::vector<float> Values(const cgltf_accessor *accessor, cgltf_type type, ImportBudget &budget)
{
	Require(accessor && accessor->type == type, "GLB accessor has an unexpected type");
	const auto components = cgltf_num_components(type);
	budget.Consume(accessor->count, components * sizeof(float));
	std::vector<float> values(accessor->count * components);
	Require(cgltf_accessor_unpack_floats(accessor, values.data(), values.size()) == values.size(), "Cannot unpack GLB accessor");
	for (const auto value : values)
	{
		Require(std::isfinite(value), "Non-finite GLB accessor value");
	}
	return values;
}

const cgltf_accessor *Attribute(const cgltf_primitive &primitive, cgltf_attribute_type type, int set = 0)
{
	for (cgltf_size i = 0; i < primitive.attributes_count; ++i)
	{
		const auto &attribute = primitive.attributes[i];
		if (attribute.type == type && attribute.index == set)
		{
			return attribute.data;
		}
	}
	return nullptr;
}

Vec3 Vector3(const float *values)
{
	return {values[0], values[1], values[2]};
}

Vec4 Vector4(const float *values)
{
	return {values[0], values[1], values[2], values[3]};
}

Matrix Matrix4(const float *values)
{
	Matrix result;
	std::copy(values, values + 16, result.values.begin());
	return result;
}

std::string Name(const char *name, const char *prefix, std::size_t index)
{
	return name ? name : std::string(prefix) + std::to_string(index);
}

void CheckExtensions(const cgltf_data &data)
{
	for (cgltf_size i = 0; i < data.extensions_used_count; ++i)
	{
		const std::string extension = data.extensions_used[i];
		Require(extension == "KHR_texture_transform" || extension == "KHR_materials_unlit"
			|| extension == "KHR_materials_emissive_strength" || extension == "KHR_mesh_quantization"
			|| extension == "KHR_lights_punctual" || extension == "KHR_materials_clearcoat"
			|| extension == "KHR_materials_sheen" || extension == "KHR_materials_diffuse_transmission",
			"Unsupported GLB extension (export without it): " + extension);
	}
}

void ImportMaterials(const cgltf_data &data, Asset &asset, ImportBudget &budget)
{
	// A single image may be used in both color and data roles. Keep those GPU
	// interpretations distinct; content-addressed publication still shares the PNG.
	std::map<std::pair<const cgltf_image *, ColorSpace>, Index> images;
	const auto bind = [&](Material &material, const cgltf_texture_view &view, TextureSemantic semantic, ColorSpace colorSpace, std::uint32_t channel = 0)
	{
		if (!view.texture)
		{
			return;
		}
		const auto *image = view.texture->image;
		Require(image && image->buffer_view && !image->uri, "GLB texture must be embedded as PNG or JPEG");
		Require(image->mime_type && (std::strcmp(image->mime_type, "image/png") == 0 || std::strcmp(image->mime_type, "image/jpeg") == 0), "Unsupported GLB image encoding");
		const auto key = std::make_pair(image, colorSpace);
		auto found = images.find(key);
		if (found == images.end())
		{
			const auto *bytes = cgltf_buffer_view_data(image->buffer_view);
			Require(bytes != nullptr, "GLB image buffer is missing");
			budget.Consume(image->buffer_view->size, 1);
			Texture texture;
			texture.path = Name(image->name, "embedded_", asset.textures.size());
			texture.colorSpace = colorSpace;
			texture.encodedImage.assign(bytes, bytes + image->buffer_view->size);
			found = images.emplace(key, asset.textures.size()).first;
			asset.textures.push_back(std::move(texture));
		}
		TextureBinding binding;
		binding.texture = found->second;
		binding.semantic = semantic;
		binding.channel = channel;
		Require(view.texcoord >= 0, "Negative GLB UV set");
		binding.uvSet = static_cast<Index>(view.texcoord);
		if (view.has_transform)
		{
			binding.offset = {view.transform.offset[0], view.transform.offset[1]};
			binding.scale = {view.transform.scale[0], view.transform.scale[1]};
			binding.rotation = view.transform.rotation;
			if (view.transform.has_texcoord)
			{
				Require(view.transform.texcoord >= 0, "Negative transformed GLB UV set");
				binding.uvSet = static_cast<Index>(view.transform.texcoord);
			}
		}
		if (const auto *sampler = view.texture->sampler)
		{
			binding.wrapS = sampler->wrap_s;
			binding.wrapT = sampler->wrap_t;
			binding.minFilter = sampler->min_filter ? sampler->min_filter : 9987;
			binding.magFilter = sampler->mag_filter ? sampler->mag_filter : 9729;
		}
		material.textures.push_back(binding);
	};
	budget.Consume(data.materials_count, sizeof(Material));
	for (cgltf_size i = 0; i < data.materials_count; ++i)
	{
		const auto &source = data.materials[i];
		Material material;
		material.name = Name(source.name, "material_", i);
		material.model = source.unlit ? MaterialModel::Unlit : MaterialModel::MetallicRoughness;
		material.baseColor = Vector4(source.pbr_metallic_roughness.base_color_factor);
		material.metallic = source.pbr_metallic_roughness.metallic_factor;
		material.roughness = source.pbr_metallic_roughness.roughness_factor;
		material.emissive = Vector3(source.emissive_factor);
		if (source.has_emissive_strength)
		{
			material.emissive = material.emissive * source.emissive_strength.emissive_strength;
		}
		material.doubleSided = source.double_sided != 0;
		material.alphaMode = AlphaMode::Opaque;
		material.alphaCutoff = source.alpha_cutoff;
		if (source.alpha_mode == cgltf_alpha_mode_mask)
		{
			material.alphaMode = AlphaMode::Mask;
			material.opacityMap = true;
		}
		else if (source.alpha_mode == cgltf_alpha_mode_blend)
		{
			material.alphaMode = AlphaMode::Blend;
			material.blend = BlendMode::Alpha;
		}
		material.normalScale = source.normal_texture.texture ? source.normal_texture.scale : 1;
		material.occlusionStrength = source.occlusion_texture.texture ? source.occlusion_texture.scale : 1;
		bind(material, source.pbr_metallic_roughness.base_color_texture, TextureSemantic::BaseColor, ColorSpace::Srgb);
		bind(material, source.pbr_metallic_roughness.metallic_roughness_texture, TextureSemantic::Roughness, ColorSpace::Linear, 1);
		bind(material, source.pbr_metallic_roughness.metallic_roughness_texture, TextureSemantic::Metallic, ColorSpace::Linear, 2);
		bind(material, source.normal_texture, TextureSemantic::Normal, ColorSpace::Linear);
		bind(material, source.occlusion_texture, TextureSemantic::Occlusion, ColorSpace::Linear, 0);
		bind(material, source.emissive_texture, TextureSemantic::Emissive, ColorSpace::Srgb);
		// Layers of a lit material; their maps read the channels the
		// extensions name.
		auto &layers = material.layers;
		Require(!source.unlit || (!source.has_clearcoat && !source.has_sheen && !source.has_diffuse_transmission),
			"GLB material '" + material.name + "' is unlit and has clearcoat, sheen or diffuse transmission");
		if (source.has_clearcoat)
		{
			layers.clearcoat = source.clearcoat.clearcoat_factor;
			layers.clearcoatRoughness = source.clearcoat.clearcoat_roughness_factor;
			if (source.clearcoat.clearcoat_normal_texture.texture)
				layers.clearcoatNormalScale = source.clearcoat.clearcoat_normal_texture.scale;
			bind(material, source.clearcoat.clearcoat_texture, TextureSemantic::Clearcoat, ColorSpace::Linear, 0);
			bind(material, source.clearcoat.clearcoat_roughness_texture, TextureSemantic::ClearcoatRoughness,
				ColorSpace::Linear, 1);
			bind(material, source.clearcoat.clearcoat_normal_texture, TextureSemantic::ClearcoatNormal, ColorSpace::Linear);
		}
		if (source.has_sheen)
		{
			layers.sheenColor = Vector3(source.sheen.sheen_color_factor);
			layers.sheenRoughness = source.sheen.sheen_roughness_factor;
			bind(material, source.sheen.sheen_color_texture, TextureSemantic::SheenColor, ColorSpace::Srgb);
			bind(material, source.sheen.sheen_roughness_texture, TextureSemantic::SheenRoughness, ColorSpace::Linear, 3);
		}
		if (source.has_diffuse_transmission)
		{
			layers.diffuseTransmission = source.diffuse_transmission.diffuse_transmission_factor;
			layers.diffuseTransmissionColor = Vector3(source.diffuse_transmission.diffuse_transmission_color_factor);
			bind(material, source.diffuse_transmission.diffuse_transmission_texture, TextureSemantic::DiffuseTransmission,
				ColorSpace::Linear, 3);
			bind(material, source.diffuse_transmission.diffuse_transmission_color_texture,
				TextureSemantic::DiffuseTransmissionColor, ColorSpace::Srgb);
		}
		Extras extras(data, source.extras, "GLB material '" + material.name + "'");
		// Subsurface scattering has no ratified glTF extension: the light each
		// channel carries around the terminator, as linear RGB in [0, 1].
		if (const auto subsurface = extras.Numbers("priston_subsurface", 3))
		{
			Require(subsurface->size() == 3 && !source.unlit,
				"GLB material '" + material.name + "': priston_subsurface needs three values on a lit material");
			layers.subsurface = {(*subsurface)[0], (*subsurface)[1], (*subsurface)[2]};
		}
		// Baked light has no glTF slot: a material names its lightmap texture.
		if (const auto lightmap = extras.Integer("priston_lightmap"))
		{
			Require(*lightmap < data.textures_count, "GLB material '" + material.name + "': priston_lightmap names a missing texture");
			cgltf_texture_view view{};
			view.texture = &data.textures[*lightmap];
			view.texcoord = static_cast<cgltf_int>(extras.Integer("priston_lightmap_texcoord").value_or(1));
			view.scale = 1;
			bind(material, view, TextureSemantic::Lightmap, ColorSpace::Srgb);
		}
		else
		{
			Require(!extras.Integer("priston_lightmap_texcoord"), "GLB material '" + material.name + "': priston_lightmap_texcoord needs priston_lightmap");
		}
		// Height has no glTF slot either. It is read through the base color's
		// coordinates and transform, which parallax then displaces.
		if (const auto height = extras.Integer("priston_height"))
		{
			Require(*height < data.textures_count, "GLB material '" + material.name + "': priston_height names a missing texture");
			const auto depth = extras.Real("priston_height_scale");
			Require(depth && *depth > 0, "GLB material '" + material.name + "': priston_height needs a positive priston_height_scale");
			const auto channel = extras.Integer("priston_height_channel").value_or(0);
			Require(channel < 4, "GLB material '" + material.name + "': priston_height_channel must be 0..3");
			auto view = source.pbr_metallic_roughness.base_color_texture;
			view.texture = &data.textures[*height];
			view.scale = 1;
			bind(material, view, TextureSemantic::Height, ColorSpace::Linear, static_cast<std::uint32_t>(channel));
			material.heightScale = *depth;
		}
		else
		{
			Require(!extras.Real("priston_height_scale") && !extras.Integer("priston_height_channel"),
				"GLB material '" + material.name + "': priston_height_scale and priston_height_channel need priston_height");
		}
		ApplySurface(material, extras);
		asset.materials.push_back(std::move(material));
	}
}

double Determinant3(const float *m)
{
	return m[0] * (double(m[5]) * m[10] - double(m[6]) * m[9]) -
		m[4] * (double(m[1]) * m[10] - double(m[2]) * m[9]) +
		m[8] * (double(m[1]) * m[6] - double(m[2]) * m[5]);
}

// A skinned mesh ignores its node; its first joint's bind places it.
double PlacementDeterminant(const cgltf_node &node)
{
	float matrix[16];
	if (node.skin && node.skin->joints_count)
	{
		cgltf_node_transform_world(node.skin->joints[0], matrix);
		double determinant = Determinant3(matrix);
		if (node.skin->inverse_bind_matrices)
		{
			Require(cgltf_accessor_read_float(node.skin->inverse_bind_matrices, 0, matrix, 16), "Cannot read GLB inverse-bind matrix");
			determinant *= Determinant3(matrix);
		}
		return determinant;
	}
	cgltf_node_transform_world(&node, matrix);
	return Determinant3(matrix);
}

// KHR_lights_punctual point lights are the stage's dynamic lamps, as ASE
// light objects named dynamic:, night:, lens: and obj: are for classic stages.
void ImportLamps(const cgltf_data &data, const std::vector<bool> &active, Asset &asset)
{
	std::vector<bool> animated(data.nodes_count);
	for (cgltf_size i = 0; i < data.animations_count; ++i)
	{
		for (cgltf_size channel = 0; channel < data.animations[i].channels_count; ++channel)
		{
			animated[static_cast<std::size_t>(data.animations[i].channels[channel].target_node - data.nodes)] = true;
		}
	}
	for (cgltf_size i = 0; i < data.nodes_count; ++i)
	{
		const auto &node = data.nodes[i];
		if (!active[i] || !node.light)
		{
			continue;
		}
		Light light;
		light.name = Name(node.name, "node_", i);
		const auto owner = "GLB lamp '" + light.name + "'";
		Extras extras(data, node.extras, owner);
		light.flags = LightDynamic;
		if (extras.Flag("priston_lamp_night"))
		{
			light.flags |= LightNight;
		}
		if (extras.Flag("priston_lamp_flare"))
		{
			light.flags |= LightLens;
		}
		if (extras.Flag("priston_lamp_baked"))
		{
			light.flags |= LightObject;
		}
		if (extras.Flag("priston_lamp_pulse"))
		{
			light.flags |= LightPulse;
		}
		// glTF's intensity is candela; without the flag it is the classic
		// multiplier, 1.0 per channel being the full lamp byte 255.
		if (extras.Flag("priston_lamp_photometric"))
		{
			light.flags |= LightPhotometric;
		}
		// Blender has no light range and drops it on export; the custom
		// property survives and takes precedence.
		const auto authoredRange = extras.Real("priston_lamp_range");
		const auto radius = extras.Real("priston_lamp_radius");
		extras.Finish("lamp property");
		const auto &source = *node.light;
		const double range = authoredRange.value_or(source.range);
		Require(source.type == cgltf_light_type_point, owner + " must be a point light");
		Require(range > 0 && std::isfinite(range) && std::isfinite(source.intensity), owner + " needs a finite range");
		Require(!radius || (std::isfinite(*radius) && *radius >= 0 && *radius < range),
			owner + " needs a priston_lamp_radius from zero to below its range");
		light.radius = radius.value_or(0.0);
		for (const auto *parent = &node; parent; parent = parent->parent)
		{
			Require(!animated[static_cast<std::size_t>(parent - data.nodes)], owner + " is animated; stage lamps are static");
		}
		float world[16];
		cgltf_node_transform_world(&node, world);
		light.position = {world[12], world[13], world[14]};
		light.color = Vector3(source.color) * source.intensity;
		light.range = range / 256;
		asset.lights.push_back(std::move(light));
	}
}

std::vector<std::vector<Index>> ImportSkins(const cgltf_data &data, Asset &asset, ImportBudget &budget)
{
	std::vector<std::vector<Index>> skins(data.skins_count);
	std::vector<std::vector<float>> binds(data.skins_count);
	// A node bound with one inverse bind by every skin that uses it is the joint
	// itself, as in native assets.
	std::map<Index, std::optional<Matrix>> shared;
	for (cgltf_size i = 0; i < data.skins_count; ++i)
	{
		const auto &source = data.skins[i];
		if (source.inverse_bind_matrices)
		{
			Require(source.inverse_bind_matrices->count == source.joints_count, "GLB inverse-bind count differs from joint count");
			binds[i] = Values(source.inverse_bind_matrices, cgltf_type_mat4, budget);
		}
		for (cgltf_size joint = 0; joint < source.joints_count; ++joint)
		{
			const auto node = static_cast<Index>(source.joints[joint] - data.nodes);
			const auto bind = binds[i].empty() ? Matrix{} : Matrix4(binds[i].data() + joint * 16);
			const auto found = shared.emplace(node, bind);
			if (!found.second && found.first->second && found.first->second->values != bind.values)
			{
				found.first->second.reset();
			}
		}
	}
	for (const auto &entry : shared)
	{
		if (entry.second)
		{
			asset.nodes[entry.first].joint = true;
			asset.nodes[entry.first].inverseBind = *entry.second;
		}
	}
	for (cgltf_size i = 0; i < data.skins_count; ++i)
	{
		const auto &source = data.skins[i];
		const auto &matrices = binds[i];
		budget.Consume(source.joints_count, sizeof(Node) + sizeof(Index));
		for (cgltf_size joint = 0; joint < source.joints_count; ++joint)
		{
			const auto node = static_cast<Index>(source.joints[joint] - data.nodes);
			if (shared.at(node))
			{
				skins[i].push_back(node);
				continue;
			}
			// glTF stores inverse binds per skin, not per hierarchy node. An identity
			// child preserves distinct binds when several skins share animated joints.
			Node binding;
			binding.name = "skin_" + std::to_string(i) + "_joint_" + std::to_string(joint);
			binding.parent = static_cast<Index>(source.joints[joint] - data.nodes);
			binding.joint = true;
			if (!matrices.empty())
			{
				binding.inverseBind = Matrix4(matrices.data() + joint * 16);
			}
			skins[i].push_back(asset.nodes.size());
			asset.nodes.push_back(std::move(binding));
		}
	}
	return skins;
}

void ImportWeights(const cgltf_primitive &primitive, const std::vector<Index> &joints, Mesh &mesh, ImportBudget &budget)
{
	std::map<int, std::pair<std::vector<float>, std::vector<float>>> sets;
	for (cgltf_size i = 0; i < primitive.attributes_count; ++i)
	{
		const auto &attribute = primitive.attributes[i];
		if (attribute.type != cgltf_attribute_type_joints)
		{
			continue;
		}
		const auto *weights = Attribute(primitive, cgltf_attribute_type_weights, attribute.index);
		Require(weights && weights->count == mesh.positions.size() && attribute.data->count == mesh.positions.size(), "Incomplete GLB skin attributes");
		sets.emplace(attribute.index, std::make_pair(Values(attribute.data, cgltf_type_vec4, budget), Values(weights, cgltf_type_vec4, budget)));
	}
	Require(!sets.empty(), "Skinned GLB mesh has no JOINTS/WEIGHTS attributes");
	budget.Consume(mesh.positions.size(), sizeof(InfluenceRange) + 4 * sets.size() * sizeof(Influence));
	mesh.skin.reserve(mesh.positions.size());
	for (std::size_t vertex = 0; vertex < mesh.positions.size(); ++vertex)
	{
		InfluenceRange range{mesh.influences.size(), 0};
		double total = 0;
		for (const auto &set : sets)
		{
			for (std::size_t component = 0; component < 4; ++component)
			{
				const auto offset = vertex * 4 + component;
				const double joint = set.second.first[offset];
				const double weight = set.second.second[offset];
				Require(joint >= 0 && joint < static_cast<double>(joints.size()) && std::floor(joint) == joint && weight >= 0, "Invalid GLB skin influence");
				if (weight > 0)
				{
					mesh.influences.push_back({joints[static_cast<std::size_t>(joint)], weight});
					total += weight;
				}
			}
		}
		Require(total > 0, "GLB vertex has zero total skin weight");
		range.count = mesh.influences.size() - range.first;
		for (Index index = range.first; index < mesh.influences.size(); ++index)
		{
			mesh.influences[index].weight /= total;
		}
		mesh.skin.push_back(range);
	}
}

Mesh ImportMesh(const cgltf_primitive &source, Index node, Index material, ImportBudget &budget)
{
	Require(source.type == cgltf_primitive_type_triangles && source.targets_count == 0 && !source.has_draco_mesh_compression,
		"GLB requires triangle primitives without morph targets or Draco compression");
	Mesh mesh;
	mesh.node = node;
	const auto *positions = Attribute(source, cgltf_attribute_type_position);
	const auto values = Values(positions, cgltf_type_vec3, budget);
	budget.Consume(positions->count, sizeof(Vec3));
	for (std::size_t i = 0; i < values.size(); i += 3)
	{
		mesh.positions.push_back(Vector3(values.data() + i));
	}
	for (cgltf_size i = 0; i < source.attributes_count; ++i)
	{
		const auto &attribute = source.attributes[i];
		Require(attribute.data->count == positions->count, "GLB attribute lengths differ");
		if (attribute.type == cgltf_attribute_type_normal)
		{
			const auto stream = Values(attribute.data, cgltf_type_vec3, budget);
			budget.Consume(positions->count, sizeof(Vec3));
			for (std::size_t j = 0; j < stream.size(); j += 3)
			{
				mesh.normals.push_back(Normalize(Vector3(stream.data() + j)));
			}
		}
		else if (attribute.type == cgltf_attribute_type_tangent)
		{
			const auto stream = Values(attribute.data, cgltf_type_vec4, budget);
			budget.Consume(positions->count, sizeof(Vec4));
			for (std::size_t j = 0; j < stream.size(); j += 4)
			{
				mesh.tangents.push_back(Vector4(stream.data() + j));
			}
		}
		else if (attribute.type == cgltf_attribute_type_texcoord)
		{
			Require(attribute.index >= 0 && static_cast<std::uint64_t>(attribute.index) < budget.limits.elements, "GLB UV set exceeds limits");
			const auto set = static_cast<std::size_t>(attribute.index);
			if (set >= mesh.uvSets.size())
			{
				budget.Consume(set + 1 - mesh.uvSets.size(), sizeof(std::vector<Vec2>));
				mesh.uvSets.resize(set + 1);
			}
			const auto stream = Values(attribute.data, cgltf_type_vec2, budget);
			budget.Consume(positions->count, sizeof(Vec2));
			for (std::size_t j = 0; j < stream.size(); j += 2)
			{
				mesh.uvSets[set].push_back({stream[j], stream[j + 1]});
			}
		}
		else if (attribute.type == cgltf_attribute_type_color)
		{
			Require(attribute.index == 0 && (attribute.data->type == cgltf_type_vec3 || attribute.data->type == cgltf_type_vec4), "Unsupported GLB vertex-color set");
			const auto stream = Values(attribute.data, attribute.data->type, budget);
			const auto stride = cgltf_num_components(attribute.data->type);
			budget.Consume(positions->count, sizeof(Vec4));
			for (std::size_t j = 0; j < stream.size(); j += stride)
			{
				mesh.colors.push_back({stream[j], stream[j + 1], stream[j + 2], stride == 4 ? stream[j + 3] : 1.0});
			}
		}
	}
	const auto count = source.indices ? source.indices->count : positions->count;
	budget.Consume(count, sizeof(Index));
	mesh.indices.resize(count);
	if (source.indices)
	{
		Require(!source.indices->is_sparse, "Sparse triangle indices are not supported; expand them on export");
		for (cgltf_size i = 0; i < count; ++i)
		{
			mesh.indices[i] = cgltf_accessor_read_index(source.indices, i);
		}
	}
	else
	{
		for (Index i = 0; i < count; ++i)
		{
			mesh.indices[i] = i;
		}
	}
	mesh.primitives.push_back({0, count, material});
	return mesh;
}

void ImportAnimations(const cgltf_data &data, Asset &asset, ImportBudget &budget)
{
	for (cgltf_size i = 0; i < data.animations_count; ++i)
	{
		const auto &source = data.animations[i];
		AnimationClip clip;
		clip.name = Name(source.name, "animation_", i);
		std::map<Index, std::size_t> tracks;
		std::vector<NodeTrack> pending;
		for (cgltf_size channel = 0; channel < source.channels_count; ++channel)
		{
			const auto &input = source.channels[channel];
			Require(input.target_node && input.sampler && input.target_path != cgltf_animation_path_type_weights, "Unsupported GLB animation target");
			Require(!input.target_node->has_matrix, "Animated GLB nodes must use TRS transforms");
			const auto node = static_cast<Index>(input.target_node - data.nodes);
			auto found = tracks.find(node);
			if (found == tracks.end())
			{
				NodeTrack track;
				track.node = node;
				track.constant = true;
				track.rest.translation = Vector3(input.target_node->translation);
				track.rest.scale = Vector3(input.target_node->scale);
				const auto *rotation = input.target_node->rotation;
				track.rest.rotation = {rotation[0], rotation[1], rotation[2], rotation[3]};
				found = tracks.emplace(node, pending.size()).first;
				pending.push_back(std::move(track));
			}
			auto &track = pending[found->second];
			const auto &sampler = *input.sampler;
			const bool cubic = sampler.interpolation == cgltf_interpolation_type_cubic_spline;
			Interpolation interpolation = Interpolation::Linear;
			if (cubic)
			{
				interpolation = Interpolation::CubicSpline;
			}
			else if (sampler.interpolation == cgltf_interpolation_type_step)
			{
				interpolation = Interpolation::Step;
			}
			const bool rotation = input.target_path == cgltf_animation_path_type_rotation;
			const auto stored = Values(sampler.input, cgltf_type_scalar, budget);
			// glTF times are float32 seconds of the game's 4800-tick clock. A key
			// within float rounding of a tick is that tick, so durations measured in
			// ticks (ceil(duration * 4800)) do not gain one from rounding.
			std::vector<double> times(stored.begin(), stored.end());
			for (std::size_t key = 0; key < times.size(); ++key)
			{
				const double ticks = times[key] * 4800;
				const double nearest = std::round(ticks);
				const double snapped = nearest / 4800;
				if (std::abs(ticks - nearest) <= std::max(1e-3, std::abs(ticks) * 2.4e-7) &&
					(key == 0 || snapped > times[key - 1]))
				{
					times[key] = snapped;
				}
			}
			const auto output = Values(sampler.output, rotation ? cgltf_type_vec4 : cgltf_type_vec3, budget);
			const std::size_t components = rotation ? 4 : 3;
			Require(!times.empty() && sampler.output->count == times.size() * (cubic ? 3 : 1), "GLB animation key counts differ");
			clip.duration = std::max(clip.duration, static_cast<double>(times.back()));
			budget.Consume(times.size(), rotation ? sizeof(RotationKey) : sizeof(VectorKey));
			if (cubic) budget.Consume(times.size(), rotation ? sizeof(RotationTangents) : sizeof(VectorTangents));
			for (std::size_t key = 0; key < times.size(); ++key)
			{
				Require(times[key] >= 0 && (key == 0 || times[key] > times[key - 1]), "GLB animation times must increase");
				const auto offset = key * components * (cubic ? 3 : 1);
				const auto *value = output.data() + offset + (cubic ? components : 0);
				if (rotation)
				{
					track.rotations.push_back({times[key], Normalize(Quaternion{value[0], value[1], value[2], value[3]})});
					if (cubic) track.rotationTangents.push_back({Vector4(output.data() + offset), Vector4(value + components)});
					track.rotationInterpolation = interpolation;
				}
				else
				{
					const VectorKey destination{times[key], Vector3(value)};
					const VectorTangents tangents{Vector3(output.data() + offset), Vector3(value + components)};
					if (input.target_path == cgltf_animation_path_type_translation)
					{
						track.translations.push_back(destination);
						if (cubic) track.translationTangents.push_back(tangents);
						track.translationInterpolation = interpolation;
					}
					else
					{
						Require(input.target_path == cgltf_animation_path_type_scale, "Unknown GLB animation channel");
						track.scales.push_back(destination);
						if (cubic) track.scaleTangents.push_back(tangents);
						track.scaleInterpolation = interpolation;
					}
				}
			}
		}
		for (auto &track : pending)
		{
			track.end = clip.duration;
			clip.tracks.push_back(std::make_shared<const NodeTrack>(std::move(track)));
		}
		asset.animations.push_back(std::move(clip));
	}
}

Mesh MergePrimitives(std::vector<Mesh> parts, Index node, const std::string &name, ImportBudget &budget)
{
	if (parts.size() == 1)
	{
		parts.front().name = name;
		return std::move(parts.front());
	}
	Mesh result;
	result.name = name;
	result.node = node;
	bool colors = false, tangents = false;
	std::size_t uvSets = 0;
	std::uint64_t vertices = 0;
	for (const auto &part : parts)
	{
		colors = colors || !part.colors.empty();
		tangents = tangents || !part.tangents.empty();
		uvSets = std::max(uvSets, part.uvSets.size());
		vertices += part.positions.size();
	}
	budget.Consume(vertices, sizeof(Vec3) * 2 + sizeof(Vec4) * 2 + uvSets * sizeof(Vec2) + sizeof(InfluenceRange));
	result.uvSets.resize(uvSets);
	for (auto &part : parts)
	{
		const auto base = static_cast<Index>(result.positions.size());
		const auto count = part.positions.size();
		const auto first = static_cast<Index>(result.indices.size());
		for (const auto index : part.indices)
		{
			result.indices.push_back(base + index);
		}
		result.primitives.push_back({first, static_cast<Index>(part.indices.size()), part.primitives.front().material});
		result.positions.insert(result.positions.end(), part.positions.begin(), part.positions.end());
		result.normals.insert(result.normals.end(), part.normals.begin(), part.normals.end());
		if (colors)
		{
			if (part.colors.empty()) result.colors.insert(result.colors.end(), count, Vec4{1, 1, 1, 1});
			else result.colors.insert(result.colors.end(), part.colors.begin(), part.colors.end());
		}
		if (tangents)
		{
			if (part.tangents.empty()) result.tangents.insert(result.tangents.end(), count, Vec4{1, 0, 0, 1});
			else result.tangents.insert(result.tangents.end(), part.tangents.begin(), part.tangents.end());
		}
		for (std::size_t set = 0; set < uvSets; ++set)
		{
			if (set < part.uvSets.size()) result.uvSets[set].insert(result.uvSets[set].end(), part.uvSets[set].begin(), part.uvSets[set].end());
			else result.uvSets[set].insert(result.uvSets[set].end(), count, Vec2{});
		}
		const auto influenceBase = static_cast<Index>(result.influences.size());
		for (auto range : part.skin)
		{
			range.first += influenceBase;
			result.skin.push_back(range);
		}
		result.influences.insert(result.influences.end(), part.influences.begin(), part.influences.end());
	}
	return result;
}

// Asset data that has no glTF slot: the motion intervals that INX MotionFrame
// selectors address, the authored collision/minimap bounds and the prop anchor.
void ImportSceneExtras(const cgltf_data &data, const cgltf_scene &scene, Asset &asset)
{
	Extras extras(data, scene.extras, "GLB scene");
	if (const auto ranges = extras.Numbers("priston_motion_ranges", 2))
	{
		for (std::size_t i = 0; i < ranges->size(); i += 2)
		{
			Require((*ranges)[i] >= 0 && (*ranges)[i + 1] >= (*ranges)[i], "GLB scene: priston_motion_ranges must be increasing [start, end] pairs");
			asset.sourceMotionRanges.push_back({(*ranges)[i], (*ranges)[i + 1]});
		}
	}
	if (const auto bounds = extras.Numbers("priston_bounds", 6))
	{
		Require(bounds->size() == 6, "GLB scene: priston_bounds must be [min x, y, z, max x, y, z]");
		asset.authoredBounds.empty = false;
		asset.authoredBounds.minimum = {(*bounds)[0], (*bounds)[1], (*bounds)[2]};
		asset.authoredBounds.maximum = {(*bounds)[3], (*bounds)[4], (*bounds)[5]};
		Require(asset.authoredBounds.minimum.x <= asset.authoredBounds.maximum.x &&
			asset.authoredBounds.minimum.y <= asset.authoredBounds.maximum.y &&
			asset.authoredBounds.minimum.z <= asset.authoredBounds.maximum.z, "GLB scene: priston_bounds minimum exceeds maximum");
	}
	if (const auto pivot = extras.Numbers("priston_pivot", 3))
	{
		Require(pivot->size() == 3, "GLB scene: priston_pivot must be [x, y, z]");
		asset.hasAuthoredPivot = true;
		asset.authoredPivot = {(*pivot)[0], (*pivot)[1], (*pivot)[2]};
	}
	extras.Finish("scene property");
}

// glTF is right-handed; the game world is its mirror image across Z, as the
// original ASE import mirrors 3ds Max. Reflecting every coordinate here makes a
// GLB look in the game exactly as it looks in Blender or any glTF viewer.
void MirrorZ(Asset &asset)
{
	const auto matrix = [](Matrix &value) {
		for (std::size_t row = 0; row < 4; ++row)
			for (std::size_t column = 0; column < 4; ++column)
				if ((row == 2) != (column == 2)) value(row, column) = -value(row, column);
	};
	const auto vector = [](auto &value) { value.z = -value.z; };
	const auto rotation = [](Quaternion &value) { value.x = -value.x; value.y = -value.y; };
	for (auto &node : asset.nodes)
	{
		matrix(node.local);
		matrix(node.inverseBind);
	}
	for (auto &mesh : asset.meshes)
	{
		for (auto &position : mesh.positions) vector(position);
		for (auto &normal : mesh.normals) vector(normal);
		for (auto &tangent : mesh.tangents)
		{
			tangent.z = -tangent.z;
			tangent.w = -tangent.w;
		}
		for (auto &lighting : mesh.lightingVectors) vector(lighting);
		for (auto &plane : mesh.collisionNormals) vector(plane);
	}
	for (auto &clip : asset.animations)
	{
		for (auto &entry : clip.tracks)
		{
			auto track = std::make_shared<NodeTrack>(*entry);
			vector(track->rest.translation);
			rotation(track->rest.rotation);
			matrix(track->restRotation);
			for (auto &key : track->translations) vector(key.value);
			for (auto &tangents : track->translationTangents)
			{
				vector(tangents.in);
				vector(tangents.out);
			}
			for (auto &key : track->rotations) rotation(key.value);
			for (auto &tangents : track->rotationTangents)
			{
				tangents.in.x = -tangents.in.x; tangents.in.y = -tangents.in.y;
				tangents.out.x = -tangents.out.x; tangents.out.y = -tangents.out.y;
			}
			entry = std::move(track);
		}
	}
	for (auto &light : asset.lights) vector(light.position);
	if (!asset.authoredBounds.empty)
	{
		const auto low = -asset.authoredBounds.maximum.z;
		asset.authoredBounds.maximum.z = -asset.authoredBounds.minimum.z;
		asset.authoredBounds.minimum.z = low;
	}
	vector(asset.authoredPivot);
}

void GenerateFlatNormals(Mesh &mesh, ImportBudget &budget)
{
	// glTF specifies flat normals when NORMAL is absent. Split shared corners
	// at hard edges instead of smoothing across unrelated polygon faces.
	Require(mesh.indices.size() % 3 == 0, "GLB triangle index count is invalid");
	budget.Consume(mesh.positions.size(), sizeof(Vec3) + 1);
	mesh.normals.resize(mesh.positions.size());
	std::vector<bool> assigned(mesh.positions.size(), false);
	for (std::size_t face = 0; face < mesh.indices.size(); face += 3)
	{
		const auto a = mesh.indices[face];
		const auto b = mesh.indices[face + 1];
		const auto c = mesh.indices[face + 2];
		Require(a < mesh.positions.size() && b < mesh.positions.size() && c < mesh.positions.size(), "GLB vertex index out of range");
		const auto normal = Normalize(Cross(mesh.positions[b] - mesh.positions[a], mesh.positions[c] - mesh.positions[a]));
		for (std::size_t corner = face; corner < face + 3; ++corner)
		{
			auto &index = mesh.indices[corner];
			if (assigned[index] && Dot(mesh.normals[index], normal) < 1 - 1e-8)
			{
				budget.Consume(1, 128 + mesh.uvSets.size() * sizeof(Vec2));
				const auto previous = index;
				index = mesh.positions.size();
				mesh.positions.push_back(mesh.positions[previous]);
				mesh.normals.push_back(normal);
				assigned.push_back(true);
				if (!mesh.colors.empty())
				{
					mesh.colors.push_back(mesh.colors[previous]);
				}
				if (!mesh.tangents.empty())
				{
					mesh.tangents.push_back(mesh.tangents[previous]);
				}
				if (!mesh.skin.empty())
				{
					mesh.skin.push_back(mesh.skin[previous]);
				}
				for (auto &uv : mesh.uvSets)
				{
					uv.push_back(uv[previous]);
				}
			}
			else
			{
				assigned[index] = true;
				mesh.normals[index] = normal;
			}
		}
	}
}
}

Asset ImportGlb(const std::vector<std::uint8_t> &bytes, const Limits &limits, ImportRole role)
{
	Require(bytes.size() <= limits.fileBytes, "GLB exceeds file budget");
	ImportBudget budget{limits};
	cgltf_options options{};
	options.type = cgltf_file_type_glb;
	options.memory = {Allocate, Release, &budget};
	cgltf_data *raw = nullptr;
	const auto parsed = cgltf_parse(&options, bytes.data(), bytes.size(), &raw);
	std::unique_ptr<cgltf_data, decltype(&cgltf_free)> data(raw, cgltf_free);
	Require(parsed == cgltf_result_success && data, "Cannot parse glTF 2.0 binary container");
	CheckExtensions(*data);
	Require(data->buffers_count == 1 && !data->buffers[0].uri && data->bin, "GLB must contain a single embedded binary buffer");
	Require(cgltf_load_buffers(&options, data.get(), nullptr) == cgltf_result_success, "Cannot load GLB binary buffer");
	Require(cgltf_validate(data.get()) == cgltf_result_success, "GLB accessors or references failed validation");
	Asset asset;
	asset.kind = role == ImportRole::Stage ? AssetKind::Stage : AssetKind::Model;
	asset.sourceRole = static_cast<std::uint32_t>(role);
	budget.Consume(data->nodes_count, sizeof(Node));
	for (cgltf_size i = 0; i < data->nodes_count; ++i)
	{
		const auto &source = data->nodes[i];
		Require(!source.has_mesh_gpu_instancing && !source.camera, "GLB importer accepts model nodes and stage lamps, not cameras/instancing extensions");
		Node node;
		node.name = Name(source.name, "node_", i);
		Require(!source.light || role == ImportRole::Stage, "GLB lamp '" + node.name + "' belongs in a stage file");
		if (!source.light)
		{
			Extras(*data, source.extras, "GLB node '" + node.name + "'").Finish("node property; surface properties belong on materials");
		}
		node.parent = source.parent ? static_cast<Index>(source.parent - data->nodes) : NoIndex;
		float matrix[16];
		cgltf_node_transform_local(&source, matrix);
		node.local = Matrix4(matrix);
		asset.nodes.push_back(std::move(node));
	}
	HierarchyOrder(asset, limits);
	const auto skins = ImportSkins(*data, asset, budget);
	ImportAnimations(*data, asset, budget);
	if (role != ImportRole::Skeleton && role != ImportRole::Talk)
	{
		ImportMaterials(*data, asset, budget);
		Index defaultMaterial = NoIndex;
		std::vector<bool> active(data->nodes_count, data->scenes_count == 0);
		std::vector<const cgltf_node *> pending;
		const auto *scene = data->scene ? data->scene : (data->scenes_count ? &data->scenes[0] : nullptr);
		if (scene)
		{
			pending.assign(scene->nodes, scene->nodes + scene->nodes_count);
		}
		while (!pending.empty())
		{
			const auto *node = pending.back();
			pending.pop_back();
			const auto index = static_cast<std::size_t>(node - data->nodes);
			if (active[index])
			{
				continue;
			}
			active[index] = true;
			for (cgltf_size i = 0; i < node->children_count; ++i)
			{
				pending.push_back(node->children[i]);
			}
		}
		for (cgltf_size i = 0; i < data->nodes_count; ++i)
		{
			const auto &node = data->nodes[i];
			if (!active[i] || !node.mesh)
			{
				continue;
			}
			std::vector<Mesh> parts;
			for (cgltf_size primitive = 0; primitive < node.mesh->primitives_count; ++primitive)
			{
				const auto &source = node.mesh->primitives[primitive];
				Index material = source.material ? static_cast<Index>(source.material - data->materials) : defaultMaterial;
				if (material == NoIndex)
				{
					Material fallback;
					fallback.name = "glTF/default";
					fallback.metallic = 1;
					fallback.doubleSided = false;
					fallback.alphaMode = AlphaMode::Opaque;
					defaultMaterial = asset.materials.size();
					material = defaultMaterial;
					asset.materials.push_back(std::move(fallback));
				}
				auto mesh = ImportMesh(source, i, material, budget);
				if (node.skin)
				{
					ImportWeights(source, skins[static_cast<std::size_t>(node.skin - data->skins)], mesh, budget);
				}
				if (mesh.normals.empty())
				{
					GenerateFlatNormals(mesh, budget);
				}
				// glTF front faces wind counter-clockwise under a positive determinant
				// of the transform that places the vertices. MirrorZ reflects them
				// into the game's clockwise front faces, as ASE imports are.
				if (PlacementDeterminant(node) < 0)
				{
					for (std::size_t corner = 0; corner + 2 < mesh.indices.size(); corner += 3)
					{
						std::swap(mesh.indices[corner + 1], mesh.indices[corner + 2]);
					}
				}
				// Normal/height mapped primitives need a tangent basis. MikkTSpace in
				// glTF space matches Blender's bake; MirrorZ carries it to the game.
				Index normalUv = NoIndex;
				for (const auto &binding : asset.materials[material].textures)
					if (binding.semantic == TextureSemantic::Normal ||
						(binding.semantic == TextureSemantic::Height && normalUv == NoIndex))
						normalUv = binding.uvSet;
				if (mesh.tangents.empty() && normalUv < mesh.uvSets.size())
				{
					GenerateTangents(mesh, normalUv);
					// glTF V grows downward while normal-map green points up the image.
					for (auto &tangent : mesh.tangents)
					{
						tangent.w = -tangent.w;
					}
				}
				parts.push_back(std::move(mesh));
			}
			// One mesh per node, one primitive per glTF primitive, named after the
			// node: native assets and INX mesh groups name meshes this way.
			if (!parts.empty())
			{
				asset.meshes.push_back(MergePrimitives(std::move(parts), i, asset.nodes[i].name, budget));
			}
		}
		for (cgltf_size i = 0; i < data->meshes_count; ++i)
		{
			Extras(*data, data->meshes[i].extras, "GLB mesh '" + Name(data->meshes[i].name, "mesh_", i) + "'")
				.Finish("mesh property; surface properties belong on materials");
		}
		ImportLamps(*data, active, asset);
	}
	const auto *scene = data->scene ? data->scene : (data->scenes_count ? &data->scenes[0] : nullptr);
	if (scene)
	{
		ImportSceneExtras(*data, *scene, asset);
	}
	MirrorZ(asset);
	detail::PrepareForStorage(asset);
	Validate(asset, limits);
	return asset;
}
}
