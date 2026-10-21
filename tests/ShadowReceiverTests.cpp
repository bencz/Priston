#include "render/backends/opengl/OpenGLRenderBackend.h"
#include "render/backends/opengl/OpenGLStageRenderer.h"
#include "render/passes/ShadowMaterialPolicy.h"
#include "LocalLightingChecks.h"
#include "PointShadowReceiverChecks.h"
#include "EnvironmentLightingChecks.h"
#include "SoftShadowChecks.h"
#include "ActorPresentationChecks.h"
#include "ProjectedMaterialChecks.h"
#include "OptionalShadowAllocationChecks.h"
#include "PostProcessResourceChecks.h"
#include "render/backends/opengl/OpenGLProjectedPrimitiveRenderer.h"
#include "render/backends/opengl/OpenGLVertexArray.h"
#include "render/backends/opengl/OpenGLSkinnedGeometry.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <vector>

class smCHAR;
smCHAR* CheckOtherPlayPosi(int,int,int) { throw std::runtime_error("unexpected collision"); }
DWORD GetSpeedSum(char*) { throw std::runtime_error("unexpected asset hash"); }
DWORD dwPlayTime = 0;

namespace
{
using namespace Priston::Render;
void Require(bool value, const char* message) { if(!value) throw std::runtime_error(message); }
struct Fixture
{
    OpenGLRenderBackend backend;
    OpenGLStageRenderer renderer;
    OpenGLProjectedPrimitiveRenderer projected;
    OpenGLMesh mesh;
    GLuint color = 0, depths[3] = {};
    GLuint pointAtlas = 0;
    std::vector<WorldBatchState> batches{1};
    std::vector<OpenGLBatchTextureSet> textures{1};
    StageShaderConstants constants{};
    FramePointLights frameLights{};
    int width = 128, height = 128;
    static constexpr int depthSize = 256;

    void Initialize(SDL_Window* window, int w, int h)
    {
        width=w; height=h;
        Require(backend.Initialize(window,w,h,false) && renderer.Initialize(&backend), "renderer failed");
        Require(projected.Initialize(&backend), "projected renderer failed");
        ShadingNormal(0,0,0);
        MeshBatch batch{}; batch.indexCount=3; batch.descriptor.textureCount=1;
        batch.descriptor.cullMode=CullMode::None;
        batches[0].geometry=batch; batches[0].baseTextureCount=1; batches[0].texturePresent[0]=true;
        batches[0].alphaTest=true;
        glGenTextures(1,&color); textures[0].stages[0]=color;
        glGenTextures(3,depths); renderer.SetShadowTextures(depths);
        for(int i=0;i<4;++i) constants.worldViewProjection[i*5]=1;
        constants.alphaRef=0.5f;
        constants.shadowParameters[0]=0.65f;
        constants.shadowParameters[1]=kShadowReceiverDepthBias;
        std::fill_n(constants.shadowCascadeTexel,3,1.0f/depthSize);
        constants.shadowParameters[3]=3;
        constants.shadowCascadeCoverage[0]=constants.shadowCascadeCoverage[1]=constants.shadowCascadeCoverage[2]=0.9f;
        constants.shadowCascadeCoverage[3]=0.08f;
    }
    template<std::size_t N>
    void DrawProjected(const std::array<ProjectedPrimitiveVertex, N>& vertices,
        const ProjectedPrimitiveState& state,
        const std::array<std::array<unsigned char, 4>, 8>& colors, float alphaRef,
        UiBlendMode blend = UiBlendMode::Opaque, UiDepthMode depth = UiDepthMode::Off, bool clear = true,
        const DecodedImage* texture = nullptr)
    {
        GLuint names[8]{};
        glGenTextures(8, names);
        UiTexture images[8]{};
        const UiTexture* bindings[8]{};
        for(unsigned i = 0; i < 8; ++i)
        {
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, names[i]);
            const bool image = i == 0 && texture;
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, image ? texture->width : 1, image ? texture->height : 1,
                0, GL_RGBA, GL_UNSIGNED_BYTE, image ? texture->rgba.data() : colors[i].data());
            images[i].texture = names[i]; images[i].width = images[i].height = 1;
            bindings[i] = &images[i];
        }
        if(clear) backend.Clear(0, 0, 0, 1);
        projected.Draw(&backend, vertices.data(), vertices.size(), bindings, state,
            blend, depth, alphaRef, width, height);
        glDeleteTextures(8, names);
    }
    DepthVisibilityRequest PrepareVisibility(std::uint64_t key) { return projected.PrepareDepthVisibility(&backend, key); }
    void IssueVisibility(const DepthVisibilityProbe& probe) { projected.IssueDepthVisibility(&backend, probe); }
    void FinishVisibility() { glFinish(); } // Test-only completion fence.
    void Alpha(unsigned mode)
    {
        std::array<unsigned char,64*64*4> pixels;
        for(unsigned y=0;y<64;++y) for(unsigned x=0;x<64;++x)
        {
            auto* pixel=&pixels[(y*64+x)*4]; pixel[0]=pixel[1]=pixel[2]=255;
            pixel[3]=(mode==0 || (mode==1 ? (x+y)%2==0 : x%8==0 && y%8==0)) ? 255 : 0;
        }
        ColorPixels(pixels.data(), 64);
    }
    void ColorPixels(const unsigned char* pixels, int size)
    {
        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D,color);
        // Match the production world cache and D3D fixture sampler. Outline
        // alpha and shadow casters explicitly fetch mip-zero texels themselves.
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_REPEAT);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,size,size,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
    }
    void SmoothReceiver(bool smooth)
    {
        const auto source = EnvironmentReceiverMesh(smooth);
        Require(mesh.Upload(&backend, source), "smooth receiver upload failed");
    }
    void PointReceiver(const float direction[3])
    {
        const auto source = PointShadowReceiverMesh(direction, constants);
        Require(mesh.Upload(&backend, source), "point receiver upload failed");
        batches[0].geometry = source.Batches()[0];
    }
    void DrawSmoothSkinned()
    {
        EnvironmentSkinnedReceiver source;
        GLuint vertex = 0, index = 0, vao = 0;
        glGenBuffers(1, &vertex); glGenBuffers(1, &index);
        glBindBuffer(GL_ARRAY_BUFFER, vertex);
        glBufferData(GL_ARRAY_BUFFER, sizeof(source.vertices), source.vertices.data(), GL_STATIC_DRAW);
        // Element-array binding belongs to a VAO in core GL. Allocate storage
        // through ARRAY_BUFFER; CreateSkinnedVertexArray binds the index target.
        glBindBuffer(GL_ARRAY_BUFFER, index);
        glBufferData(GL_ARRAY_BUFFER, sizeof(source.indices), source.indices.data(), GL_STATIC_DRAW);
        Require(CreateSkinnedVertexArray(vertex, index, &vao), "skinned receiver VAO failed");
        OpenGLSkinnedGeometry geometry(vao, vertex, index);
        auto draw = constants;
        backend.Clear(0, 0, 0, 1);
        renderer.DrawSkinned(&backend, geometry, batches, source.palette, &source.lighting, 1,
            draw, {}, source.anchor, false, &textures);
    }
    // The full-screen receiver; a zero normal shades with its geometric plane.
    void ShadingNormal(float x, float y, float z)
    {
        std::vector<WorldVertex> vertices(3);
        vertices[0].x=-1; vertices[0].y=-1;
        vertices[1].x=3; vertices[1].y=-1;
        vertices[2].x=-1; vertices[2].y=3;
        for(auto& v : vertices)
        {
            v.z=0.5f; v.nx=x; v.ny=y; v.nz=z;
            for(auto& value:v.light) value=255;
            v.uv[0][0]=(v.x+1)*1.3f; v.uv[0][1]=(v.y+1)*1.3f;
        }
        MeshBatch batch{}; batch.indexCount=3; batch.descriptor.textureCount=1;
        batch.descriptor.cullMode=CullMode::None;
        std::vector<MeshBatch> geometry{batch}; std::vector<unsigned> indices{0,1,2};
        StageMesh source;
        Require(source.SetData(vertices,indices,geometry) && mesh.Upload(&backend,source), "mesh failed");
    }
    // fold raises the map's right half above the plane: a concave crease.
    void Plane(float slopeU, float slopeV, float footprint, float shift, bool occluder,
        float separation = 0.15f, float fold = 0.0f)
    {
        for(int cascade=0;cascade<3;++cascade)
        {
            auto* matrix=constants.lightViewProjection[cascade];
            std::fill(matrix,matrix+16,0);
            matrix[0]=matrix[5]=footprint;
            matrix[2]=0.5f*footprint*slopeU; matrix[6]=0.5f*footprint*slopeV;
            matrix[12]=shift;
            matrix[10]=1.0f;
            matrix[14]=0.5f*shift*slopeU; matrix[15]=1;
            std::vector<float> values(depthSize*depthSize);
            for(int y=0;y<depthSize;++y) for(int x=0;x<depthSize;++x)
                values[y*depthSize+x]=0.5f+slopeU*((x+0.5f)/depthSize-0.5f)+
                    slopeV*((y+0.5f)/depthSize-0.5f)-(occluder && x<depthSize/2 ? separation : 0)-
                    (x>=depthSize/2 ? fold*((x+0.5f)/depthSize-0.5f) : 0);
            glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D,depths[cascade]);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_COMPARE_MODE,GL_COMPARE_REF_TO_TEXTURE);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_COMPARE_FUNC,GL_LEQUAL);
            glTexImage2D(GL_TEXTURE_2D,0,GL_DEPTH_COMPONENT24,depthSize,depthSize,0,GL_DEPTH_COMPONENT,GL_FLOAT,values.data());
        }
    }
    void Draw(unsigned layers=1)
    {
        backend.Clear(0,0,0,1);
        for(unsigned layer=0;layer<layers;++layer)
        renderer.Draw(&backend,mesh,constants,frameLights,batches,false,&textures);
    }
    void PointAtlas(unsigned slot, unsigned face)
    {
        constexpr unsigned resolution = 8;
        std::vector<float> pixels(resolution * resolution * kPointShadowLightCount * kPointShadowFaceCount, 1.0f);
        std::fill_n(pixels.begin() + PointShadowFaceSlice(slot, face) * resolution * resolution,
            resolution * resolution, 0.0f);
        PointAtlasData(resolution, pixels);
    }
    void PointAtlasData(unsigned resolution, const std::vector<float>& pixels)
    {
        if(!pointAtlas) glGenTextures(1, &pointAtlas);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D_ARRAY, pointAtlas);
        glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_R32F, resolution, resolution,
            kPointShadowLightCount * kPointShadowFaceCount, 0, GL_RED, GL_FLOAT, pixels.data());
        glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        renderer.SetPointShadowTexture(pointAtlas);
    }
    float PointAtlasYSign() const { return 1; }
    std::vector<unsigned char> Pixels()
    {
        std::vector<unsigned char> pixels(width*height*4);
        glReadPixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data()); return pixels;
    }
    std::uint64_t Hash(const std::vector<unsigned char>& pixels)
    {
        std::uint64_t value=1469598103934665603ull;
        for(auto byte:pixels) value=(value^byte)*1099511628211ull;
        return value;
    }
    void Shutdown()
    {
		if(pointAtlas) glDeleteTextures(1, &pointAtlas);
        glDeleteTextures(1,&color); glDeleteTextures(3,depths);
        projected.Shutdown(); mesh.Shutdown(); renderer.Shutdown(); backend.Shutdown();
    }
};
}

int main(int argc,char** argv)
{
    TakeRenderEvidenceArgument(argc,argv);
    LampAssetDirectory()=TakeArgument(argc,argv,"--lamp-assets");
    const bool timingsOnly=argc==2 && std::string(argv[1])=="--timings-only";
    const bool benchmark=timingsOnly || (argc==2 && std::string(argv[1])=="--benchmark");
    const int width=benchmark?1920:128, height=benchmark?1080:128;
    SDL_SetMainReady(); if(SDL_Init(SDL_INIT_VIDEO)) return 77;
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,4); SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,6);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,SDL_GL_CONTEXT_PROFILE_CORE);
    if(benchmark) { SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS,1); SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES,8); }
    auto* window=SDL_CreateWindow("Shadow receivers",0,0,width,height,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    auto context=window?SDL_GL_CreateContext(window):nullptr;
    if(!context) { SDL_DestroyWindow(window); SDL_Quit(); return 77; }
    int result=0;
    try
    {
        if(!benchmark) CheckOptionalShadowAllocation(window);
        Fixture fixture; fixture.Initialize(window,width,height);
        CheckProjectedMaterials(fixture);
        if(!benchmark) CheckPostProcessResources(fixture);
        CheckLocalLighting(fixture);
        CheckEnvironmentLighting(fixture);
        CheckSoftShadows(fixture);
        CheckShadowCrease(fixture);
        CheckActorOutline(fixture);
        CheckActorEquipmentOverlay(fixture);
        CheckPointShadowReceivers(fixture);
        CheckPointShadowReceiverPlane(fixture);
        CheckOutdoorLampReceivers(fixture);
        CheckBackFacingCoverage(fixture);
        if(benchmark) Require(fixture.backend.SampleCount()==8,"benchmark requires MSAA 8x");
        // Check slopes and subtexel motion at normal and tiny cascade footprints.
        // Surviving alpha samples must match the same fully opaque receiver.
        if(!timingsOnly) for(float scale : {0.8f,0.0001f}) for(float shift : {-0.003f,0.0f,0.003f})
        {
            fixture.Plane(0.5f,-0.2f,scale,shift,false); fixture.Alpha(0); fixture.Draw();
            const auto opaque=fixture.Pixels();
            fixture.Alpha(1); fixture.Draw(); const auto cutout=fixture.Pixels();
            const int expected = int(std::lround(255 * (0.35f + 0.65f / std::sqrt(1 + 0.0725f * scale * scale))));
            unsigned lit=0, holes=0; int darkest=255;
            for(std::size_t i=0;i<opaque.size();i+=4) darkest=std::min(darkest,int(opaque[i]));
            for(int y=height/4;y<height*3/4;++y) for(int x=width/4;x<width*3/4;++x)
            {
                const auto i=std::size_t(y*width+x)*4;
                Require(std::abs(int(opaque[i])-expected)<=1,"sloped receiver self-shadowed");
                if(!cutout[i]) ++holes;
                if(cutout[i]) { ++lit; Require(std::abs(int(cutout[i])-int(opaque[i]))<=1,"alpha discard damaged receiver derivatives"); }
            }
            Require(lit>0 && holes>0,"alpha fixture must contain both holes and surviving samples");
            Require(std::abs(darkest-expected)<=1,"receiver slope changed with subtexel projection motion");
            std::printf("darkest=%d\n",darkest);
            std::printf("plane scale=%.4f shift=%.3f opaque=%llu cutout=%llu\n",scale,shift,
                (unsigned long long)fixture.Hash(opaque),(unsigned long long)fixture.Hash(cutout));
        }
        // Smooth handoff from a shadowed near cascade to a lit middle cascade.
        for(float shift : {-0.003f, 0.0f, 0.003f})
        {
            fixture.Plane(5.0f,-0.2f,0.08f,shift,true,0.0004f);
            fixture.Alpha(0); fixture.Draw();
            const auto contact=fixture.Pixels();
            Require(contact[(height/2*width+width/4)*4]<120 &&
                contact[(height/2*width+width*3/4)*4]>250,
                "bilinear comparison erased a sloped contact shadow");
        }
        // A plane viewed from its unlit side must remain shadowed even when
        // it is also the nearest surface in the light's depth map.
        for (float cosine : {-0.2f, -0.01f, 0.0f, 0.01f, 0.025f, 0.04f, 0.05f, 0.2f})
        {
            fixture.Plane(1.0f, 0.0f, 0.08f, 0.0f, false);
            fixture.Alpha(0);
            for (int cascade = 0; cascade < 3; ++cascade)
            {
                auto* matrix = fixture.constants.lightViewProjection[cascade];
                matrix[10] = 0.04f * cosine / std::sqrt(1.0f - cosine * cosine);
                matrix[14] = 0.5f - 0.5f * matrix[10];
            }
            fixture.Draw();
            const auto pixels = fixture.Pixels();
            const float t = std::clamp(cosine, 0.0f, 1.0f);
            const int expected = int(std::lround(255 * (0.35f + 0.65f * t)));
            Require(std::abs(int(pixels[(height / 2 * width + width / 2) * 4]) - expected) <= 2,
                "geometric horizon leaked sunlight or changed abruptly");
        }
        fixture.Plane(0,0,0.8f,0,false);
        fixture.Alpha(0);
        for(int cascade=0;cascade<3;++cascade)
        {
            auto* matrix=fixture.constants.lightViewProjection[cascade];
            std::fill(matrix,matrix+16,0); matrix[14]=0.5f; matrix[15]=1;
            const float depth=cascade==0?0.25f:1.0f;
            glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D,fixture.depths[cascade]);
            glTexImage2D(GL_TEXTURE_2D,0,GL_DEPTH_COMPONENT24,1,1,0,GL_DEPTH_COMPONENT,GL_FLOAT,&depth);
        }
        int previous=-1;
        for(unsigned step=0;step<=41;++step)
        {
            fixture.constants.lightViewProjection[0][12]=0.819f+step*0.002f;
            fixture.Draw(); unsigned char pixel[4]{};
            glReadPixels(width/2,height/2,1,1,GL_RGBA,GL_UNSIGNED_BYTE,pixel);
            Require(pixel[0]>=previous && (previous<0 || pixel[0]-previous<=9),
                "cascade transition jumped or reversed");
            previous=pixel[0];
        }
        Require(previous==255,"cascade handoff did not reach the lit receiver");
        fixture.Plane(0.5f,-0.2f,0.8f,0,true);
        fixture.Alpha(0); fixture.Draw(); const auto separated=fixture.Pixels();
        Require(separated[(height/2*width+width/4)*4]<120 && separated[(height/2*width+width*3/4)*4]>250,
            "receiver bias erased a separated caster");
        fixture.Plane(0,0,0.8f,0,true,0.25f/3600.0f);
        fixture.Draw(); const auto contact=fixture.Pixels();
        Require(contact[(height/2*width+width/4)*4]<120 && contact[(height/2*width+width*3/4)*4]>250,
            "receiver bias erased a nearby opaque blocker");
        fixture.Plane(0.5f,-0.2f,0.8f,0,true);
        for(unsigned alpha=0;alpha<3;++alpha)
        {
            fixture.Alpha(alpha); fixture.Draw();
            std::printf("alpha=%u hash=%llu\n",alpha,(unsigned long long)fixture.Hash(fixture.Pixels()));
            if(!benchmark) continue;
            const auto finish=reinterpret_cast<void(APIENTRY*)()>(SDL_GL_GetProcAddress("glFinish"));
            Require(finish!=nullptr,"completion function unavailable");
            for(int i=0;i<10;++i) fixture.Draw(4);
            finish();
            for(unsigned sample=0;sample<5;++sample)
            {
                GLuint query=0; glGenQueries(1,&query);
                const auto start=std::chrono::steady_clock::now(); glBeginQuery(GL_TIME_ELAPSED,query);
                for(int frame=0;frame<12;++frame) fixture.Draw(4);
                glEndQuery(GL_TIME_ELAPSED); finish();
                const double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()/12;
                GLuint64 ns=0; glGetQueryObjectui64v(query,GL_QUERY_RESULT,&ns); glDeleteQueries(1,&query);
                std::printf("alpha=%u sample=%u elapsedMs=%.6f gpuMs=%.6f\n",alpha,sample,ms,double(ns)/12000000.0);
                std::fflush(stdout);
            }
        }
        Require(glGetError()==GL_NO_ERROR,"receiver test emitted GL error"); fixture.Shutdown();
    }
    catch(const std::exception& error) { std::fprintf(stderr,"%s\n",error.what()); result=1; }
    SDL_GL_DeleteContext(context); SDL_DestroyWindow(window); SDL_Quit(); return result;
}
