#include "render/backends/vulkan/VulkanCore.h"
#include "render/backends/vulkan/VulkanGpuFrameProfiler.h"
#include "render/CompiledShaders.h"

#include <chrono>
#include <cstddef>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <cstring>
#include <initializer_list>
#include <stdexcept>
#include <thread>
#include <utility>
#include <vector>

namespace
{
using namespace Priston::Render;
using namespace Priston::Render::Vulkan;

void Require(bool condition, const char *message)
{
    if(!condition)
        throw std::runtime_error(message);
}

constexpr std::uint32_t kSize = 64;

struct TestVertex
{
    float position[3];
    float texCoord[2];
    float color[4];
    float specular[4];
    float fogColor[4];
    float fogAmount;
    float rhw;
};

struct UiConstants
{
    float ortho[16];
    float useTexture, alphaRef, outputLinear, padding;
};

VertexLayout UiLayout()
{
    VertexLayout layout;
    layout.bindings.push_back({0, sizeof(TestVertex), VK_VERTEX_INPUT_RATE_VERTEX});
    layout.attributes = {
        {0, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(TestVertex, position)},
        {1, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(TestVertex, texCoord)},
        {2, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(TestVertex, color)},
        {3, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(TestVertex, specular)},
        {4, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(TestVertex, fogColor)},
        {5, 0, VK_FORMAT_R32_SFLOAT, offsetof(TestVertex, fogAmount)},
        {6, 0, VK_FORMAT_R32_SFLOAT, offsetof(TestVertex, rhw)}};
    return layout;
}

// Pixel coordinates (top-left origin) to clip space, Direct3D style.
UiConstants PixelConstants(bool texture)
{
    UiConstants constants{};
    constants.ortho[0] = 2.0f / kSize;
    constants.ortho[5] = -2.0f / kSize;
    constants.ortho[10] = 1.0f;
    constants.ortho[12] = -1.0f;
    constants.ortho[13] = 1.0f;
    constants.ortho[15] = 1.0f;
    constants.useTexture = texture ? 1.0f : 0.0f;
    return constants;
}

std::vector<TestVertex> LeftHalf(const float color[4])
{
    const float points[6][2] = {{0, 0}, {32, 0}, {0, 64}, {32, 0}, {32, 64}, {0, 64}};
    std::vector<TestVertex> vertices(6);
    for(int index = 0; index < 6; ++index)
    {
        TestVertex &vertex = vertices[index];
        vertex = {};
        vertex.position[0] = points[index][0];
        vertex.position[1] = points[index][1];
        vertex.texCoord[0] = points[index][0] / 32.0f;
        vertex.texCoord[1] = points[index][1] / 64.0f;
        std::memcpy(vertex.color, color, sizeof(float) * 4);
        vertex.rhw = 1.0f;
    }
    return vertices;
}

const unsigned char *Pixel(const std::vector<unsigned char> &bytes, std::uint32_t x, std::uint32_t y)
{
    return &bytes[(static_cast<std::size_t>(y) * kSize + x) * 4];
}

bool Near(const unsigned char *pixel, int r, int g, int b)
{
    const auto close = [](int a, int e) { return a >= e - 2 && a <= e + 2; };
    return close(pixel[0], r) && close(pixel[1], g) && close(pixel[2], b);
}

void TestClearAndDraw(Device &device)
{
    ImageDesc desc;
    desc.width = desc.height = kSize;
    desc.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    auto target = device.CreateImage(desc, "core target");
    Require(target != nullptr, "target creation failed");
    Context &context = device.Immediate();
    context.SetRenderTarget(target.get());
    const float red[4] = {1.0f, 0.0f, 0.0f, 1.0f};
    context.ClearColor(0, red);
    std::vector<unsigned char> bytes;
    Require(device.ReadImage(*target, 0, 0, bytes) && bytes.size() == kSize * kSize * 4, "readback failed");
    Require(Near(Pixel(bytes, 5, 5), 255, 0, 0) && Near(Pixel(bytes, 60, 60), 255, 0, 0), "clear did not reach the target");

    Program program;
    Require(program.Create(device, CompiledShaders::UiVertex, &CompiledShaders::UiFragment, UiLayout()),
        "UI program creation failed");
    const float green[4] = {0.0f, 1.0f, 0.0f, 1.0f};
    const auto vertices = LeftHalf(green);
    const UploadRange vertexData = device.AllocateUpload(vertices.size() * sizeof(TestVertex));
    std::memcpy(vertexData.data, vertices.data(), vertices.size() * sizeof(TestVertex));
    Context &draw = device.Immediate();
    draw.SetRenderTarget(target.get());
    draw.SetProgram(&program);
    draw.SetBlend(BlendState{});
    draw.SetRaster(RasterState{});
    const UiConstants constants = PixelConstants(false);
    draw.SetUniform(0, &constants, sizeof(constants));
    draw.SetVertexBuffer(0, vertexData.buffer, vertexData.offset);
    draw.Draw(6);
    Require(device.ReadImage(*target, 0, 0, bytes), "readback after draw failed");
    Require(Near(Pixel(bytes, 5, 5), 0, 255, 0) && Near(Pixel(bytes, 5, 60), 0, 255, 0),
        "the left half was not drawn (or drawn upside down)");
    Require(Near(Pixel(bytes, 60, 5), 255, 0, 0), "the right half was overwritten");

    // A sampled texture: a blue 2x2 image modulates white.
    ImageDesc textureDesc;
    textureDesc.width = textureDesc.height = 2;
    textureDesc.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    auto texture = device.CreateImage(textureDesc, "core texture");
    Require(texture != nullptr, "texture creation failed");
    const unsigned char blue[16] = {0, 0, 255, 255, 0, 0, 255, 255, 0, 0, 255, 255, 0, 0, 255, 255};
    Context &upload = device.Immediate();
    upload.UploadImage(*texture, 0, 0, blue, sizeof(blue));
    const float white[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    const auto textured = LeftHalf(white);
    const UploadRange texturedData = device.AllocateUpload(textured.size() * sizeof(TestVertex));
    std::memcpy(texturedData.data, textured.data(), textured.size() * sizeof(TestVertex));
    upload.SetRenderTarget(target.get());
    upload.SetProgram(&program);
    const UiConstants textureConstants = PixelConstants(true);
    upload.SetUniform(0, &textureConstants, sizeof(textureConstants));
    upload.SetTexture(kVulkanTextureBindingBase + 0, texture.get(), device.DefaultSampler());
    upload.SetVertexBuffer(0, texturedData.buffer, texturedData.offset);
    upload.Draw(6);
    Require(device.ReadImage(*target, 0, 0, bytes), "readback after textured draw failed");
    Require(Near(Pixel(bytes, 10, 30), 0, 0, 255), "the texture was not sampled");
    // A texture ready for sampling that is written again leaves that state: the next draw waits for the write and
    // samples the new texels in the read-only layout.
    const unsigned char yellow[16] = {255, 255, 0, 255, 255, 255, 0, 255, 255, 255, 0, 255, 255, 255, 0, 255};
    const std::uint64_t barriersBeforeUpload = device.ImageBarriers();
    upload.UploadImage(*texture, 0, 0, yellow, sizeof(yellow));
    Require(device.ImageBarriers() == barriersBeforeUpload + 1, "the upload did not leave the sampled layout");
    const UploadRange rewrittenData = device.AllocateUpload(textured.size() * sizeof(TestVertex));
    std::memcpy(rewrittenData.data, textured.data(), textured.size() * sizeof(TestVertex));
    upload.SetRenderTarget(target.get());
    upload.ClearColor(0, red);
    upload.SetProgram(&program);
    upload.SetUniform(0, &textureConstants, sizeof(textureConstants));
    upload.SetTexture(kVulkanTextureBindingBase + 0, texture.get(), device.DefaultSampler());
    upload.SetVertexBuffer(0, rewrittenData.buffer, rewrittenData.offset);
    const std::uint64_t barriersBeforeDraw = device.ImageBarriers();
    upload.Draw(6);
    Require(device.ImageBarriers() > barriersBeforeDraw, "the rewritten texture was sampled without a barrier");
    // Sampling it again changes nothing.
    const std::uint64_t barriersBeforeRedraw = device.ImageBarriers();
    upload.Draw(6);
    Require(device.ImageBarriers() == barriersBeforeRedraw, "a texture ready for sampling was transitioned again");
    Require(device.ReadImage(*target, 0, 0, bytes), "readback after the rewritten texture's draw failed");
    Require(Near(Pixel(bytes, 10, 30), 255, 255, 0) && device.ValidationErrors() == 0,
        "a texture written after it was sampled was sampled without a barrier");

    // Alpha blending: a quarter-opaque green over red.
    const float quarterGreen[4] = {0.0f, 1.0f, 0.0f, 0.25f};
    const auto blended = LeftHalf(quarterGreen);
    const UploadRange blendedData = device.AllocateUpload(blended.size() * sizeof(TestVertex));
    std::memcpy(blendedData.data, blended.data(), blended.size() * sizeof(TestVertex));
    Context &blend = device.Immediate();
    const float red2[4] = {1.0f, 0.0f, 0.0f, 1.0f};
    blend.SetRenderTarget(target.get());
    blend.ClearColor(0, red2);
    BlendState alpha;
    alpha.enable = true;
    alpha.sourceColor = alpha.sourceAlpha = VK_BLEND_FACTOR_SRC_ALPHA;
    alpha.destinationColor = alpha.destinationAlpha = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    blend.SetProgram(&program);
    blend.SetBlendAll(alpha);
    blend.SetUniform(0, &constants, sizeof(constants));
    blend.SetVertexBuffer(0, blendedData.buffer, blendedData.offset);
    blend.Draw(6);
    blend.SetBlendAll(BlendState{});
    Require(device.ReadImage(*target, 0, 0, bytes), "readback after blended draw failed");
    std::printf("blended pixel %d %d %d %d\n", Pixel(bytes, 5, 5)[0], Pixel(bytes, 5, 5)[1], Pixel(bytes, 5, 5)[2],
        Pixel(bytes, 5, 5)[3]);
    Require(Near(Pixel(bytes, 5, 5), 191, 64, 0), "alpha blending did not mix the source by its alpha");

    // Mips: a blit chain from a cleared mip 0.
    ImageDesc mipDesc;
    mipDesc.width = mipDesc.height = 16;
    mipDesc.mipLevels = 5;
    mipDesc.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT |
        VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    auto mips = device.CreateImage(mipDesc, "core mips");
    Require(mips != nullptr, "mip image creation failed");
    Context &mipContext = device.Immediate();
    RenderTarget level0{mips.get(), 0, 0};
    mipContext.SetRenderTargets(&level0, 1, nullptr);
    mipContext.ClearColor(0, green);
    mipContext.GenerateMips(*mips);
    Require(device.ReadImage(*mips, 4, 0, bytes) && bytes.size() == 4 && Near(bytes.data(), 0, 255, 0),
        "the mip chain did not carry mip 0");
}

// A parallel context clears an image another thread records; the immediate
// context samples it in the same section and must see the clear, since the
// parallel commands run first.
void TestParallelRecording(Device &device)
{
    ImageDesc desc;
    desc.width = desc.height = kSize;
    desc.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    auto produced = device.CreateImage(desc, "parallel produced");
    auto target = device.CreateImage(desc, "parallel target");
    Require(produced && target, "parallel images creation failed");
    Program program;
    Require(program.Create(device, CompiledShaders::UiVertex, &CompiledShaders::UiFragment, UiLayout()),
        "UI program creation failed");
    Require(device.BeginFrame(), "parallel frame failed");
    const float green[4] = {0.0f, 1.0f, 0.0f, 1.0f}, red[4] = {1.0f, 0.0f, 0.0f, 1.0f};
    const float blue[4] = {0.0f, 0.0f, 1.0f, 1.0f}, white[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    Context &immediate = device.Immediate();
    immediate.SetRenderTarget(produced.get());
    immediate.ClearColor(0, green);
    immediate.TransitionForSampling(*produced);
    immediate.SetRenderTarget(target.get());
    immediate.ClearColor(0, blue);
    const auto vertices = LeftHalf(white);
    const UploadRange vertexData = device.AllocateUpload(vertices.size() * sizeof(TestVertex));
    std::memcpy(vertexData.data, vertices.data(), vertices.size() * sizeof(TestVertex));

    Require(!device.BeginParallel(kMaxParallelContexts + 1), "too many parallel contexts were accepted");
    Require(device.BeginParallel(1) && device.InParallel(), "parallel section did not begin");
    Require(device.Parallel(0).Slot() == 1 && device.Immediate().Slot() == 0, "context slots are wrong");
    device.Immediate().AssumeSampled(*produced);
    std::thread worker([&] {
        Context &context = device.Parallel(0);
        context.SetRenderTarget(produced.get());
        context.ClearColor(0, red);
        context.TransitionForSampling(*produced);
    });
    Context &draw = device.Immediate();
    draw.SetProgram(&program);
    draw.SetBlendAll(BlendState{});
    draw.SetRaster(RasterState{});
    const UiConstants constants = PixelConstants(true);
    draw.SetUniform(0, &constants, sizeof(constants));
    draw.SetTexture(kVulkanTextureBindingBase + 0, produced.get(), device.DefaultSampler());
    draw.SetVertexBuffer(0, vertexData.buffer, vertexData.offset);
    draw.Draw(6);
    draw.UnbindTextures(kVulkanTextureBindingBase + 0, 1);
    worker.join();
    device.EndParallel();
    Require(!device.InParallel(), "parallel section did not end");
    Require(device.EndFrame(), "parallel frame submission failed");
    std::vector<unsigned char> bytes;
    Require(device.ReadImage(*target, 0, 0, bytes), "parallel readback failed");
    Require(Near(Pixel(bytes, 5, 30), 255, 0, 0), "the immediate context ran before the parallel context");
    Require(Near(Pixel(bytes, 60, 30), 0, 0, 255), "the immediate context lost its bound target");
    Require(device.ReadImage(*produced, 0, 0, bytes) && Near(Pixel(bytes, 40, 40), 255, 0, 0),
        "the parallel clear did not reach its image");
}

void TestPrograms(Device &device)
{
    using namespace CompiledShaders;
    const std::pair<const CompiledShader *, const CompiledShader *> pairs[] = {
        {&UiVertex, &UiFragment},
        {&ProjectedVertex, &ProjectedFragment}, {&StageVertex, &StageFragment}, {&StageSkinnedVertex, &StageFragment},
        {&ShadowVertex, &ShadowFragment}, {&ShadowSkinnedVertex, &ShadowFragment}, {&MotionVertex, &MotionFragment},
        {&MotionSkinnedVertex, &MotionFragment}};
    for(const auto &pair : pairs)
    {
        Program program;
        Require(program.Create(device, *pair.first, pair.second), pair.first->name);
    }
    // Full-screen programs: their pipelines compile in the driver.
    // The filter, motion blur and depth of field compile one program per pass mode.
    const CompiledShader *fullscreen[] = {&FilterFragment0, &FilterFragment1, &FilterFragment2, &FilterFragment3,
        &FilterFragment4, &FilterFragment5, &FilterFragment6, &FilterFragment7, &FilterFragment8, &FilterFragment9,
        &FilterFragment10, &FilterFragment11, &FilterFragment12, &FilterFragment13, &EnvironmentFragment,
        &TemporalFragment, &AmbientOcclusionFragment, &AmbientOcclusionFilterFragment, &MotionBlurFragment0,
        &MotionBlurFragment1, &MotionBlurFragment2, &MotionBlurFragment3, &MotionBlurFragment4, &VolumetricFragment,
        &DepthOfFieldFragment0, &DepthOfFieldFragment1, &DepthOfFieldFragment2, &DepthOfFieldFragment3,
        &DepthOfFieldFragment4, &DepthOfFieldFragment5};
    std::array<BlendState, kMaxColorTargets> blend{};
    const VkFormat format = VK_FORMAT_R16G16B16A16_SFLOAT;
    for(const CompiledShader *fragment : fullscreen)
    {
        Program program;
        Require(program.Create(device, FullscreenVertex, fragment), fragment->name);
        Require(device.Pipeline(program, blend, &format, 1, VK_FORMAT_UNDEFINED, VK_SAMPLE_COUNT_1_BIT, false) !=
            VK_NULL_HANDLE, fragment->name);
    }
}

void ProfileFrame(Device &device, VulkanGpuFrameProfiler &profiler, std::uint64_t frame,
    std::initializer_list<GpuProfilePass> passes)
{
    Context &context = device.Immediate();
    profiler.BeginFrame(&context, frame);
    for(GpuProfilePass pass : passes)
    {
        profiler.Begin(&context, pass);
        profiler.End(&context, pass);
    }
    profiler.EndFrame(&context);
}

void TestGpuFrameProfiler(Device &device)
{
    GpuFrameProfileSample sample{};
    VulkanGpuFrameProfiler disabled;
    ProfileFrame(device, disabled, 1, {GpuProfilePass::World});
    device.Flush();
    Require(!disabled.Poll(&device.Immediate(), &sample), "disabled profiler emitted a sample");

    VulkanGpuFrameProfiler profiler;
    if(!profiler.Initialize(&device))
    {
        std::printf("No graphics timestamps; profiler case skipped\n");
        return;
    }
    Context &context = device.Immediate();
    profiler.BeginFrame(&context, 100);
    profiler.End(&context, GpuProfilePass::Post);
    profiler.Begin(&context, GpuProfilePass::Post);
    profiler.Begin(&context, GpuProfilePass::World);
    profiler.Begin(&context, GpuProfilePass::World);
    profiler.End(&context, GpuProfilePass::World);
    profiler.End(&context, GpuProfilePass::World);
    profiler.EndFrame(&context);
    device.Flush();
    Require(profiler.Poll(&device.Immediate(), &sample) && sample.frameId == 100 &&
        sample.validPassMask == GpuProfilePassBit(GpuProfilePass::World),
        "unmatched or repeated timestamp marker was recorded");

    for(std::uint64_t frame = 0; frame < 16; ++frame)
        ProfileFrame(device, profiler, frame, {GpuProfilePass::World});
    // Frame 16 aliases frame 0 in the ring and is skipped while frame 0 is pending.
    ProfileFrame(device, profiler, 16, {GpuProfilePass::World});
    device.Flush();
    std::uint32_t completedMask = 0;
    while(profiler.Poll(&device.Immediate(), &sample))
    {
        Require(sample.frameId < 16, "full profiler ring overwrote an in-flight frame");
        Require(sample.validPassMask == GpuProfilePassBit(GpuProfilePass::World),
            "world timestamp pass marker was lost");
        completedMask |= 1u << static_cast<std::uint32_t>(sample.frameId);
    }
    Require(completedMask == 0xffffu, "not every ring frame completed");

    ProfileFrame(device, profiler, 16, {GpuProfilePass::Ui, GpuProfilePass::PointShadows});
    device.Flush();
    Require(profiler.Poll(&device.Immediate(), &sample) && sample.frameId == 16 &&
        sample.validPassMask == (GpuProfilePassBit(GpuProfilePass::Ui) |
            GpuProfilePassBit(GpuProfilePass::PointShadows)),
        "profiler ring did not recover after polling");
    device.Flush();
    profiler.Shutdown();
}
}

// Pipeline recipes: a run writes those of the pipelines it created beside its pipeline cache, and the next run
// compiles them in a job as each program is created, so its first draw creates none.
void TestPipelinePrecompile()
{
    PipelineRecipe recipe;
    recipe.program = "UiVertex+UiFragment";
    recipe.colorCount = 2;
    recipe.colors = {VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_R16G16B16A16_SFLOAT};
    recipe.blend[1].enable = true;
    recipe.blend[1].sourceColor = VK_BLEND_FACTOR_SRC_ALPHA;
    recipe.blend[1].destinationColor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    recipe.blend[1].writeMask = VK_COLOR_COMPONENT_R_BIT;
    recipe.depth = VK_FORMAT_D32_SFLOAT;
    recipe.samples = VK_SAMPLE_COUNT_4_BIT;
    recipe.alphaToCoverage = true;
    PipelineRecipe decoded;
    Require(DecodePipelineRecipe(EncodePipelineRecipe(recipe), &decoded) &&
        EncodePipelineRecipe(decoded) == EncodePipelineRecipe(recipe) && decoded.program == recipe.program &&
        decoded.blend[1].destinationColor == VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA && decoded.samples == recipe.samples,
        "a pipeline recipe did not survive its line");
    for(const char *line : {"", "UiVertex", "UiVertex 2 37", "UiVertex 9 0 0 0", "UiVertex 0 126 1 x"})
        Require(!DecodePipelineRecipe(line, &decoded), "a malformed recipe line was accepted");

    const auto directory = std::filesystem::temp_directory_path() /
        ("priston-pipelines-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    SetPipelineCacheDirectory(directory);
    const auto draw = [](Device &device, Program &program, Image &target) {
        const float white[4] = {1.0f, 1.0f, 1.0f, 1.0f};
        const auto vertices = LeftHalf(white);
        const UploadRange data = device.AllocateUpload(vertices.size() * sizeof(TestVertex));
        std::memcpy(data.data, vertices.data(), vertices.size() * sizeof(TestVertex));
        Context &context = device.Immediate();
        context.SetRenderTarget(&target);
        context.SetProgram(&program);
        context.SetBlendAll(BlendState{});
        context.SetRaster(RasterState{});
        const UiConstants constants = PixelConstants(false);
        context.SetUniform(0, &constants, sizeof(constants));
        context.SetVertexBuffer(0, data.buffer, data.offset);
        context.Draw(6);
        std::vector<unsigned char> bytes;
        Require(device.ReadImage(target, 0, 0, bytes), "precompile fixture readback failed");
    };
    ImageDesc desc;
    desc.width = desc.height = kSize;
    desc.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    {
        Device device;
        Require(device.Initialize(nullptr, static_cast<int>(kSize), static_cast<int>(kSize), false, true),
            "first device failed");
        auto target = device.CreateImage(desc, "precompile target");
        Program program;
        Require(target && program.Create(device, CompiledShaders::UiVertex, &CompiledShaders::UiFragment, UiLayout()),
            "first program failed");
        draw(device, program, *target);
        Require(device.PipelinesCreated() >= 1 && device.PipelinesPrecompiled() == 0,
            "a run without recipes precompiled");
        program.Destroy();
        target.reset();
        device.Shutdown();
    }
    std::ifstream list(directory / "vulkan-pipelines.list");
    const std::string text{std::istreambuf_iterator<char>(list), std::istreambuf_iterator<char>()};
    Require(text.find("UiVertex+UiFragment ") != std::string::npos, "the run did not write its pipeline recipes");
    {
        Device device;
        Require(device.Initialize(nullptr, static_cast<int>(kSize), static_cast<int>(kSize), false, true),
            "second device failed");
        auto target = device.CreateImage(desc, "precompile target");
        Program program;
        Require(target && program.Create(device, CompiledShaders::UiVertex, &CompiledShaders::UiFragment, UiLayout()),
            "second program failed");
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(20);
        while(device.PipelinesPrecompiled() == 0 && std::chrono::steady_clock::now() < deadline)
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        const auto created = device.PipelinesCreated();
        draw(device, program, *target);
        Require(device.PipelinesPrecompiled() >= 1 && device.PipelinesCreated() == created,
            "the next run's first draw created a pipeline its recipe had precompiled");
        program.Destroy();
        target.reset();
        device.Shutdown();
    }
    SetPipelineCacheDirectory({});
    std::error_code ignored;
    std::filesystem::remove_all(directory, ignored);
}

int main()
{
    Device device;
    if(!device.Initialize(nullptr, static_cast<int>(kSize), static_cast<int>(kSize), false, true))
    {
        std::printf("No Vulkan 1.3 device; skipped\n");
        return 77;
    }
    int status = 0;
    try
    {
        std::printf("Vulkan device: %s (%s)\n", device.Info().renderer.c_str(), device.Info().version.c_str());
        TestClearAndDraw(device);
        TestPrograms(device);
        TestParallelRecording(device);
        TestGpuFrameProfiler(device);
    }
    catch(const std::exception &error)
    {
        std::fprintf(stderr, "%s\n", error.what());
        status = 1;
    }
    device.Shutdown();
    if(!status)
    {
        try
        {
            TestPipelinePrecompile();
        }
        catch(const std::exception &error)
        {
            std::fprintf(stderr, "%s\n", error.what());
            status = 1;
        }
    }
    return status;
}
