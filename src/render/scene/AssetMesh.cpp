#include "render/scene/RenderMesh.h"
#include "render/scene/MeshLod.h"
#include "render/scene/RenderMath.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstring>
#include <limits>
#include <map>
#include <tuple>
#include <unordered_map>

namespace Priston::Render
{
namespace
{
std::atomic<std::uint64_t> nextAssetTopologyRevision{0};

float RenderFloat(double value)
{
    if (!std::isfinite(value) || std::abs(value) > std::numeric_limits<float>::max())
        throw smLib3d::Error("Asset value exceeds the renderer's finite float range");
    return static_cast<float>(value);
}

constexpr unsigned kNoSlot = ~0u;

// The stage each core physically based map always takes.
unsigned FixedSlot(const smLib3d::Material &material, smLib3d::TextureSemantic semantic)
{
    switch (semantic)
    {
    case smLib3d::TextureSemantic::BaseColor: return 0;
    case smLib3d::TextureSemantic::Normal: return 1;
    case smLib3d::TextureSemantic::Roughness: return 2;
    case smLib3d::TextureSemantic::Metallic: return 3;
    case smLib3d::TextureSemantic::Occlusion: return 4;
    case smLib3d::TextureSemantic::Emissive: return 5;
    case smLib3d::TextureSemantic::Height: return 6;
    case smLib3d::TextureSemantic::Lightmap: return 7;
    default:
        if (semantic < smLib3d::TextureSemantic::Clearcoat)
            throw smLib3d::Error("Unsupported PBR texture semantic: " + material.name);
        return kNoSlot;
    }
}

// Layer maps take the stages their material leaves free, in binding order;
// stage 0 always stays the base colour's (shadow cutouts and the ray scene
// read it).
unsigned MaterialSlot(const smLib3d::Material &material, unsigned binding)
{
    if (material.model == smLib3d::MaterialModel::Priston)
        return binding;
    const auto fixed = FixedSlot(material, material.textures[binding].semantic);
    if (fixed != kNoSlot)
        return fixed;
    unsigned used = 1;
    for (const auto &other : material.textures)
        if (const auto slot = FixedSlot(material, other.semantic); slot != kNoSlot)
            used |= 1u << slot;
    for (unsigned index = 0; index < material.textures.size(); ++index)
    {
        if (FixedSlot(material, material.textures[index].semantic) != kNoSlot)
            continue;
        unsigned slot = 0;
        while (slot < kMaxMaterialTextureStages && ((used >> slot) & 1u))
            ++slot;
        if (slot >= kMaxMaterialTextureStages)
            throw smLib3d::Error("Material layer maps exceed its free texture stages: " + material.name);
        used |= 1u << slot;
        if (index == binding)
            return slot;
    }
    throw smLib3d::Error("Material texture binding out of range: " + material.name);
}

bool ScalarSemantic(smLib3d::TextureSemantic semantic)
{
    return semantic == smLib3d::TextureSemantic::Roughness || semantic == smLib3d::TextureSemantic::Metallic ||
        semantic == smLib3d::TextureSemantic::Occlusion || semantic == smLib3d::TextureSemantic::Height ||
        semantic == smLib3d::TextureSemantic::Clearcoat || semantic == smLib3d::TextureSemantic::ClearcoatRoughness ||
        semantic == smLib3d::TextureSemantic::SheenRoughness || semantic == smLib3d::TextureSemantic::DiffuseTransmission;
}

bool NormalSemantic(smLib3d::TextureSemantic semantic)
{
    return semantic == smLib3d::TextureSemantic::Normal || semantic == smLib3d::TextureSemantic::ClearcoatNormal;
}

MaterialDescriptor Describe(const smLib3d::Material &material, const std::vector<AssetTextureReads> &reads)
{
    MaterialDescriptor result;
    std::fill(std::begin(result.textureUsage), std::end(result.textureUsage),
        material.model == smLib3d::MaterialModel::Priston ? AssetTextureUsage::PristonColor : AssetTextureUsage::Source);
    if (material.textures.size() > kMaxMaterialTextureStages)
        throw smLib3d::Error("Material exceeds eight renderer texture bindings: " + material.name);
    result.animatedTexture = material.textureMode == 1 && !material.animationTextures.empty();
    if (result.animatedTexture)
        result.textureCount = std::max(1u, result.textureCount);
    result.blendMode = DecodeAssetBlendMode(static_cast<std::uint32_t>(material.blend));
    result.shadingModel = material.model == smLib3d::MaterialModel::Priston ? ShadingModel::Priston :
        material.model == smLib3d::MaterialModel::Unlit ? ShadingModel::Unlit : ShadingModel::MetallicRoughness;
    result.cullMode = material.doubleSided ? CullMode::None : CullMode::Back;
    result.baseColor[0] = RenderFloat(material.baseColor.x);
    result.baseColor[1] = RenderFloat(material.baseColor.y);
    result.baseColor[2] = RenderFloat(material.baseColor.z);
    result.baseColor[3] = RenderFloat(material.baseColor.w);
    result.emissive[0] = RenderFloat(material.emissive.x);
    result.emissive[1] = RenderFloat(material.emissive.y);
    result.emissive[2] = RenderFloat(material.emissive.z);
    result.roughness = RenderFloat(material.roughness);
    result.metallic = RenderFloat(material.metallic);
    result.normalScale = RenderFloat(material.normalScale);
    result.occlusionStrength = RenderFloat(material.occlusionStrength);
    result.alphaCutoff = RenderFloat(material.alphaCutoff);
    result.alphaMode = static_cast<unsigned>(material.alphaMode);
    const auto &layers = material.layers;
    result.clearcoat = RenderFloat(layers.clearcoat);
    result.clearcoatRoughness = RenderFloat(layers.clearcoatRoughness);
    result.clearcoatNormalScale = RenderFloat(layers.clearcoatNormalScale);
    result.sheenColor[0] = RenderFloat(layers.sheenColor.x);
    result.sheenColor[1] = RenderFloat(layers.sheenColor.y);
    result.sheenColor[2] = RenderFloat(layers.sheenColor.z);
    result.sheenRoughness = RenderFloat(layers.sheenRoughness);
    result.diffuseTransmission = RenderFloat(layers.diffuseTransmission);
    result.diffuseTransmissionColor[0] = RenderFloat(layers.diffuseTransmissionColor.x);
    result.diffuseTransmissionColor[1] = RenderFloat(layers.diffuseTransmissionColor.y);
    result.diffuseTransmissionColor[2] = RenderFloat(layers.diffuseTransmissionColor.z);
    result.subsurface[0] = RenderFloat(layers.subsurface.x);
    result.subsurface[1] = RenderFloat(layers.subsurface.y);
    result.subsurface[2] = RenderFloat(layers.subsurface.z);
    if (result.shadingModel != ShadingModel::Priston && material.alphaMode == smLib3d::AlphaMode::Source)
        result.alphaMode = static_cast<unsigned>(material.blend == smLib3d::BlendMode::Alpha ?
            smLib3d::AlphaMode::Blend : material.opacityMap ? smLib3d::AlphaMode::Mask : smLib3d::AlphaMode::Opaque);
    result.mapOpacity = material.opacityMap || material.alphaMode == smLib3d::AlphaMode::Mask;
    const bool occludes = BlendOccludes(result.blendMode);
    result.latePass = material.opacityMap || material.baseColor.w != 1 || material.alphaMode == smLib3d::AlphaMode::Blend ||
        !occludes;
    // FILE32 stores float transparency. Comparing reconstructed opacity with
    // double 0.8 changes the depth policy exactly at the authored 0.2f boundary.
    result.writesDepth = static_cast<float>(1 - material.baseColor.w) <= 0.2f && occludes;
    if (result.shadingModel != ShadingModel::Priston)
    {
        const bool blended = result.alphaMode == static_cast<unsigned>(smLib3d::AlphaMode::Blend);
        result.mapOpacity = result.alphaMode == static_cast<unsigned>(smLib3d::AlphaMode::Mask);
        result.latePass = blended;
        result.writesDepth = !blended;
        result.blendMode = blended ? BlendMode::Alpha : BlendMode::Opaque;
    }
    result.renderLatter = (material.surfaceFlags & smLib3d::SurfaceRenderLatter) != 0;
    // Blinking colour replaces the displacement in the classic renderer.
    if ((material.renderFlags & 0x4000) == 0)
        result.displacement = MaterialDisplacement(material.displacementEffect);
    for (unsigned bindingIndex = 0; bindingIndex < material.textures.size(); ++bindingIndex)
    {
        const auto stage = MaterialSlot(material, bindingIndex);
        if (result.textureBindingIndex[stage] >= 0)
            throw smLib3d::Error("Duplicate material texture semantic: " + material.name);
        const auto &binding = material.textures[bindingIndex];
        result.textureCount = std::max(result.textureCount, stage + 1);
        result.textureBindingIndex[stage] = static_cast<int>(bindingIndex);
        result.textureFormState[stage] = binding.coordinateEffect;
        result.textureOperation[stage] = DecodeAssetTextureOperation(binding.blendOperation);
        result.textureSemantic[stage] = static_cast<unsigned>(binding.semantic);
        result.textureUsage[stage] = ResolveAssetTextureUsage(material, binding.semantic, binding.channel, binding.texture, reads);
        result.textureChannel[stage] = IsScalarUsage(result.textureUsage[stage]) ? 0u : binding.channel;
        if (binding.semantic >= smLib3d::TextureSemantic::Clearcoat && result.shadingModel != ShadingModel::Priston)
        {
            auto &layerStage = result.layerStages[static_cast<unsigned>(binding.semantic) -
                static_cast<unsigned>(smLib3d::TextureSemantic::Clearcoat)];
            if (layerStage >= 0)
                throw smLib3d::Error("Duplicate material texture semantic: " + material.name);
            layerStage = static_cast<int>(stage);
        }
        auto address = [](std::uint32_t code) {
            switch (code)
            {
            case 10497: return TextureAddress::Repeat;
            case 33071: return TextureAddress::Clamp;
            case 33648: return TextureAddress::Mirror;
            default: throw smLib3d::Error("Unsupported material texture address mode");
            }
        };
        auto &sampling = result.textureSampling[stage];
        sampling.u = address(binding.wrapS); sampling.v = address(binding.wrapT);
        if (binding.magFilter != 9728 && binding.magFilter != 9729)
            throw smLib3d::Error("Unsupported material magnification filter");
        sampling.magLinear = binding.magFilter == 9729;
        switch (binding.minFilter)
        {
        case 9728: sampling.minLinear = false; sampling.mip = MipFilter::None; break;
        case 9729: sampling.minLinear = true; sampling.mip = MipFilter::None; break;
        case 9984: sampling.minLinear = false; sampling.mip = MipFilter::Nearest; break;
        case 9985: sampling.minLinear = true; sampling.mip = MipFilter::Nearest; break;
        case 9986: sampling.minLinear = false; sampling.mip = MipFilter::Linear; break;
        case 9987: sampling.minLinear = true; sampling.mip = MipFilter::Linear; break;
        default: throw smLib3d::Error("Unsupported material minification filter");
        }
        if (binding.semantic == smLib3d::TextureSemantic::Normal)
            result.derivativeNormalFrame = binding.uvSet != 0 || binding.rotation != 0 ||
                binding.scale.x != 1 || binding.scale.y != 1;
    }
    // Validation guarantees one transform for every map on the height map's UV
    // set; the lightmap keeps its baked texels.
    if (result.shadingModel != ShadingModel::Priston && material.heightScale > 0 && result.textureBindingIndex[6] >= 0)
    {
        result.heightScale = RenderFloat(material.heightScale);
        const auto uvSet = material.textures[static_cast<std::size_t>(result.textureBindingIndex[6])].uvSet;
        for (unsigned stage = 0; stage < kMaxMaterialTextureStages; ++stage)
        {
            if (result.textureBindingIndex[stage] < 0)
                continue;
            const auto &binding = material.textures[static_cast<std::size_t>(result.textureBindingIndex[stage])];
            if (binding.semantic != smLib3d::TextureSemantic::Lightmap && binding.uvSet == uvSet)
                result.parallaxStages |= 1u << stage;
        }
    }
    return result;
}
}

std::vector<AssetTextureReads> ClassifyAssetTextureReads(const smLib3d::Asset &asset)
{
    std::vector<AssetTextureReads> reads(asset.textures.size());
    for (const auto &material : asset.materials)
    {
        if (material.model == smLib3d::MaterialModel::Priston) continue;
        for (const auto &binding : material.textures)
        {
            if (binding.texture >= reads.size() || NormalSemantic(binding.semantic)) continue;
            if (ScalarSemantic(binding.semantic) && binding.channel < 4)
                reads[binding.texture].scalarChannels |= static_cast<std::uint8_t>(1u << binding.channel);
            else
                reads[binding.texture].other = true;
        }
        for (const auto frame : material.animationTextures)
            if (frame < reads.size()) reads[frame].other = true;
    }
    return reads;
}

AssetTextureUsage ResolveAssetTextureUsage(const smLib3d::Material &material, smLib3d::TextureSemantic semantic,
    std::uint32_t channel, smLib3d::Index texture, const std::vector<AssetTextureReads> &reads)
{
    if (material.model == smLib3d::MaterialModel::Priston) return AssetTextureUsage::PristonColor;
    if (NormalSemantic(semantic)) return AssetTextureUsage::Normal;
    if (!ScalarSemantic(semantic) || channel >= 4 || texture >= reads.size()) return AssetTextureUsage::Source;
    const auto &read = reads[texture];
    if (read.other || read.scalarChannels != (1u << channel)) return AssetTextureUsage::Source;
    return static_cast<AssetTextureUsage>(static_cast<unsigned>(AssetTextureUsage::ScalarR) + channel);
}

const smLib3d::Texture *ResolveAssetBatchTexture(const MeshBatch &batch, DWORD renderTime, unsigned stage)
{
    if (!batch.asset || batch.assetMaterial == smLib3d::NoIndex || stage >= batch.descriptor.textureCount)
        return nullptr;
    const auto &asset = batch.asset->Data();
    const auto &material = asset.materials[batch.assetMaterial];
    const auto binding = batch.descriptor.textureBindingIndex[stage];
    const auto texture = stage == 0 && batch.descriptor.animatedTexture ?
        smLib3d::AnimatedTexture(material, renderTime / 1000.0) :
        binding >= 0 ? material.textures[static_cast<std::size_t>(binding)].texture : smLib3d::NoIndex;
    if (texture == smLib3d::NoIndex) return nullptr;
    const auto &image = asset.textures[texture];
    // Priston's static directory-only entries mean no texture, rather than a
    // missing image. Preserve that distinction in color and shadow submission.
    // Animated frames follow the source's separate frame-selection contract.
    if (material.model == smLib3d::MaterialModel::Priston &&
        !(stage == 0 && batch.descriptor.animatedTexture) && image.encodedImage.empty() &&
        (image.path.empty() || image.path.back() == '/' || image.path.back() == '\\'))
        return nullptr;
    return &image;
}

void ActorFrameMesh::InitializeAsset(std::shared_ptr<const smLib3d::Model> model,
    const std::filesystem::path &directory, const std::vector<smLib3d::Index> *selection, DWORD hiddenMaterialMask)
{
    if (!model)
        throw smLib3d::Error("Renderer requires an immutable model");
    // Build into a replacement so rejected geometry cannot corrupt an existing instance.
    ActorFrameMesh next;
    next.asset_ = std::move(model);
    const auto &asset = next.asset_->Data();
    if (selection)
        for (const auto mesh : *selection)
            if (mesh >= asset.meshes.size())
                throw smLib3d::Error("Selected mesh is outside the model");
    const auto baseDirectory = std::make_shared<const std::filesystem::path>(directory);
    const auto textureReads = ClassifyAssetTextureReads(asset);
    // Corners are shared within a material run: a vertex's output slot is valid
    // while its stamp equals the run's generation.
    std::vector<unsigned> slots;
    std::vector<std::uint64_t> stamps;
    std::uint64_t generation = 0;
    struct UvTransform { unsigned stage; smLib3d::Index uvSet; double scaleU, scaleV, offsetU, offsetV, sine, cosine; };
    std::vector<UvTransform> transforms;
    const auto selected = [&](smLib3d::Index meshIndex) {
        return !selection || std::find(selection->begin(), selection->end(), meshIndex) != selection->end();
    };
    const auto drawn = [&](const smLib3d::Primitive &primitive) {
        const auto *material = primitive.material == smLib3d::NoIndex ? nullptr : &asset.materials[primitive.material];
        return primitive.indexCount && !(material && (!material->enabled || (material->renderFlags & hiddenMaterialMask)));
    };
    // Size the outputs first: the vertex streams are large and must not regrow.
    std::size_t vertexCount = 0, indexCount = 0, batchCount = 0;
    for (smLib3d::Index meshIndex = 0; meshIndex < asset.meshes.size(); ++meshIndex)
    {
        const auto &mesh = asset.meshes[meshIndex];
        if (!selected(meshIndex)) continue;
        slots.resize(std::max(slots.size(), mesh.positions.size()));
        stamps.resize(slots.size());
        for (const auto &primitive : mesh.primitives)
        {
            if (!drawn(primitive)) continue;
            ++generation;
            ++batchCount;
            indexCount += primitive.indexCount;
            for (smLib3d::Index index = primitive.firstIndex; index < primitive.firstIndex + primitive.indexCount; ++index)
                if (stamps[mesh.indices[index]] != generation)
                {
                    stamps[mesh.indices[index]] = generation;
                    ++vertexCount;
                }
        }
    }
    next.vertices_.reserve(vertexCount);
    next.assetVertices_.reserve(vertexCount);
    next.indices_.reserve(indexCount);
    next.batches_.reserve(batchCount);
    for (smLib3d::Index meshIndex = 0; meshIndex < asset.meshes.size(); ++meshIndex)
    {
        if (!selected(meshIndex))
            continue;
        const auto &mesh = asset.meshes[meshIndex];
        for (const auto &primitive : mesh.primitives)
        {
            const auto *material = primitive.material == smLib3d::NoIndex ? nullptr : &asset.materials[primitive.material];
            if (!drawn(primitive))
                continue;
            if (primitive.indexCount > std::numeric_limits<unsigned>::max() - next.indices_.size())
                throw smLib3d::Error("Mesh exceeds renderer index buffer capacity");
            MeshBatch batch{};
            batch.asset = next.asset_;
            batch.assetDirectory = baseDirectory;
            batch.assetMaterial = primitive.material;
            batch.materialIndex = material ? static_cast<int>(primitive.material) : -1;
            batch.firstIndex = static_cast<unsigned>(next.indices_.size());
            batch.indexCount = static_cast<unsigned>(primitive.indexCount);
            batch.hasSecondaryUv = mesh.uvSets.size() > 1;
            if (material)
                batch.descriptor = Describe(*material, textureReads);
            else
                batch.descriptor.shadingModel = ShadingModel::Unlit;
            batch.computedLight = material && material->model == smLib3d::MaterialModel::Priston &&
                mesh.vertexLighting != smLib3d::VertexLighting::Color;
            // Share corners within a material run; differing binding transforms
            // legitimately require different UV vertices across material runs.
            ++generation;
            transforms.clear();
            for (unsigned bindingIndex = 0; material && bindingIndex < material->textures.size(); ++bindingIndex)
            {
                const auto &binding = material->textures[bindingIndex];
                transforms.push_back({MaterialSlot(*material, bindingIndex), binding.uvSet, binding.scale.x, binding.scale.y,
                    binding.offset.x, binding.offset.y, std::sin(binding.rotation), std::cos(binding.rotation)});
            }
            for (smLib3d::Index index = primitive.firstIndex; index < primitive.firstIndex + primitive.indexCount; ++index)
            {
                const auto sourceIndex = mesh.indices[index];
                if (stamps[sourceIndex] == generation)
                {
                    next.indices_.push_back(slots[sourceIndex]);
                    continue;
                }
                if (next.vertices_.size() >= std::numeric_limits<unsigned>::max())
                    throw smLib3d::Error("Mesh exceeds renderer vertex buffer capacity");
                WorldVertex vertex{};
                const smLib3d::Vec4 color = mesh.colors.empty() ? smLib3d::Vec4{1, 1, 1, 1} : smLib3d::Vec4(mesh.colors[sourceIndex]);
                const double channels[] = {color.x, color.y, color.z, color.w};
                for (std::size_t channel = 0; channel < 4; ++channel)
                    vertex.light[channel] = static_cast<short>(std::clamp(std::round(channels[channel] * 255), -32768.0, 32767.0));
                // Equipment overlays can occupy an unbound Priston layer. Keep
                // its authored UVs even when the base material has one texture.
                if (!material || material->model == smLib3d::MaterialModel::Priston)
                    for (unsigned stage = 0; stage < std::min<std::size_t>(mesh.uvSets.size(), kMaxMaterialTextureStages); ++stage)
                    {
                        vertex.uv[stage][0] = RenderFloat(mesh.uvSets[stage][sourceIndex].x);
                        vertex.uv[stage][1] = RenderFloat(mesh.uvSets[stage][sourceIndex].y);
                    }
                for (const auto &transform : transforms)
                {
                    const auto uv = mesh.uvSets[transform.uvSet][sourceIndex];
                    const auto u = uv.x * transform.scaleU, v = uv.y * transform.scaleV;
                    vertex.uv[transform.stage][0] = RenderFloat(transform.offsetU + transform.cosine * u - transform.sine * v);
                    vertex.uv[transform.stage][1] = RenderFloat(transform.offsetV + transform.sine * u + transform.cosine * v);
                }
                if (material && material->textures.empty() && !mesh.uvSets.empty())
                {
                    vertex.uv[0][0] = RenderFloat(mesh.uvSets[0][sourceIndex].x);
                    vertex.uv[0][1] = RenderFloat(mesh.uvSets[0][sourceIndex].y);
                }
                const auto output = static_cast<unsigned>(next.vertices_.size());
                slots[sourceIndex] = output;
                stamps[sourceIndex] = generation;
                next.indices_.push_back(output);
                next.vertices_.push_back(vertex);
                next.assetVertices_.push_back({meshIndex, sourceIndex, batch.computedLight});
            }
            OptimizeBatchTriangleOrder(batch, next.indices_.data() + batch.firstIndex, next.vertices_.size());
            next.batches_.push_back(std::move(batch));
        }
    }
    smLib3d::Pose rest(next.asset_);
    next.UpdateAssetPose(rest);
    next.assetTopologyRevision_ = nextAssetTopologyRevision.fetch_add(1, std::memory_order_relaxed) + 1;
    *this = std::move(next);
}

bool ActorFrameMesh::BuildSkinningSource(std::vector<SkinnedVertex> &vertices,
    std::vector<SkinningNode> &nodes) const
{
    vertices.clear();
    nodes.clear();
    if (!asset_ || Empty()) return false;
    std::vector<SkinnedVertex> source;
    std::vector<SkinningNode> palette{{smLib3d::NoIndex, false}};
    std::map<std::pair<smLib3d::Index, bool>, unsigned> slots{{{smLib3d::NoIndex, false}, 0}};
    auto slot = [&](smLib3d::Index node, bool skin) {
        const auto key = std::make_pair(node, skin);
        const auto found = slots.find(key);
        if (found != slots.end()) return found->second;
        const auto index = static_cast<unsigned>(palette.size());
        if (index == kMaxSkinningBones) return kMaxSkinningBones;
        palette.push_back({node, skin});
        slots.emplace(key, index);
        return index;
    };
    source.reserve(assetVertices_.size());
    for (std::size_t i = 0; i < assetVertices_.size(); ++i)
    {
        const auto &reference = assetVertices_[i];
        const auto &mesh = asset_->Data().meshes[reference.mesh];
        const auto index = reference.vertex;
        SkinnedVertex vertex;
        const auto position = mesh.positions[index];
        vertex.position[0] = RenderFloat(position.x);
        vertex.position[1] = RenderFloat(position.y);
        vertex.position[2] = RenderFloat(position.z);
        if (!mesh.normals.empty())
        {
            const auto normal = mesh.normals[index];
            vertex.normal[0] = RenderFloat(normal.x);
            vertex.normal[1] = RenderFloat(normal.y);
            vertex.normal[2] = RenderFloat(normal.z);
        }
        if (!mesh.tangents.empty())
        {
            const auto tangent = mesh.tangents[index];
            vertex.tangent[0] = RenderFloat(tangent.x);
            vertex.tangent[1] = RenderFloat(tangent.y);
            vertex.tangent[2] = RenderFloat(tangent.z);
            vertex.tangent[3] = RenderFloat(tangent.w);
        }
        std::copy(std::begin(vertices_[i].light), std::end(vertices_[i].light), vertex.light);
        for (unsigned stage = 0; stage < kMaxMaterialTextureStages; ++stage)
            std::copy(std::begin(vertices_[i].uv[stage]), std::end(vertices_[i].uv[stage]), vertex.uv[stage]);
        if (reference.authoredLighting)
        {
            const auto direction = mesh.lightingVectors[index];
            vertex.lightingVector[0] = RenderFloat(direction.x);
            vertex.lightingVector[1] = RenderFloat(direction.y);
            vertex.lightingVector[2] = RenderFloat(direction.z);
            vertex.lightingMode = mesh.vertexLighting == smLib3d::VertexLighting::PristonEndpoint ? 1.0f : 2.0f;
        }
        if (mesh.skin.empty())
        {
            const auto joint = slot(mesh.node, false);
            if (joint == kMaxSkinningBones) return false;
            vertex.joints[0] = static_cast<float>(joint);
            vertex.weights[0] = 1;
        }
        else
        {
            const auto range = mesh.skin[index];
            unsigned count = 0;
            for (smLib3d::Index influenceIndex = range.first; influenceIndex < range.first + range.count; ++influenceIndex)
            {
                const auto influence = mesh.influences[influenceIndex];
                if (influence.weight == 0) continue;
                if (count == kMaxVertexInfluences) return false;
                const auto joint = slot(influence.joint, true);
                if (joint == kMaxSkinningBones) return false;
                vertex.joints[count] = static_cast<float>(joint);
                vertex.weights[count++] = RenderFloat(influence.weight);
            }
        }
        source.push_back(vertex);
    }
    vertices = std::move(source);
    nodes = std::move(palette);
    return true;
}

void BuildSkinningPalette(const smLib3d::Pose &pose, const std::vector<SkinningNode> &nodes,
    std::vector<float> &palette, std::vector<ActorNormalMatrix> &normals,
    const POINT3D &lightDirection, double presentationScale, ActorSkinningParameters &parameters)
{
    if (nodes.size() > kMaxSkinningBones)
        throw smLib3d::Error("Skin palette exceeds GPU capacity");
    if (!std::isfinite(presentationScale) || presentationScale <= 0)
        throw smLib3d::Error("Model presentation scale must be positive and finite");
    const auto origin = pose.Source().Data().origin;
    parameters = {{RenderFloat(origin.x), RenderFloat(origin.y), RenderFloat(origin.z), 0},
        {RenderFloat(lightDirection.x), RenderFloat(lightDirection.y), RenderFloat(lightDirection.z), RenderFloat(256 / presentationScale)}};
    palette.resize(nodes.size() * 16);
    normals.resize(nodes.size());
    for (std::size_t i = 0; i < nodes.size(); ++i)
    {
        const auto binding = nodes[i];
        if ((binding.node != smLib3d::NoIndex && binding.node >= pose.World().size()) ||
            (binding.skin && binding.node == smLib3d::NoIndex))
            throw smLib3d::Error("Skin palette node is outside the model");
        const auto &matrix = binding.node == smLib3d::NoIndex ? pose.RootTransform() :
            binding.skin ? pose.SkinMatrices()[binding.node] : pose.World()[binding.node];
        const auto inverse = binding.skin ? pose.InverseSkinMatrices()[binding.node] :
            smLib3d::Inverse(matrix).value_or(smLib3d::Matrix{});
        for (unsigned column = 0; column < 4; ++column)
            for (unsigned row = 0; row < 4; ++row)
                palette[i * 16 + column * 4 + row] = RenderFloat(matrix(row, column));
        for (unsigned row = 0; row < 3; ++row)
        {
            for (unsigned column = 0; column < 3; ++column)
                normals[i].rows[row][column] = RenderFloat(inverse(column, row));
            normals[i].rows[row][3] = 0;
        }
    }
}

MeshLodInput StageMesh::LodInput() const
{
    return CaptureMeshLodInput(vertices_, indices_, batches_, nullptr, true);
}

bool StageMesh::ApplyLods(const MeshLodLevels &levels)
{
    return AppendLodLevels(indices_, batches_, vertices_.size(), levels);
}

MeshLodInput ActorFrameMesh::LodInput() const
{
    if (!asset_ || assetVertices_.size() != vertices_.size())
        return {};
    const auto &asset = asset_->Data();
    std::vector<std::uint32_t> regions(vertices_.size());
    for (std::size_t index = 0; index < assetVertices_.size(); ++index)
    {
        const auto source = assetVertices_[index];
        const auto &mesh = asset.meshes[source.mesh];
        std::uint32_t region = static_cast<std::uint32_t>(mesh.node);
        if (!mesh.skin.empty())
        {
            const auto range = mesh.skin[source.vertex];
            double strongest = 0;
            for (smLib3d::Index influence = range.first; influence < range.first + range.count; ++influence)
                if (mesh.influences[influence].weight > strongest)
                {
                    strongest = mesh.influences[influence].weight;
                    region = static_cast<std::uint32_t>(mesh.influences[influence].joint);
                }
        }
        regions[index] = region;
    }
    return CaptureMeshLodInput(vertices_, indices_, batches_, &regions);
}

bool ActorFrameMesh::ApplyLods(const MeshLodLevels &levels)
{
    if (!AppendLodLevels(indices_, batches_, vertices_.size(), levels))
        return false;
    assetTopologyRevision_ = nextAssetTopologyRevision.fetch_add(1, std::memory_order_relaxed) + 1;
    return true;
}

void SmoothFacetedNormals(std::vector<WorldVertex> &vertices, const std::vector<unsigned int> &indices,
    const std::vector<bool> &eligible, float creaseDegrees)
{
    struct Corner
    {
        std::array<std::uint32_t, 3> position;
        std::array<float, 3> normal;
        float weight;
    };
    const auto bits = [](float value) { std::uint32_t result; std::memcpy(&result, &value, 4); return result; };
    const auto unit = [](float x, float y, float z) {
        const float length = std::sqrt(x * x + y * y + z * z);
        return length > 0 ? std::array<float, 3>{x / length, y / length, z / length} : std::array<float, 3>{};
    };
    std::vector<Corner> corners;
    corners.reserve(indices.size());
    for (std::size_t first = 0; first + 2 < indices.size(); first += 3)
    {
        const unsigned triangle[3] = {indices[first], indices[first + 1], indices[first + 2]};
        if (!eligible[triangle[0]] || !eligible[triangle[1]] || !eligible[triangle[2]]) continue;
        // Every corner of an eligible triangle carries its plane normal.
        const auto &flat = vertices[triangle[0]];
        const auto normal = unit(flat.nx, flat.ny, flat.nz);
        if (normal[0] == 0 && normal[1] == 0 && normal[2] == 0) continue;
        for (unsigned corner = 0; corner < 3; ++corner)
        {
            const auto &p = vertices[triangle[corner]];
            const auto &q = vertices[triangle[(corner + 1) % 3]];
            const auto &r = vertices[triangle[(corner + 2) % 3]];
            const auto u = unit(q.x - p.x, q.y - p.y, q.z - p.z), v = unit(r.x - p.x, r.y - p.y, r.z - p.z);
            const float angle = std::acos(std::clamp(u[0] * v[0] + u[1] * v[1] + u[2] * v[2], -1.0f, 1.0f));
            if (!(angle > 0)) continue;
            corners.push_back({{bits(p.x), bits(p.y), bits(p.z)}, normal, angle});
        }
    }
    std::sort(corners.begin(), corners.end(), [](const Corner &a, const Corner &b) { return a.position < b.position; });
    std::vector<std::pair<std::array<std::uint32_t, 3>, unsigned>> targets;
    targets.reserve(vertices.size());
    for (unsigned index = 0; index < vertices.size(); ++index)
        if (eligible[index])
            targets.push_back({{bits(vertices[index].x), bits(vertices[index].y), bits(vertices[index].z)}, index});
    std::sort(targets.begin(), targets.end());
    const float threshold = std::cos(creaseDegrees * 3.14159265358979f / 180.0f);
    auto group = corners.begin();
    for (const auto &[position, index] : targets)
    {
        while (group != corners.end() && group->position < position) ++group;
        auto &vertex = vertices[index];
        const auto own = unit(vertex.nx, vertex.ny, vertex.nz);
        float sum[3] = {};
        for (auto corner = group; corner != corners.end() && corner->position == position; ++corner)
            if (corner->normal[0] * own[0] + corner->normal[1] * own[1] + corner->normal[2] * own[2] >= threshold)
                for (int axis = 0; axis < 3; ++axis) sum[axis] += corner->normal[axis] * corner->weight;
        const auto smooth = unit(sum[0], sum[1], sum[2]);
        if (smooth[0] != 0 || smooth[1] != 0 || smooth[2] != 0)
        {
            vertex.nx = smooth[0];
            vertex.ny = smooth[1];
            vertex.nz = smooth[2];
        }
    }
}

bool StageMesh::BuildFromAsset(std::shared_ptr<const smLib3d::Model> model,
    const std::filesystem::path &directory, DWORD hiddenMaterialMask)
{
    if (!model || model->Data().kind != smLib3d::AssetKind::Stage)
        throw smLib3d::Error("Terrain renderer requires a stage asset");
    // The shared native decoder owns materials, UV transforms and rest geometry.
    // Terrain only changes submission grouping for local lamps and culling.
    ActorFrameMesh geometry;
    geometry.InitializeAsset(std::move(model), directory, nullptr, hiddenMaterialMask);
    struct Bucket { MeshBatch batch; std::size_t triangles = 0; std::int64_t cellX = 0, cellZ = 0; bool native = false; std::size_t group = 0; };
    std::vector<Bucket> buckets;
    std::vector<std::uint32_t> triangleBuckets;
    triangleBuckets.reserve(geometry.Indices().size() / 3);
    using Key = std::tuple<smLib3d::Index, std::int64_t, std::int64_t, bool>;
    struct KeyHash
    {
        std::size_t operator()(const Key &key) const noexcept
        {
            std::uint64_t hash = std::get<0>(key) * 0x9E3779B97F4A7C15ull;
            hash = (hash ^ static_cast<std::uint64_t>(std::get<1>(key))) * 0xBF58476D1CE4E5B9ull;
            hash = (hash ^ static_cast<std::uint64_t>(std::get<2>(key))) * 0x94D049BB133111EBull;
            return static_cast<std::size_t>(hash ^ (hash >> 31) ^ static_cast<std::uint64_t>(std::get<3>(key)));
        }
    };
    std::unordered_map<Key, std::size_t, KeyHash> lookup;
    // Neighbouring triangles usually share a cell.
    Key lastKey;
    std::size_t lastBucket = 0;
    for (const auto &batch : geometry.Batches())
    {
        const auto &material = batch.descriptor;
        const auto *sourceMaterial = batch.assetMaterial == smLib3d::NoIndex ? nullptr :
            &batch.asset->Data().materials[batch.assetMaterial];
        // Native alpha modes, not the base color factor, decide blending.
        const bool solidAlpha = !sourceMaterial ? material.baseColor[3] == 1 :
            sourceMaterial->model != smLib3d::MaterialModel::Priston ||
            std::trunc(static_cast<float>(1 - sourceMaterial->baseColor.w) * 10000.0f) == 0;
        const bool local = (material.blendMode == BlendMode::Opaque || material.blendMode == BlendMode::Alpha) &&
            solidAlpha && !material.renderLatter;
        for (unsigned index = batch.firstIndex; index < batch.firstIndex + batch.indexCount; index += 3)
        {
            std::int64_t cellX = 0, cellZ = 0;
            if (local)
            {
                double x = 0, z = 0;
                for (unsigned corner = 0; corner < 3; ++corner)
                {
                    const auto &vertex = geometry.Vertices()[geometry.Indices()[index + corner]];
                    x += vertex.x; z += vertex.z;
                }
                // Three-vertex centroid in 512-world-unit cells; truncate toward
                // zero, including negative coordinates, as the field renderer did.
                x /= 3 * 512; z /= 3 * 512;
                if (x < std::numeric_limits<std::int64_t>::min() || x >= static_cast<double>(std::numeric_limits<std::int64_t>::max()) ||
                    z < std::numeric_limits<std::int64_t>::min() || z >= static_cast<double>(std::numeric_limits<std::int64_t>::max()))
                    throw smLib3d::Error("Terrain submission cell exceeds integer range");
                cellX = static_cast<std::int64_t>(x); cellZ = static_cast<std::int64_t>(z);
            }
            const Key key{batch.assetMaterial, cellX, cellZ, batch.hasSecondaryUv};
            if (buckets.empty() || key != lastKey)
            {
                auto found = lookup.emplace(key, buckets.size());
                if (found.second)
                    buckets.push_back({batch, 0, cellX, cellZ, local && sourceMaterial && sourceMaterial->model != smLib3d::MaterialModel::Priston});
                lastKey = key;
                lastBucket = found.first->second;
            }
            ++buckets[lastBucket].triangles;
            triangleBuckets.push_back(static_cast<std::uint32_t>(lastBucket));
        }
    }
    // Sparse native cells of one material join a 2048-unit cell: fewer draws,
    // and enough triangles for levels of detail. Classic stages keep their cells.
    // A group draws its first bucket's triangles, then its other buckets' in order.
    std::vector<std::size_t> groupHeads, groupTriangles;
    {
        const auto coarse = [](std::int64_t cell) { return cell >= 0 ? cell / 4 : -((-cell + 3) / 4); };
        std::unordered_map<Key, std::size_t, KeyHash> coarseLookup;
        for (std::size_t index = 0; index < buckets.size(); ++index)
        {
            auto &bucket = buckets[index];
            bucket.group = groupHeads.size();
            if (bucket.native && bucket.triangles < kMinLodTriangles)
            {
                const Key key{bucket.batch.assetMaterial, coarse(bucket.cellX), coarse(bucket.cellZ), bucket.batch.hasSecondaryUv};
                bucket.group = coarseLookup.emplace(key, groupHeads.size()).first->second;
            }
            if (bucket.group == groupHeads.size())
            {
                groupHeads.push_back(index);
                groupTriangles.push_back(0);
            }
            groupTriangles[bucket.group] += bucket.triangles;
        }
    }
    std::vector<MeshBatch> batches;
    batches.reserve(groupHeads.size());
    std::vector<std::size_t> groupCursor(groupHeads.size()), bucketCursor(buckets.size());
    std::size_t first = 0;
    for (std::size_t group = 0; group < groupHeads.size(); ++group)
    {
        groupCursor[group] = first;
        batches.push_back(std::move(buckets[groupHeads[group]].batch));
        batches.back().firstIndex = static_cast<unsigned>(first * 3);
        batches.back().indexCount = static_cast<unsigned>(groupTriangles[group] * 3);
        first += groupTriangles[group];
    }
    for (std::size_t index = 0; index < buckets.size(); ++index)
    {
        bucketCursor[index] = groupCursor[buckets[index].group];
        groupCursor[buckets[index].group] += buckets[index].triangles;
    }
    const auto &source = geometry.Indices();
    std::vector<unsigned> indices(source.size());
    std::size_t triangle = 0;
    for (const auto &batch : geometry.Batches())
        for (unsigned index = batch.firstIndex; index < batch.firstIndex + batch.indexCount; index += 3)
        {
            const auto target = bucketCursor[triangleBuckets[triangle++]]++ * 3;
            indices[target] = source[index];
            indices[target + 1] = source[index + 1];
            indices[target + 2] = source[index + 2];
        }
    auto vertices = std::move(geometry.vertices_);
    const auto &meshes = geometry.asset_->Data().meshes;
    std::vector<bool> planar(meshes.size()), eligible(vertices.size());
    for (std::size_t mesh = 0; mesh < meshes.size(); ++mesh)
        planar[mesh] = meshes[mesh].tangents.empty() && smLib3d::HasPlaneShadingNormals(meshes[mesh]);
    for (std::size_t vertex = 0; vertex < vertices.size(); ++vertex)
        eligible[vertex] = planar[geometry.assetVertices_[vertex].mesh];
    SmoothFacetedNormals(vertices, indices, eligible);
    UpdateBatchBounds(batches, vertices, indices);
    return SetData(vertices, indices, batches);
}

void ActorFrameMesh::UpdateAssetPose(const smLib3d::Pose &pose, const POINT3D *lightDirection,
    double presentationScale)
{
    if (!asset_ || &pose.Source() != asset_.get())
        throw smLib3d::Error("Renderer pose belongs to a different model");
    if (!std::isfinite(presentationScale) || presentationScale <= 0)
        throw smLib3d::Error("Model presentation scale must be positive and finite");
    smLib3d::Index currentMesh = smLib3d::NoIndex;
    for (std::size_t index = 0; index < assetVertices_.size(); ++index)
    {
        const auto source = assetVertices_[index];
        if (source.mesh != currentMesh)
        {
            pose.Skin(source.mesh, assetPositions_, &assetNormals_, &assetTangents_,
                lightDirection ? &assetLighting_ : nullptr);
            currentMesh = source.mesh;
        }
        const auto position = assetPositions_[source.vertex];
        const auto normal = assetNormals_.empty() ? smLib3d::Vec3{} : assetNormals_[source.vertex];
        auto &vertex = vertices_[index];
        if (lightDirection && source.authoredLighting)
        {
            // ObjectVertexScale was applied after authored light evaluation.
            // Remove only that draw scale, retaining animated/attachment scale.
            const auto direction = assetLighting_[source.vertex] * (256 / presentationScale);
            auto fixed = [](double value) {
                if (!std::isfinite(value) || value < std::numeric_limits<std::int32_t>::min() ||
                    value > std::numeric_limits<std::int32_t>::max())
                    throw smLib3d::Error("Posed light vector exceeds game fixed-point range");
                return static_cast<std::int64_t>(value);
            };
            EvaluatePristonVertexLight(fixed(direction.x), fixed(direction.y), fixed(direction.z),
                asset_->Data().meshes[source.mesh].vertexLighting == smLib3d::VertexLighting::PristonEndpoint,
                *lightDirection, vertex.light);
        }
        vertex.x = RenderFloat(position.x); vertex.y = RenderFloat(position.y); vertex.z = RenderFloat(position.z);
        vertex.nx = RenderFloat(normal.x); vertex.ny = RenderFloat(normal.y); vertex.nz = RenderFloat(normal.z);
        if (!assetTangents_.empty())
        {
            const auto tangent = assetTangents_[source.vertex];
            vertex.tangent[0] = RenderFloat(tangent.x); vertex.tangent[1] = RenderFloat(tangent.y);
            vertex.tangent[2] = RenderFloat(tangent.z); vertex.tangent[3] = RenderFloat(tangent.w);
        }
    }
    UpdateBatchBounds(batches_, vertices_, indices_);
}
}
