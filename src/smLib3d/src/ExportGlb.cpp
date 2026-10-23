#include "ImportSupport.h"
#include "FileIO.h"

#include <atomic>
#include <cstdio>
#include <exception>
#include <map>
#include <set>
#include <string_view>
#include <thread>

namespace smLib3d
{
namespace
{
using detail::Require;

// ImportGlb reflects glTF across Z into the game world; the reflection is its
// own inverse.
Matrix Mirror(Matrix value)
{
	for (std::size_t row = 0; row < 4; ++row)
		for (std::size_t column = 0; column < 4; ++column)
			if ((row == 2) != (column == 2)) value(row, column) = -value(row, column);
	return value;
}

Vec3 Mirror(Vec3 value)
{
	value.z = -value.z;
	return value;
}

Quaternion Mirror(Quaternion value)
{
	value.x = -value.x;
	value.y = -value.y;
	return value;
}

double Length(Vec3 value)
{
	return std::sqrt(Dot(value, value));
}

Quaternion RotationQuaternion(const Matrix &r)
{
	Quaternion q;
	const double trace = r(0, 0) + r(1, 1) + r(2, 2);
	if (trace > 0)
	{
		const double s = std::sqrt(trace + 1) * 2;
		q = {(r(2, 1) - r(1, 2)) / s, (r(0, 2) - r(2, 0)) / s, (r(1, 0) - r(0, 1)) / s, s / 4};
	}
	else if (r(0, 0) > r(1, 1) && r(0, 0) > r(2, 2))
	{
		const double s = std::sqrt(1 + r(0, 0) - r(1, 1) - r(2, 2)) * 2;
		q = {s / 4, (r(0, 1) + r(1, 0)) / s, (r(0, 2) + r(2, 0)) / s, (r(2, 1) - r(1, 2)) / s};
	}
	else if (r(1, 1) > r(2, 2))
	{
		const double s = std::sqrt(1 + r(1, 1) - r(0, 0) - r(2, 2)) * 2;
		q = {(r(0, 1) + r(1, 0)) / s, s / 4, (r(1, 2) + r(2, 1)) / s, (r(0, 2) - r(2, 0)) / s};
	}
	else
	{
		const double s = std::sqrt(1 + r(2, 2) - r(0, 0) - r(1, 1)) * 2;
		q = {(r(0, 2) + r(2, 0)) / s, (r(1, 2) + r(2, 1)) / s, s / 4, (r(1, 0) - r(0, 1)) / s};
	}
	return Normalize(q);
}

// Translation, rotation and scale of an affine matrix. Shear cannot be
// represented; error is the largest coefficient difference of the rebuilt matrix.
struct Decomposition
{
	Transform transform;
	double error = 0;
};

Decomposition Decompose(const Matrix &matrix)
{
	Decomposition result;
	Vec3 axes[3];
	for (std::size_t column = 0; column < 3; ++column)
		axes[column] = {matrix(0, column), matrix(1, column), matrix(2, column)};
	Vec3 scale = {Length(axes[0]), Length(axes[1]), Length(axes[2])};
	if (Dot(Cross(axes[0], axes[1]), axes[2]) < 0) scale.x = -scale.x;
	if (scale.x != 0 && scale.y != 0 && scale.z != 0)
	{
		// Polar decomposition: the rotation closest to the (possibly sheared)
		// linear part, then the scale that best fits along that rotation.
		double r[3][3], f[3][3];
		const double sign[3] = {scale.x < 0 ? -1.0 : 1.0, 1, 1};
		for (std::size_t row = 0; row < 3; ++row)
			for (std::size_t column = 0; column < 3; ++column)
				r[row][column] = matrix(row, column) * sign[column];
		for (int iteration = 0; iteration < 32; ++iteration)
		{
			const double det = r[0][0] * (r[1][1] * r[2][2] - r[1][2] * r[2][1]) - r[0][1] * (r[1][0] * r[2][2] - r[1][2] * r[2][0]) +
				r[0][2] * (r[1][0] * r[2][1] - r[1][1] * r[2][0]);
			if (!(std::abs(det) > 1e-300)) break;
			// Inverse transpose is the cofactor matrix divided by the determinant.
			double change = 0;
			for (std::size_t row = 0; row < 3; ++row)
				for (std::size_t column = 0; column < 3; ++column)
				{
					const auto a = (row + 1) % 3, b = (row + 2) % 3, c = (column + 1) % 3, d = (column + 2) % 3;
					f[row][column] = 0.5 * (r[row][column] + (r[a][c] * r[b][d] - r[a][d] * r[b][c]) / det);
					change = std::max(change, std::abs(f[row][column] - r[row][column]));
				}
			std::copy(&f[0][0], &f[0][0] + 9, &r[0][0]);
			if (change < 1e-15) break;
		}
		Matrix rotation;
		for (std::size_t row = 0; row < 3; ++row)
			for (std::size_t column = 0; column < 3; ++column)
				rotation(row, column) = r[row][column];
		result.transform.rotation = RotationQuaternion(rotation);
		double fitted[3];
		for (std::size_t column = 0; column < 3; ++column)
		{
			fitted[column] = 0;
			for (std::size_t row = 0; row < 3; ++row) fitted[column] += r[row][column] * matrix(row, column);
		}
		scale = {fitted[0], fitted[1], fitted[2]};
	}
	result.transform.translation = {matrix(0, 3), matrix(1, 3), matrix(2, 3)};
	result.transform.scale = scale;
	const auto rebuilt = Compose(result.transform);
	for (std::size_t row = 0; row < 3; ++row)
		for (std::size_t column = 0; column < 4; ++column)
			result.error = std::max(result.error, std::abs(rebuilt(row, column) - matrix(row, column)));
	return result;
}

std::string Number(double value)
{
	Require(std::isfinite(value), "GLB export: non-finite number");
	char text[40];
	std::snprintf(text, sizeof(text), "%.17g", value);
	return text;
}

std::string Float(double value)
{
	Require(std::isfinite(value), "GLB export: non-finite number");
	char text[40];
	std::snprintf(text, sizeof(text), "%.9g", static_cast<double>(static_cast<float>(value)));
	return text;
}

bool ValidUtf8(std::string_view text)
{
	for (std::size_t i = 0; i < text.size();)
	{
		const auto c = static_cast<unsigned char>(text[i]);
		const std::size_t length = c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : (c >> 3) == 30 ? 4 : 0;
		if (!length || i + length > text.size()) return false;
		for (std::size_t k = 1; k < length; ++k)
			if ((static_cast<unsigned char>(text[i + k]) >> 6) != 2) return false;
		i += length;
	}
	return true;
}

class Writer
{
public:
	Writer(const GlbExportOptions &options, GlbExport &output) : options_(options), output_(output) {}

	std::string Quote(std::string_view raw) const
	{
		std::string text(raw);
		if (!ValidUtf8(text))
		{
			text = options_.toUtf8 ? options_.toUtf8(text) : std::string();
			if (!ValidUtf8(text))
			{
				std::string ascii;
				for (const char c : raw) ascii += static_cast<unsigned char>(c) < 0x80 ? c : '_';
				text = ascii;
			}
		}
		std::string result = "\"";
		for (const char c : text)
		{
			if (c == '"' || c == '\\') { result += '\\'; result += c; }
			else if (static_cast<unsigned char>(c) < 0x20)
			{
				char escape[8];
				std::snprintf(escape, sizeof(escape), "\\u%04x", static_cast<unsigned>(static_cast<unsigned char>(c)));
				result += escape;
			}
			else result += c;
		}
		return result + '"';
	}

	std::size_t View(const void *data, std::size_t size, int target = 0)
	{
		while (buffer_.size() % 4) buffer_.push_back(0);
		const auto offset = buffer_.size();
		const auto *bytes = static_cast<const std::uint8_t *>(data);
		buffer_.insert(buffer_.end(), bytes, bytes + size);
		std::string view = "{\"buffer\":0,\"byteOffset\":" + std::to_string(offset) + ",\"byteLength\":" + std::to_string(size);
		if (target) view += ",\"target\":" + std::to_string(target);
		views_.push_back(view + "}");
		return views_.size() - 1;
	}

	std::size_t Floats(const std::vector<float> &values, std::size_t components, const char *type, bool bounds, int target = 0)
	{
		const auto view = View(values.data(), values.size() * sizeof(float), target);
		std::string accessor = "{\"bufferView\":" + std::to_string(view) + ",\"componentType\":5126,\"count\":" +
			std::to_string(values.size() / components) + ",\"type\":\"" + type + "\"";
		if (bounds && !values.empty())
		{
			std::string low, high;
			for (std::size_t c = 0; c < components; ++c)
			{
				float minimum = values[c], maximum = values[c];
				for (std::size_t i = c; i < values.size(); i += components)
				{
					minimum = std::min(minimum, values[i]);
					maximum = std::max(maximum, values[i]);
				}
				low += (c ? "," : "") + Float(minimum);
				high += (c ? "," : "") + Float(maximum);
			}
			accessor += ",\"min\":[" + low + "],\"max\":[" + high + "]";
		}
		accessors_.push_back(accessor + "}");
		return accessors_.size() - 1;
	}

	std::size_t Indices(const std::vector<std::uint32_t> &values)
	{
		const auto view = View(values.data(), values.size() * sizeof(std::uint32_t), 34963);
		accessors_.push_back("{\"bufferView\":" + std::to_string(view) + ",\"componentType\":5125,\"count\":" +
			std::to_string(values.size()) + ",\"type\":\"SCALAR\"}");
		return accessors_.size() - 1;
	}

	std::size_t Joints(const std::vector<std::uint16_t> &values)
	{
		const auto view = View(values.data(), values.size() * sizeof(std::uint16_t), 34962);
		accessors_.push_back("{\"bufferView\":" + std::to_string(view) + ",\"componentType\":5123,\"count\":" +
			std::to_string(values.size() / 4) + ",\"type\":\"VEC4\"}");
		return accessors_.size() - 1;
	}

	void Diagnostic(std::string text) { output_.diagnostics.push_back(std::move(text)); }

	std::vector<std::uint8_t> Finish(const std::string &body) const
	{
		std::string json = "{\"asset\":{\"version\":\"2.0\",\"generator\":\"Priston smLib3d ExportGlb\"}," + body;
		if (!views_.empty()) json += ",\"bufferViews\":[" + Join(views_) + "]";
		if (!accessors_.empty()) json += ",\"accessors\":[" + Join(accessors_) + "]";
		auto bin = buffer_;
		while (bin.size() % 4) bin.push_back(0);
		if (!bin.empty()) json += ",\"buffers\":[{\"byteLength\":" + std::to_string(bin.size()) + "}]";
		json += "}";
		while (json.size() % 4) json += ' ';
		std::vector<std::uint8_t> glb;
		const auto word = [&glb](std::uint32_t value) {
			for (int shift = 0; shift < 32; shift += 8) glb.push_back(static_cast<std::uint8_t>(value >> shift));
		};
		const auto total = 12 + 8 + json.size() + (bin.empty() ? 0 : 8 + bin.size());
		Require(total <= 0xffffffffu, "GLB export exceeds 4 GiB");
		word(0x46546C67);
		word(2);
		word(static_cast<std::uint32_t>(total));
		word(static_cast<std::uint32_t>(json.size()));
		word(0x4E4F534A);
		glb.insert(glb.end(), json.begin(), json.end());
		if (!bin.empty())
		{
			word(static_cast<std::uint32_t>(bin.size()));
			word(0x004E4942);
			glb.insert(glb.end(), bin.begin(), bin.end());
		}
		return glb;
	}

	static std::string Join(const std::vector<std::string> &items)
	{
		std::string result;
		for (std::size_t i = 0; i < items.size(); ++i) result += (i ? "," : "") + items[i];
		return result;
	}

	const GlbExportOptions &options_;

private:
	GlbExport &output_;
	std::vector<std::uint8_t> buffer_;
	std::vector<std::string> views_;
	std::vector<std::string> accessors_;
};

std::string Array(std::initializer_list<double> values, bool precise = false)
{
	std::string result = "[";
	std::size_t i = 0;
	for (const auto value : values) result += (i++ ? "," : "") + (precise ? Number(value) : Float(value));
	return result + "]";
}

class Exporter
{
public:
	Exporter(std::shared_ptr<const Model> model, const GlbExportOptions &options, GlbExport &output)
		: model_(std::move(model)), asset_(model_->Data()), writer_(options, output), options_(options)
	{
	}

	std::vector<std::uint8_t> Run()
	{
		RestWorld();
		Nodes();
		Materials();
		Meshes();
		Lamps();
		Animations();
		std::string body;
		std::vector<std::string> roots;
		for (std::size_t i = 0; i < nodes_.size(); ++i)
			if (!hasParent_[i]) roots.push_back(std::to_string(i));
		body += "\"scene\":0,\"scenes\":[{\"nodes\":[" + Writer::Join(roots) + "]" + SceneExtras() + "}]";
		std::vector<std::string> nodes;
		std::size_t sheared = 0;
		double shear = 0;
		for (const auto &node : nodes_)
		{
			nodes.push_back(node.Json(writer_));
			const auto error = Decompose(node.local).error;
			if (node.animated && error > 1e-4)
			{
				++sheared;
				shear = std::max(shear, error);
			}
		}
		if (sheared)
			writer_.Diagnostic(std::to_string(sheared) + " animated nodes have sheared rest matrices; TRS differs by up to " + Number(shear));
		body += ",\"nodes\":[" + Writer::Join(nodes) + "]";
		if (!meshes_.empty()) body += ",\"meshes\":[" + Writer::Join(meshes_) + "]";
		if (!skins_.empty()) body += ",\"skins\":[" + Writer::Join(skins_) + "]";
		if (!materials_.empty()) body += ",\"materials\":[" + Writer::Join(materials_) + "]";
		if (!textures_.empty())
		{
			body += ",\"textures\":[" + Writer::Join(textures_) + "],\"images\":[" + Writer::Join(images_) + "]";
			body += ",\"samplers\":[" + Writer::Join(samplers_) + "]";
		}
		if (!animations_.empty()) body += ",\"animations\":[" + Writer::Join(animations_) + "]";
		std::vector<std::string> extensions;
		if (unlit_) extensions.push_back("\"KHR_materials_unlit\"");
		if (clearcoat_) extensions.push_back("\"KHR_materials_clearcoat\"");
		if (sheen_) extensions.push_back("\"KHR_materials_sheen\"");
		if (transmission_) extensions.push_back("\"KHR_materials_diffuse_transmission\"");
		if (transformed_) extensions.push_back("\"KHR_texture_transform\"");
		if (!lights_.empty())
		{
			extensions.push_back("\"KHR_lights_punctual\"");
			body += ",\"extensions\":{\"KHR_lights_punctual\":{\"lights\":[" + Writer::Join(lights_) + "]}}";
		}
		if (!extensions.empty()) body += ",\"extensionsUsed\":[" + Writer::Join(extensions) + "]";
		return writer_.Finish(body);
	}

private:
	struct GltfNode
	{
		std::string name;
		Matrix local;
		bool animated = false;
		std::vector<std::size_t> children;
		std::string extra;

		std::string Json(Writer &writer) const
		{
			std::string text = "{\"name\":" + writer.Quote(name);
			const auto parts = Decompose(local);
			bool identity = true;
			for (std::size_t i = 0; i < 16; ++i)
				identity = identity && local.values[i] == Matrix{}.values[i];
			if (!identity)
			{
				if (parts.error <= 1e-6 * std::max(1.0, MaxLinear()) || animated)
				{
					const auto &t = parts.transform;
					text += ",\"translation\":" + Array({t.translation.x, t.translation.y, t.translation.z}) +
						",\"rotation\":" + Array({t.rotation.x, t.rotation.y, t.rotation.z, t.rotation.w}) +
						",\"scale\":" + Array({t.scale.x, t.scale.y, t.scale.z});
				}
				else
				{
					text += ",\"matrix\":[";
					for (std::size_t i = 0; i < 16; ++i) text += (i ? "," : "") + Float(local.values[i]);
					text += "]";
				}
			}
			if (!children.empty())
			{
				text += ",\"children\":[";
				for (std::size_t i = 0; i < children.size(); ++i) text += (i ? "," : "") + std::to_string(children[i]);
				text += "]";
			}
			return text + extra + "}";
		}

		double MaxLinear() const
		{
			double value = 0;
			for (std::size_t row = 0; row < 3; ++row)
				for (std::size_t column = 0; column < 4; ++column)
					value = std::max(value, std::abs(local(row, column)));
			return value;
		}
	};

	void RestWorld()
	{
		world_.resize(asset_.nodes.size());
		for (const auto node : HierarchyOrder(asset_))
		{
			const auto parent = asset_.nodes[node].parent;
			world_[node] = parent == NoIndex ? asset_.nodes[node].local : Multiply(world_[parent], asset_.nodes[node].local);
		}
	}

	std::size_t AddNode(std::string name, const Matrix &local, Index parent)
	{
		GltfNode node;
		node.name = std::move(name);
		node.local = local;
		nodes_.push_back(std::move(node));
		hasParent_.push_back(parent != NoIndex);
		if (parent != NoIndex) nodes_[parent].children.push_back(nodes_.size() - 1);
		return nodes_.size() - 1;
	}

	void Nodes()
	{
		for (const auto &node : asset_.nodes)
		{
			GltfNode exported;
			exported.name = node.name;
			exported.local = Mirror(node.local);
			nodes_.push_back(std::move(exported));
			hasParent_.push_back(node.parent != NoIndex);
		}
		for (std::size_t i = 0; i < asset_.nodes.size(); ++i)
			if (asset_.nodes[i].parent != NoIndex) nodes_[asset_.nodes[i].parent].children.push_back(i);
		for (const auto &clip : asset_.animations)
			for (const auto &track : clip.tracks)
				if (track && track->node < nodes_.size()) nodes_[track->node].animated = options_.animations;
	}

	// Texture bytes: embedded PNG/JPEG, or the authored file (and its separate
	// opacity mask) decoded and published as PNG.
	std::optional<std::size_t> Image(Index index)
	{
		const auto found = imageTextures_.find(index);
		if (found != imageTextures_.end()) return found->second;
		const auto &texture = asset_.textures[index];
		std::vector<std::uint8_t> bytes = texture.encodedImage;
		const auto read = [&](const std::string &reference) -> std::optional<std::vector<std::uint8_t>> {
			const auto path = ResolveTexturePath(reference, options_.directory, options_.contentRoot);
			if (path.empty()) return std::nullopt;
			return detail::ReadFile(path, Limits{});
		};
		if (bytes.empty())
		{
			const auto source = read(texture.path);
			if (!source)
			{
				writer_.Diagnostic("Missing texture: " + texture.path);
				imageTextures_.emplace(index, std::nullopt);
				return std::nullopt;
			}
			bytes = *source;
			const bool png = bytes.size() > 8 && bytes[0] == 0x89 && bytes[1] == 'P' && bytes[2] == 'N' && bytes[3] == 'G';
			if (!png || !texture.opacityPath.empty())
			{
				// A texture the game cannot decode draws untextured there; the
				// export keeps the mesh and reports it.
				smLib3d::Image image;
				try
				{
					image = DecodeImage(bytes);
				}
				catch (const Error &error)
				{
					writer_.Diagnostic("Undecodable texture " + texture.path + ": " + error.what());
					imageTextures_.emplace(index, std::nullopt);
					return std::nullopt;
				}
				if (!texture.opacityPath.empty())
				{
					try
					{
						if (const auto mask = read(texture.opacityPath)) MergeOpacity(image, DecodeImage(*mask));
						else writer_.Diagnostic("Missing opacity mask: " + texture.opacityPath);
					}
					catch (const Error &error)
					{
						writer_.Diagnostic("Opacity mask " + texture.opacityPath + " not applied: " + error.what());
					}
				}
				bytes = EncodePng(image);
			}
		}
		const bool jpeg = bytes.size() > 2 && bytes[0] == 0xff && bytes[1] == 0xd8;
		const auto view = writer_.View(bytes.data(), bytes.size());
		auto name = texture.sourcePath.empty() ? texture.path : texture.sourcePath;
		const auto slash = name.find_last_of("/\\");
		if (slash != std::string::npos) name = name.substr(slash + 1);
		images_.push_back("{\"name\":" + writer_.Quote(name) + ",\"bufferView\":" + std::to_string(view) +
			",\"mimeType\":\"" + (jpeg ? "image/jpeg" : "image/png") + "\"}");
		textures_.push_back("{\"source\":" + std::to_string(images_.size() - 1) + ",\"sampler\":0}");
		if (samplers_.empty()) samplers_.push_back("{\"magFilter\":9729,\"minFilter\":9987,\"wrapS\":10497,\"wrapT\":10497}");
		imageTextures_.emplace(index, textures_.size() - 1);
		return textures_.size() - 1;
	}

	std::string TextureInfo(const TextureBinding &binding, const char *extra = "")
	{
		const auto texture = Image(binding.texture);
		if (!texture) return {};
		std::string text = "{\"index\":" + std::to_string(*texture) + ",\"texCoord\":" + std::to_string(binding.uvSet) + extra;
		if (binding.offset.x != 0 || binding.offset.y != 0 || binding.scale.x != 1 || binding.scale.y != 1 || binding.rotation != 0)
		{
			transformed_ = true;
			text += ",\"extensions\":{\"KHR_texture_transform\":{\"offset\":" + Array({binding.offset.x, binding.offset.y}) +
				",\"scale\":" + Array({binding.scale.x, binding.scale.y}) + ",\"rotation\":" + Float(binding.rotation) + "}}";
		}
		return text + "}";
	}

	static const char *BlendName(BlendMode blend)
	{
		switch (blend)
		{
		case BlendMode::Alpha: return "alpha";
		case BlendMode::Color: return "color";
		case BlendMode::Shadow: return "shadow";
		case BlendMode::Lamp: return "lamp";
		case BlendMode::Add: return "add";
		case BlendMode::InverseShadow: return "inverse_shadow";
		default: return "opaque";
		}
	}

	void Materials()
	{
		const bool stage = asset_.kind == AssetKind::Stage;
		// Only materials that draw a primitive: stage objects carry the stage's
		// whole material list.
		materialIndex_.assign(asset_.materials.size(), NoIndex);
		blended_.assign(asset_.materials.size(), false);
		for (const auto &mesh : asset_.meshes)
			for (const auto &primitive : mesh.primitives)
				if (primitive.indexCount && primitive.material < asset_.materials.size())
					materialIndex_[primitive.material] = 0;
		for (std::size_t index = 0; index < asset_.materials.size(); ++index)
		{
			if (materialIndex_[index] == NoIndex) continue;
			materialIndex_[index] = materials_.size();
			const auto &material = asset_.materials[index];
			const bool classic = material.model == MaterialModel::Priston;
			std::string pbr = "\"baseColorFactor\":" + Array({classic ? 1.0 : material.baseColor.x, classic ? 1.0 : material.baseColor.y,
				classic ? 1.0 : material.baseColor.z, material.baseColor.w}) + ",\"metallicFactor\":" + Float(classic ? 0.0 : material.metallic) +
				",\"roughnessFactor\":" + Float(classic ? 1.0 : material.roughness);
			std::string text = "{\"name\":" + writer_.Quote(material.name);
			const TextureBinding *base = nullptr, *normal = nullptr, *occlusion = nullptr, *emissive = nullptr, *roughness = nullptr, *lightmap = nullptr,
				*height = nullptr;
			const TextureBinding *coat = nullptr, *coatRoughness = nullptr, *coatNormal = nullptr, *sheenColor = nullptr,
				*sheenRoughness = nullptr, *transmission = nullptr, *transmissionColor = nullptr;
			std::vector<std::string> sources;
			for (const auto &binding : material.textures)
			{
				if (binding.texture == NoIndex) continue;
				const auto &texture = asset_.textures[binding.texture];
				sources.push_back(writer_.Quote(texture.sourcePath.empty() ? texture.path : texture.sourcePath));
				switch (binding.semantic)
				{
				case TextureSemantic::BaseColor: if (!base) base = &binding; break;
				case TextureSemantic::Normal: normal = &binding; break;
				case TextureSemantic::Occlusion: occlusion = &binding; break;
				case TextureSemantic::Emissive: emissive = &binding; break;
				case TextureSemantic::Roughness: case TextureSemantic::Metallic: roughness = &binding; break;
				case TextureSemantic::Lightmap: lightmap = &binding; break;
				case TextureSemantic::Height: if (material.heightScale > 0) height = &binding; break;
				case TextureSemantic::Clearcoat: coat = &binding; break;
				case TextureSemantic::ClearcoatRoughness: coatRoughness = &binding; break;
				case TextureSemantic::ClearcoatNormal: coatNormal = &binding; break;
				case TextureSemantic::SheenColor: sheenColor = &binding; break;
				case TextureSemantic::SheenRoughness: sheenRoughness = &binding; break;
				case TextureSemantic::DiffuseTransmission: transmission = &binding; break;
				case TextureSemantic::DiffuseTransmissionColor: transmissionColor = &binding; break;
				default: break;
				}
			}
			bool coverage = false;
			if (base)
			{
				const auto info = TextureInfo(*base);
				if (!info.empty()) pbr += ",\"baseColorTexture\":" + info;
				coverage = asset_.textures[base->texture].alphaCoverage;
			}
			if (roughness)
			{
				const auto info = TextureInfo(*roughness);
				if (!info.empty()) pbr += ",\"metallicRoughnessTexture\":" + info;
			}
			text += ",\"pbrMetallicRoughness\":{" + pbr + "}";
			if (normal)
			{
				const auto info = TextureInfo(*normal, (",\"scale\":" + Float(material.normalScale)).c_str());
				if (!info.empty()) text += ",\"normalTexture\":" + info;
			}
			if (occlusion)
			{
				const auto info = TextureInfo(*occlusion, (",\"strength\":" + Float(material.occlusionStrength)).c_str());
				if (!info.empty()) text += ",\"occlusionTexture\":" + info;
			}
			Vec3 glow = material.emissive;
			const TextureBinding *glowTexture = emissive;
			if (classic && glow.x > 0)
			{
				// Classic self-illumination draws the texture itself at full light.
				glow = {std::min(glow.x, 1.0), std::min(glow.y, 1.0), std::min(glow.z, 1.0)};
				glowTexture = base;
			}
			if (glow.x > 0 || glow.y > 0 || glow.z > 0)
			{
				text += ",\"emissiveFactor\":" + Array({std::min(glow.x, 1.0), std::min(glow.y, 1.0), std::min(glow.z, 1.0)});
				if (glowTexture)
				{
					const auto info = TextureInfo(*glowTexture);
					if (!info.empty()) text += ",\"emissiveTexture\":" + info;
				}
			}
			const bool blended = material.alphaMode == AlphaMode::Blend || (classic && material.blend != BlendMode::Opaque &&
				(material.blend != BlendMode::Alpha || material.baseColor.w < 1));
			const bool masked = material.alphaMode == AlphaMode::Mask || (classic && !blended && (material.opacityMap || coverage));
			if (blended) text += ",\"alphaMode\":\"BLEND\"";
			else if (masked) text += ",\"alphaMode\":\"MASK\",\"alphaCutoff\":" + Float(classic ? 60.0 / 255 : material.alphaCutoff);
			blended_[index] = blended;
			if (material.doubleSided) text += ",\"doubleSided\":true";
			const bool unlit = material.model == MaterialModel::Unlit || (classic && stage);
			std::vector<std::string> extensions;
			if (unlit)
			{
				unlit_ = true;
				extensions.push_back("\"KHR_materials_unlit\":{}");
			}
			else if (!classic)
				Layers(material, coat, coatRoughness, coatNormal, sheenColor, sheenRoughness, transmission,
					transmissionColor, extensions);
			if (!extensions.empty()) text += ",\"extensions\":{" + Writer::Join(extensions) + "}";
			// The importer reads height through the base color's coordinates.
			if (height && base && height->uvSet != base->uvSet)
				throw Error("Material '" + material.name + "' reads its height map through another UV set than its base color");
			text += ",\"extras\":{" + Semantics(material, lightmap, height, stage);
			if (classic)
			{
				text += ",\"source_blend\":\"" + std::string(BlendName(material.blend)) + "\"";
				if (!sources.empty()) text += ",\"source_textures\":[" + Writer::Join(sources) + "]";
			}
			materials_.push_back(text + "}}");
		}
	}

	// The extensions of a material's layers, and their maps.
	void Layers(const Material &material, const TextureBinding *coat, const TextureBinding *coatRoughness,
		const TextureBinding *coatNormal, const TextureBinding *sheenColor, const TextureBinding *sheenRoughness,
		const TextureBinding *transmission, const TextureBinding *transmissionColor, std::vector<std::string> &extensions)
	{
		const auto &layers = material.layers;
		const auto map = [&](const char *name, const TextureBinding *binding, const char *extra = "") {
			if (!binding) return std::string();
			const auto info = TextureInfo(*binding, extra);
			return info.empty() ? std::string() : ",\"" + std::string(name) + "\":" + info;
		};
		if (layers.clearcoat > 0 || coat)
		{
			clearcoat_ = true;
			extensions.push_back("\"KHR_materials_clearcoat\":{\"clearcoatFactor\":" + Float(layers.clearcoat) +
				",\"clearcoatRoughnessFactor\":" + Float(layers.clearcoatRoughness) + map("clearcoatTexture", coat) +
				map("clearcoatRoughnessTexture", coatRoughness) +
				map("clearcoatNormalTexture", coatNormal, (",\"scale\":" + Float(layers.clearcoatNormalScale)).c_str()) + "}");
		}
		const auto &sheen = layers.sheenColor;
		if (sheen.x > 0 || sheen.y > 0 || sheen.z > 0 || sheenColor)
		{
			sheen_ = true;
			extensions.push_back("\"KHR_materials_sheen\":{\"sheenColorFactor\":" + Array({sheen.x, sheen.y, sheen.z}) +
				",\"sheenRoughnessFactor\":" + Float(layers.sheenRoughness) + map("sheenColorTexture", sheenColor) +
				map("sheenRoughnessTexture", sheenRoughness) + "}");
		}
		if (layers.diffuseTransmission > 0 || transmission)
		{
			const auto &color = layers.diffuseTransmissionColor;
			transmission_ = true;
			extensions.push_back("\"KHR_materials_diffuse_transmission\":{\"diffuseTransmissionFactor\":" +
				Float(layers.diffuseTransmission) + ",\"diffuseTransmissionColorFactor\":" + Array({color.x, color.y, color.z}) +
				map("diffuseTransmissionTexture", transmission) + map("diffuseTransmissionColorTexture", transmissionColor) + "}");
		}
	}

	std::string Semantics(const Material &material, const TextureBinding *lightmap, const TextureBinding *height, bool stage)
	{
		std::vector<std::string> members;
		const auto &subsurface = material.layers.subsurface;
		if (subsurface.x > 0 || subsurface.y > 0 || subsurface.z > 0)
			members.push_back("\"priston_subsurface\":" + Array({subsurface.x, subsurface.y, subsurface.z}));
		if (lightmap)
			if (const auto texture = Image(lightmap->texture))
				members.push_back("\"priston_lightmap\":" + std::to_string(*texture) + ",\"priston_lightmap_texcoord\":" +
					std::to_string(lightmap->uvSet));
		if (height)
			if (const auto texture = Image(height->texture))
			{
				members.push_back("\"priston_height\":" + std::to_string(*texture) + ",\"priston_height_scale\":" +
					Float(material.heightScale));
				if (height->channel) members.push_back("\"priston_height_channel\":" + std::to_string(height->channel));
			}
		members.push_back("\"source_surface_flags\":" + std::to_string(material.surfaceFlags));
		// Only stages collide; every asset keeps its draw order.
		if (!stage)
		{
			if ((material.surfaceFlags & SurfaceRenderLatter) != 0) members.push_back("\"priston_render\":\"late\"");
			return Writer::Join(members);
		}
		const bool solid = (material.surfaceFlags & SurfaceSolid) != 0;
		// Classic stages treat translucent Priston surfaces as water.
		const bool water = (material.surfaceFlags & SurfaceWater) != 0 ||
			(material.model == MaterialModel::Priston && 1 - material.baseColor.w > 0.1);
		if (water && !solid) members.push_back("\"priston_surface\":\"water\"");
		else if (water) writer_.Diagnostic("Material '" + material.name + "' is solid and translucent; exported as solid, not water");
		if (!solid && !water) members.push_back("\"priston_collision\":\"none\"");
		if ((material.surfaceFlags & SurfaceIce) != 0 && solid) members.push_back("\"priston_surface\":\"ice\"");
		if ((material.surfaceFlags & SurfaceRenderLatter) != 0) members.push_back("\"priston_render\":\"late\"");
		else if ((material.renderFlags & RenderHidden) != 0 && solid) members.push_back("\"priston_render\":\"hidden\"");
		return Writer::Join(members);
	}

	double PlacementDeterminant(const Mesh &mesh, const std::vector<Index> &joints) const
	{
		const auto determinant = [](const Matrix &m) {
			return m(0, 0) * (m(1, 1) * m(2, 2) - m(1, 2) * m(2, 1)) - m(0, 1) * (m(1, 0) * m(2, 2) - m(1, 2) * m(2, 0)) +
				m(0, 2) * (m(1, 0) * m(2, 1) - m(1, 1) * m(2, 0));
		};
		if (!joints.empty())
			return determinant(Multiply(world_[joints.front()], asset_.nodes[joints.front()].inverseBind));
		return mesh.node == NoIndex ? 1 : determinant(world_[mesh.node]);
	}

	void Meshes()
	{
		std::set<Index> used;
		for (std::size_t m = 0; m < asset_.meshes.size(); ++m)
		{
			const auto &mesh = asset_.meshes[m];
			if (mesh.primitives.empty()) continue;
			// The importer names a mesh after its node and gives each node one mesh.
			std::size_t node;
			if (mesh.node != NoIndex && !used.count(mesh.node) && asset_.nodes[mesh.node].name == mesh.name)
			{
				node = mesh.node;
				used.insert(node);
			}
			else node = AddNode(mesh.name, Matrix{}, mesh.node);
			std::vector<Index> joints;
			std::map<Index, std::uint16_t> palette;
			for (const auto &influence : mesh.influences)
				if (palette.emplace(influence.joint, 0).second) joints.push_back(influence.joint);
			std::sort(joints.begin(), joints.end());
			for (std::size_t i = 0; i < joints.size(); ++i) palette[joints[i]] = static_cast<std::uint16_t>(i);
			Require(joints.size() <= 65535, "GLB export: skin exceeds 65535 joints");
			const bool swap = PlacementDeterminant(mesh, joints) < 0;
			std::string primitives;
			for (const auto &primitive : mesh.primitives)
			{
				const auto part = Primitive(mesh, primitive, palette, swap);
				if (!part.empty()) primitives += (primitives.empty() ? "" : ",") + part;
			}
			if (primitives.empty()) continue;
			meshes_.push_back("{\"name\":" + writer_.Quote(mesh.name) + ",\"primitives\":[" + primitives + "]}");
			nodes_[node].extra += ",\"mesh\":" + std::to_string(meshes_.size() - 1);
			if (!joints.empty())
			{
				std::vector<float> binds;
				std::string list;
				for (std::size_t i = 0; i < joints.size(); ++i)
				{
					const auto bind = Mirror(asset_.nodes[joints[i]].inverseBind);
					for (const auto value : bind.values) binds.push_back(static_cast<float>(value));
					list += (i ? "," : "") + std::to_string(joints[i]);
				}
				const auto accessor = writer_.Floats(binds, 16, "MAT4", false);
				skins_.push_back("{\"inverseBindMatrices\":" + std::to_string(accessor) + ",\"joints\":[" + list + "]}");
				nodes_[node].extra += ",\"skin\":" + std::to_string(skins_.size() - 1);
			}
		}
	}

	// One primitive with its own welded vertex streams: identical corners share a
	// vertex, so Blender edits connected surfaces and the engine can build LODs.
	std::string Primitive(const Mesh &mesh, const smLib3d::Primitive &primitive, const std::map<Index, std::uint16_t> &palette, bool swap)
	{
		if (primitive.indexCount == 0) return {};
		const bool stageColors = asset_.kind == AssetKind::Stage && !mesh.colors.empty();
		const bool blended = primitive.material != NoIndex && primitive.material < blended_.size() && blended_[primitive.material];
		std::vector<float> positions, normals, tangents, colors;
		std::vector<std::vector<float>> uvs(mesh.uvSets.size());
		std::size_t influenceSets = 0;
		for (Index i = primitive.firstIndex; i < primitive.firstIndex + primitive.indexCount; ++i)
			if (!mesh.skin.empty())
				influenceSets = std::max<std::size_t>(influenceSets, (mesh.skin[mesh.indices[i]].count + 3) / 4);
		std::vector<std::vector<std::uint16_t>> joints(influenceSets);
		std::vector<std::vector<float>> weights(influenceSets);
		std::map<std::vector<float>, std::uint32_t> welded;
		std::vector<std::uint32_t> indices;
		std::vector<float> key;
		for (Index corner = primitive.firstIndex; corner < primitive.firstIndex + primitive.indexCount; ++corner)
		{
			const auto source = mesh.indices[corner];
			key.clear();
			const auto position = Mirror(mesh.positions[source]);
			key.insert(key.end(), {float(position.x), float(position.y), float(position.z)});
			if (!mesh.normals.empty())
			{
				const auto normal = Mirror(mesh.normals[source]);
				key.insert(key.end(), {float(normal.x), float(normal.y), float(normal.z)});
			}
			if (!mesh.tangents.empty())
			{
				const auto &tangent = mesh.tangents[source];
				key.insert(key.end(), {float(tangent.x), float(tangent.y), float(-tangent.z), float(-tangent.w)});
			}
			if (!mesh.colors.empty())
			{
				Vec4 color = mesh.colors[source];
				if (stageColors)
				{
					// Classic stage light is a display byte; glTF colors are linear.
					const auto linear = [](double value) {
						value = std::clamp(value, 0.0, 1.0);
						return value <= 0.04045 ? value / 12.92 : std::pow((value + 0.055) / 1.055, 2.4);
					};
					color = {linear(color.x), linear(color.y), linear(color.z), blended ? std::clamp(color.w, 0.0, 1.0) : 1.0};
				}
				key.insert(key.end(), {float(color.x), float(color.y), float(color.z), float(color.w)});
			}
			for (const auto &set : mesh.uvSets) key.insert(key.end(), {float(set[source].x), float(set[source].y)});
			if (!mesh.skin.empty())
			{
				const auto &range = mesh.skin[source];
				for (std::size_t slot = 0; slot < influenceSets * 4; ++slot)
				{
					if (slot < range.count)
					{
						const auto &influence = mesh.influences[range.first + slot];
						key.insert(key.end(), {float(palette.at(influence.joint)), float(influence.weight)});
					}
					else key.insert(key.end(), {0.0f, 0.0f});
				}
			}
			const auto found = welded.emplace(key, static_cast<std::uint32_t>(welded.size()));
			indices.push_back(found.first->second);
			if (!found.second) continue;
			std::size_t at = 0;
			const auto take = [&](std::vector<float> &stream, std::size_t count) {
				stream.insert(stream.end(), key.begin() + at, key.begin() + at + count);
				at += count;
			};
			take(positions, 3);
			if (!mesh.normals.empty()) take(normals, 3);
			if (!mesh.tangents.empty()) take(tangents, 4);
			if (!mesh.colors.empty()) take(colors, 4);
			for (auto &set : uvs) take(set, 2);
			for (std::size_t set = 0; set < influenceSets; ++set)
				for (std::size_t slot = 0; slot < 4; ++slot)
				{
					joints[set].push_back(static_cast<std::uint16_t>(key[at]));
					weights[set].push_back(key[at + 1]);
					at += 2;
				}
		}
		if (swap)
			for (std::size_t corner = 0; corner + 2 < indices.size(); corner += 3)
				std::swap(indices[corner + 1], indices[corner + 2]);
		std::string attributes = "\"POSITION\":" + std::to_string(writer_.Floats(positions, 3, "VEC3", true, 34962));
		if (!normals.empty()) attributes += ",\"NORMAL\":" + std::to_string(writer_.Floats(normals, 3, "VEC3", false, 34962));
		if (!tangents.empty()) attributes += ",\"TANGENT\":" + std::to_string(writer_.Floats(tangents, 4, "VEC4", false, 34962));
		if (!colors.empty()) attributes += ",\"COLOR_0\":" + std::to_string(writer_.Floats(colors, 4, "VEC4", false, 34962));
		for (std::size_t set = 0; set < uvs.size(); ++set)
			attributes += ",\"TEXCOORD_" + std::to_string(set) + "\":" + std::to_string(writer_.Floats(uvs[set], 2, "VEC2", false, 34962));
		for (std::size_t set = 0; set < influenceSets; ++set)
		{
			attributes += ",\"JOINTS_" + std::to_string(set) + "\":" + std::to_string(writer_.Joints(joints[set]));
			attributes += ",\"WEIGHTS_" + std::to_string(set) + "\":" + std::to_string(writer_.Floats(weights[set], 4, "VEC4", false, 34962));
		}
		std::string text = "{\"attributes\":{" + attributes + "},\"indices\":" + std::to_string(writer_.Indices(indices));
		if (primitive.material != NoIndex) text += ",\"material\":" + std::to_string(materialIndex_[primitive.material]);
		return text + "}";
	}

	void Lamps()
	{
		std::map<std::string, std::size_t> definitions;
		std::size_t skipped = 0;
		for (const auto &light : asset_.lights)
		{
			// The game draws dynamic lamps with a positive range only.
			if ((light.flags & LightDynamic) == 0 || !(light.range > 0))
			{
				++skipped;
				continue;
			}
			const double intensity = std::max({1.0, light.color.x, light.color.y, light.color.z});
			const auto definition = "{\"type\":\"point\",\"color\":" + Array({light.color.x / intensity, light.color.y / intensity,
				light.color.z / intensity}, true) + ",\"intensity\":" + Number(intensity) + ",\"range\":" + Number(light.range * 256) + "}";
			const auto found = definitions.emplace(definition, lights_.size());
			if (found.second) lights_.push_back(definition);
			Matrix local;
			const auto position = Mirror(light.position);
			local(0, 3) = position.x;
			local(1, 3) = position.y;
			local(2, 3) = position.z;
			const auto node = AddNode(light.name, local, NoIndex);
			std::vector<std::string> flags;
			if (light.flags & LightNight) flags.push_back("\"priston_lamp_night\":true");
			if (light.flags & LightLens) flags.push_back("\"priston_lamp_flare\":true");
			if (light.flags & LightObject) flags.push_back("\"priston_lamp_baked\":true");
			if (light.flags & LightPulse) flags.push_back("\"priston_lamp_pulse\":true");
			if (light.flags & LightPhotometric) flags.push_back("\"priston_lamp_photometric\":true");
			if (light.radius > 0) flags.push_back("\"priston_lamp_radius\":" + Number(light.radius));
			flags.push_back("\"priston_lamp_range\":" + Number(light.range * 256));
			nodes_[node].extra += ",\"extensions\":{\"KHR_lights_punctual\":{\"light\":" + std::to_string(found.first->second) + "}}";
			if (!flags.empty()) nodes_[node].extra += ",\"extras\":{" + Writer::Join(flags) + "}";
		}
		if (skipped) writer_.Diagnostic(std::to_string(skipped) + " source lights are not drawn by the game (not dynamic, or no range) and were not exported");
	}

	struct Sample
	{
		double time;
		std::vector<Transform> locals;
	};

	std::vector<Transform> Locals(Pose &pose, Index clip, double time, const std::vector<Index> &animated, double &shear)
	{
		// Source tracks with an exclusive end show the bind pose exactly at the
		// last tick. The timeline ends on the pose it reaches instead.
		const auto duration = asset_.animations[clip].duration;
		pose.Evaluate(clip, time >= duration ? std::nextafter(duration, 0.0) : time, false);
		const auto &world = pose.World();
		std::vector<Transform> result;
		result.reserve(animated.size());
		for (const auto node : animated)
		{
			const auto parent = asset_.nodes[node].parent;
			Matrix local = world[node];
			if (parent != NoIndex)
			{
				// A collapsed parent (zero scale) hides its children whatever their
				// local transform; they keep their rest transform there.
				const auto inverse = Inverse(world[parent]);
				local = inverse ? Multiply(*inverse, world[node]) : asset_.nodes[node].local;
			}
			const auto parts = Decompose(Mirror(local));
			shear = std::max(shear, parts.error);
			result.push_back(parts.transform);
		}
		return result;
	}

	// Appends, in time order, the samples between a and b that linear keys need.
	// The game clock advances in whole ticks: a one-tick interval is exact
	// there, including the source's exclusive track ends.
	void Refine(Pose &pose, Index clip, const std::vector<Index> &animated, const Sample &a, const Sample &b,
		std::vector<Sample> &out, double &shear)
	{
		if (b.time - a.time <= 1.5 / 4800) return;
		const double middle = std::round((a.time + b.time) * 0.5 * 4800) / 4800;
		Sample sample{middle, Locals(pose, clip, middle, animated, shear)};
		const double amount = (middle - a.time) / (b.time - a.time);
		bool reproduced = true;
		for (std::size_t n = 0; n < animated.size() && reproduced; ++n)
			reproduced = Close(Interpolate(a.locals[n], b.locals[n], amount), sample.locals[n]);
		if (reproduced) return;
		Refine(pose, clip, animated, a, sample, out, shear);
		out.push_back(sample);
		Refine(pose, clip, animated, sample, b, out, shear);
	}

	static double RotationError(Quaternion a, Quaternion b)
	{
		const double dot = std::abs(a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w);
		return 2 * std::acos(std::min(1.0, dot));
	}

	bool Close(const Transform &a, const Transform &b) const
	{
		return Length(a.translation - b.translation) <= options_.positionTolerance &&
			RotationError(a.rotation, b.rotation) <= options_.rotationTolerance &&
			Length(a.scale - b.scale) <= options_.scaleTolerance;
	}

	static Transform Interpolate(const Transform &a, const Transform &b, double amount)
	{
		Transform result;
		result.translation = a.translation + (b.translation - a.translation) * amount;
		result.scale = a.scale + (b.scale - a.scale) * amount;
		result.rotation = Slerp(a.rotation, b.rotation, amount);
		return result;
	}

	// Every motion stays on the clip's single timeline, key times exactly on the
	// source ticks. Nonlinear source curves are sampled until linear keys
	// reproduce them within tolerance; keys that linear interpolation already
	// reproduces are then removed per channel.
	void Animations()
	{
		if (asset_.animations.empty() || !options_.animations) return;
		for (Index clip = 0; clip < asset_.animations.size(); ++clip)
		{
			const auto &source = asset_.animations[clip];
			std::vector<Index> animated;
			std::set<double> times = {0, source.duration};
			for (const auto &track : source.tracks)
			{
				if (!track) continue;
				animated.push_back(track->node);
				for (const auto &key : track->translations) times.insert(key.time);
				for (const auto &key : track->rotations) times.insert(key.time);
				for (const auto &key : track->scales) times.insert(key.time);
				for (const auto &segment : track->matrixRotations)
				{
					times.insert(segment.start);
					times.insert(segment.end);
				}
				times.insert(track->start);
				times.insert(track->end);
			}
			std::sort(animated.begin(), animated.end());
			animated.erase(std::unique(animated.begin(), animated.end()), animated.end());
			if (animated.empty()) continue;
			std::vector<double> keys;
			for (const auto time : times)
				if (time >= 0 && time <= source.duration) keys.push_back(time);
			// Intervals between source keys are independent: each worker evaluates
			// its own pose and refines its intervals in time order.
			const auto workers = static_cast<std::size_t>(std::max(1u, std::min(std::thread::hardware_concurrency(), 16u)));
			const auto chunk = (keys.size() + workers - 1) / workers;
			std::vector<std::vector<Sample>> parts(workers);
			std::vector<double> shears(workers, 0);
			std::vector<std::exception_ptr> failures(workers);
			std::vector<std::thread> threads;
			for (std::size_t worker = 0; worker < workers; ++worker)
			{
				const auto begin = worker * chunk;
				const auto end = std::min(keys.size(), begin + chunk + 1);
				if (begin + 1 >= end && !(begin == 0 && end == 1)) continue;
				threads.emplace_back([&, worker, begin, end] {
					try
					{
						Pose local(model_);
						auto &out = parts[worker];
						Sample previous{keys[begin], Locals(local, clip, keys[begin], animated, shears[worker])};
						if (worker == 0) out.push_back(previous);
						for (std::size_t k = begin + 1; k < end; ++k)
						{
							Sample next{keys[k], Locals(local, clip, keys[k], animated, shears[worker])};
							Refine(local, clip, animated, previous, next, out, shears[worker]);
							out.push_back(next);
							previous = std::move(next);
						}
					}
					catch (...)
					{
						failures[worker] = std::current_exception();
					}
				});
			}
			for (auto &thread : threads) thread.join();
			double shear = 0;
			std::vector<Sample> samples;
			for (std::size_t worker = 0; worker < workers; ++worker)
			{
				if (failures[worker]) std::rethrow_exception(failures[worker]);
				shear = std::max(shear, shears[worker]);
				for (auto &sample : parts[worker]) samples.push_back(std::move(sample));
			}
			if (shear > 1e-4)
				writer_.Diagnostic("Clip '" + source.name + "' has sheared bone transforms; TRS differs by up to " + Number(shear));
			Channels(source, samples, animated);
		}
	}

	// Samples each channel keeps: Douglas-Peucker keeps the sample farthest
	// from the linear key pair around it until every sample is reproduced.
	std::vector<std::size_t> Simplify(const std::vector<Sample> &samples, const std::vector<Transform> &values, int path) const
	{
		const auto error = [&](std::size_t from, std::size_t to, std::size_t k) {
			const double amount = (samples[k].time - samples[from].time) / (samples[to].time - samples[from].time);
			const auto &a = values[from];
			const auto &b = values[to];
			if (path == 0)
				return Length(a.translation + (b.translation - a.translation) * amount - values[k].translation) / options_.positionTolerance;
			if (path == 2)
				return Length(a.scale + (b.scale - a.scale) * amount - values[k].scale) / options_.scaleTolerance;
			return RotationError(Slerp(a.rotation, b.rotation, amount), values[k].rotation) / options_.rotationTolerance;
		};
		std::vector<bool> keep(values.size(), false);
		keep.front() = keep.back() = true;
		std::vector<std::pair<std::size_t, std::size_t>> pending = {{0, values.size() - 1}};
		while (!pending.empty())
		{
			const auto [from, to] = pending.back();
			pending.pop_back();
			double worst = 1;
			std::size_t split = 0;
			for (std::size_t k = from + 1; k < to; ++k)
			{
				const double value = error(from, to, k);
				if (value > worst)
				{
					worst = value;
					split = k;
				}
			}
			if (split)
			{
				keep[split] = true;
				pending.push_back({from, split});
				pending.push_back({split, to});
			}
		}
		std::vector<std::size_t> kept;
		for (std::size_t k = 0; k < values.size(); ++k)
			if (keep[k]) kept.push_back(k);
		return kept;
	}

	void Channels(const AnimationClip &source, const std::vector<Sample> &samples, const std::vector<Index> &animated)
	{
		// Every animated node keeps all three channels: authoring tools rebuild
		// node rest transforms from the skin's bind pose, so a node without a
		// channel would not keep its source pose.
		struct NodeChannels
		{
			std::vector<Transform> values;
			std::vector<std::size_t> kept[3];
		};
		std::vector<NodeChannels> nodes(animated.size());
		std::atomic<std::size_t> next{0};
		const auto work = [&] {
			for (std::size_t n = next++; n < animated.size(); n = next++)
			{
				auto &node = nodes[n];
				node.values.reserve(samples.size());
				for (const auto &sample : samples) node.values.push_back(sample.locals[n]);
				for (std::size_t i = 1; i < node.values.size(); ++i)
				{
					auto &q = node.values[i].rotation;
					const auto &p = node.values[i - 1].rotation;
					if (q.x * p.x + q.y * p.y + q.z * p.z + q.w * p.w < 0) q = {-q.x, -q.y, -q.z, -q.w};
				}
				for (int path = 0; path < 3; ++path) node.kept[path] = Simplify(samples, node.values, path);
			}
		};
		std::vector<std::thread> threads;
		for (unsigned worker = 1; worker < std::min(std::max(1u, std::thread::hardware_concurrency()), 16u); ++worker)
			threads.emplace_back(work);
		work();
		for (auto &thread : threads) thread.join();

		std::vector<std::string> channels, samplers;
		for (std::size_t n = 0; n < animated.size(); ++n)
			for (int path = 0; path < 3; ++path)
			{
				std::vector<float> input, output;
				for (const auto k : nodes[n].kept[path])
				{
					input.push_back(static_cast<float>(samples[k].time));
					const auto &t = nodes[n].values[k];
					if (path == 0) output.insert(output.end(), {float(t.translation.x), float(t.translation.y), float(t.translation.z)});
					else if (path == 1) output.insert(output.end(), {float(t.rotation.x), float(t.rotation.y), float(t.rotation.z), float(t.rotation.w)});
					else output.insert(output.end(), {float(t.scale.x), float(t.scale.y), float(t.scale.z)});
				}
				const auto in = writer_.Floats(input, 1, "SCALAR", true);
				const auto out = writer_.Floats(output, path == 1 ? 4 : 3, path == 1 ? "VEC4" : "VEC3", false);
				samplers.push_back("{\"input\":" + std::to_string(in) + ",\"output\":" + std::to_string(out) + ",\"interpolation\":\"LINEAR\"}");
				static const char *names[] = {"translation", "rotation", "scale"};
				channels.push_back("{\"sampler\":" + std::to_string(samplers.size() - 1) + ",\"target\":{\"node\":" +
					std::to_string(animated[n]) + ",\"path\":\"" + names[path] + "\"}}");
			}
		if (channels.empty()) return;
		animations_.push_back("{\"name\":" + writer_.Quote(source.name) + ",\"channels\":[" + Writer::Join(channels) +
			"],\"samplers\":[" + Writer::Join(samplers) + "]}");
	}

	std::string SceneExtras() const
	{
		std::vector<std::string> members;
		if (!asset_.sourceMotionRanges.empty() && options_.animations)
		{
			std::string ranges;
			for (const auto &range : asset_.sourceMotionRanges)
				ranges += (ranges.empty() ? "" : ",") + Number(range.x) + "," + Number(range.y);
			members.push_back("\"priston_motion_ranges\":[" + ranges + "]");
		}
		if (!asset_.authoredBounds.empty)
		{
			const auto &low = asset_.authoredBounds.minimum;
			const auto &high = asset_.authoredBounds.maximum;
			members.push_back("\"priston_bounds\":" + Array({low.x, low.y, -high.z, high.x, high.y, -low.z}, true));
		}
		if (asset_.hasAuthoredPivot)
		{
			const auto pivot = Mirror(asset_.authoredPivot);
			members.push_back("\"priston_pivot\":" + Array({pivot.x, pivot.y, pivot.z}, true));
		}
		for (const auto &extra : options_.sceneExtras) members.push_back(writer_.Quote(extra.first) + ":" + extra.second);
		return members.empty() ? std::string() : ",\"extras\":{" + Writer::Join(members) + "}";
	}

	std::shared_ptr<const Model> model_;
	const Asset &asset_;
	Writer writer_;
	const GlbExportOptions &options_;
	std::vector<Matrix> world_;
	std::vector<GltfNode> nodes_;
	std::vector<bool> hasParent_;
	std::vector<std::string> meshes_, skins_, materials_, textures_, images_, samplers_, animations_, lights_;
	std::map<Index, std::optional<std::size_t>> imageTextures_;
	std::vector<bool> blended_;
	std::vector<Index> materialIndex_;
	bool unlit_ = false;
	bool clearcoat_ = false, sheen_ = false, transmission_ = false;
	bool transformed_ = false;
};
}

GlbExport ExportGlb(std::shared_ptr<const Model> model, const GlbExportOptions &options)
{
	Require(model != nullptr, "GLB export needs a model");
	GlbExport result;
	result.bytes = Exporter(std::move(model), options, result).Run();
	return result;
}
}
