#include "ImportSupport.h"
#include "../third_party/cgltf/cgltf.h"

#include <cstdlib>
#include <cstring>
#include <map>

namespace smLib3d
{
namespace
{
using detail::Require;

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
			|| extension == "KHR_materials_emissive_strength" || extension == "KHR_mesh_quantization",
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
		asset.materials.push_back(std::move(material));
	}
}

std::vector<std::vector<Index>> ImportSkins(const cgltf_data &data, Asset &asset, ImportBudget &budget)
{
	std::vector<std::vector<Index>> skins(data.skins_count);
	for (cgltf_size i = 0; i < data.skins_count; ++i)
	{
		const auto &source = data.skins[i];
		std::vector<float> matrices;
		if (source.inverse_bind_matrices)
		{
			Require(source.inverse_bind_matrices->count == source.joints_count, "GLB inverse-bind count differs from joint count");
			matrices = Values(source.inverse_bind_matrices, cgltf_type_mat4, budget);
		}
		budget.Consume(source.joints_count, sizeof(Node) + sizeof(Index));
		for (cgltf_size joint = 0; joint < source.joints_count; ++joint)
		{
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
			const auto times = Values(sampler.input, cgltf_type_scalar, budget);
			const auto output = Values(sampler.output, rotation ? cgltf_type_vec4 : cgltf_type_vec3, budget);
			const std::size_t components = rotation ? 4 : 3;
			Require(!times.empty() && sampler.output->count == times.size() * (cubic ? 3 : 1), "GLB animation key counts differ");
			clip.duration = std::max(clip.duration, static_cast<double>(times.back()));
			budget.Consume(times.size(), rotation ? sizeof(RotationKey) : sizeof(VectorKey));
			for (std::size_t key = 0; key < times.size(); ++key)
			{
				Require(times[key] >= 0 && (key == 0 || times[key] > times[key - 1]), "GLB animation times must increase");
				const auto offset = key * components * (cubic ? 3 : 1);
				const auto *value = output.data() + offset + (cubic ? components : 0);
				if (rotation)
				{
					RotationKey destination;
					destination.time = times[key];
					destination.value = Normalize(Quaternion{value[0], value[1], value[2], value[3]});
					if (cubic)
					{
						destination.inTangent = Vector4(output.data() + offset);
						destination.outTangent = Vector4(value + components);
					}
					track.rotations.push_back(destination);
					track.rotationInterpolation = interpolation;
				}
				else
				{
					VectorKey destination;
					destination.time = times[key];
					destination.value = Vector3(value);
					if (cubic)
					{
						destination.inTangent = Vector3(output.data() + offset);
						destination.outTangent = Vector3(value + components);
					}
					if (input.target_path == cgltf_animation_path_type_translation)
					{
						track.translations.push_back(destination);
						track.translationInterpolation = interpolation;
					}
					else
					{
						Require(input.target_path == cgltf_animation_path_type_scale, "Unknown GLB animation channel");
						track.scales.push_back(destination);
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
		Require(!source.has_mesh_gpu_instancing && !source.light && !source.camera, "GLB importer currently accepts model nodes, not lights/cameras/instancing extensions");
		Node node;
		node.name = Name(source.name, "node_", i);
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
				mesh.name = asset.nodes[i].name + "/" + std::to_string(primitive);
				if (node.skin)
				{
					ImportWeights(source, skins[static_cast<std::size_t>(node.skin - data->skins)], mesh, budget);
				}
				if (mesh.normals.empty())
				{
					GenerateFlatNormals(mesh, budget);
				}
				if (mesh.tangents.empty() && !mesh.uvSets.empty())
				{
					Index normalUv = 0;
					if (material != NoIndex)
					{
						for (const auto &binding : asset.materials[material].textures)
						{
							if (binding.semantic == TextureSemantic::Normal)
							{
								normalUv = binding.uvSet;
							}
						}
					}
					GenerateTangents(mesh, normalUv);
				}
				asset.meshes.push_back(std::move(mesh));
			}
		}
	}
	Validate(asset, limits);
	return asset;
}
}
