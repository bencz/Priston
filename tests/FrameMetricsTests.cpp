#include "render/profiling/FrameMetrics.h"
#include "render/settings/GraphicsSettings.h"

#include <array>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <iomanip>
#include <limits>
#include <locale>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>

namespace
{
void Require(bool condition, const char* message)
{
    if(!condition) throw std::runtime_error(message);
}

void SetMetricsPath(const std::string& path)
{
    Priston::Render::DeveloperSettings developer;
    developer.frameMetricsPath = path;
    Priston::Render::SetDeveloperSettings(developer);
}

void ClearMetricsPath()
{
    Priston::Render::SetDeveloperSettings({});
}

struct TestDirectory
{
    std::filesystem::path path;

    TestDirectory()
    {
        path = std::filesystem::temp_directory_path() /
            ("priston-frame-metrics-test-" +
             std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        Require(std::filesystem::create_directory(path), "could not create an owned metrics test directory");
    }

    ~TestDirectory()
    {
        std::error_code error;
        std::filesystem::remove_all(path, error);
    }
};

std::string ReadFile(const std::filesystem::path& path)
{
    std::ifstream file(path);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

void TestNumericContract(const std::filesystem::path& path)
{
    using namespace Priston::Render::Profiling;
    // CSV numbers must stay independent of the user's decimal separator.
    struct CommaDecimal : std::numpunct<char>
    {
        char do_decimal_point() const override { return ','; }
        char do_thousands_sep() const override { return '.'; }
        std::string do_grouping() const override { return "\3"; }
    };
    struct RestoreLocale
    {
        std::locale saved = std::locale();
        ~RestoreLocale() { std::locale::global(saved); }
    } restore;
    std::locale::global(std::locale(std::locale::classic(), new CommaDecimal));
    SetMetricsPath(path.string());
    std::string expected;
    {
        FrameMetricsRecorder recorder;
        Require(recorder.Enabled(), "numeric recorder did not open");
        std::mt19937_64 random(17);
        const double edges[] = {0.0, -0.0, 1000.0 / 144.0, 0.00001, 1e9,
            std::numeric_limits<double>::max(), std::numeric_limits<double>::min(),
            std::numeric_limits<double>::denorm_min(),
            std::numeric_limits<double>::infinity(), -std::numeric_limits<double>::infinity(),
            std::numeric_limits<double>::quiet_NaN()};
        for(std::uint64_t index = 0; index < 512; ++index)
        {
            double value;
            const auto bits = random();
            std::memcpy(&value, &bits, sizeof(value));
            if(index < std::size(edges)) value = edges[index];
            CpuFrameSample cpu{};
            cpu.frameId = std::numeric_limits<std::uint64_t>::max() - index;
            cpu.simulationMs = cpu.submitMs = cpu.presentMs = cpu.frameIntervalMs = value;
            cpu.actors = cpu.draws = std::numeric_limits<std::uint32_t>::max();
            cpu.triangles = cpu.constantBytes = cpu.textureBytes = std::numeric_limits<std::uint64_t>::max();
            recorder.WriteCpu(cpu);
            std::ostringstream row;
            row.imbue(std::locale::classic());
            row << std::setprecision(9) << "cpu," << cpu.frameId;
            for(int field = 0; field < 4; ++field)
            {
                row << ',';
                if(std::isfinite(value)) row << value;
            }
            row << ',' << cpu.actors << ',' << cpu.draws << ',' << cpu.triangles
                << ',' << cpu.constantBytes << ',' << cpu.textureBytes << ",,,,,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,,,,0,0,0,0,0,0,0,0,0\n";
            auto gpu = GpuPassTimes{};
            gpu.fill(std::numeric_limits<double>::quiet_NaN());
            gpu[0] = value;
            recorder.WriteGpu(cpu.frameId, gpu, true);
            recorder.WriteGpu(cpu.frameId, gpu, false);
            if(std::isfinite(value)) row << "gpu," << cpu.frameId << ",,,,,,,,,,world," << value << ",,\n";
            expected += row.str();
        }
    }
    const auto text = ReadFile(path);
    const auto begin = text.find('\n') + 1;
    Require(text.compare(begin, expected.size(), expected) == 0,
        "CSV numeric values, precision, order or missing-data representation changed");
    Require(text.substr(begin + expected.size()) == "metadata,,,,,,,,,,,,,\"captureComplete\",\"true\"\n",
        "numeric capture had missing or unexpected rows");
}

void Benchmark(const std::filesystem::path& directory)
{
    using namespace Priston::Render::Profiling;
    for(int sample = 0; sample < 7; ++sample)
    {
        const auto path = directory / ("benchmark-" + std::to_string(sample) + ".csv");
        SetMetricsPath(path.string());
        double elapsed = 0;
        {
            FrameMetricsRecorder recorder;
            Require(recorder.Enabled(), "benchmark recorder did not open");
            CpuFrameSample cpu{};
            cpu.simulationMs = 0.3125; cpu.submitMs = 5.123456789;
            cpu.presentMs = 0.12; cpu.frameIntervalMs = 1000.0 / 144.0;
            cpu.actors = 31; cpu.draws = 225; cpu.triangles = 48717;
            cpu.constantBytes = 17000; cpu.textureBytes = 330000000;
            GpuPassTimes gpu{2.34, 0.59, 0.81, 0.20, 0.27, 0.08, 4.32, 0.42};
            for(int batch = 0; batch < 32; ++batch)
            {
                const auto start = std::chrono::steady_clock::now();
                for(int frame = 0; frame < 32; ++frame)
                {
                    cpu.frameId = batch * 32 + frame;
                    recorder.WriteCpu(cpu);
                    recorder.WriteGpu(cpu.frameId, gpu, true);
                }
                elapsed += std::chrono::duration<double, std::micro>(
                    std::chrono::steady_clock::now() - start).count();
                // Drain outside the timed producer work: never benchmark dropping rows.
                recorder.Flush();
            }
        }
        const auto text = ReadFile(path);
        Require(text.find("droppedRows") == std::string::npos, "benchmark overflowed its queue");
        Require(std::count(text.begin(), text.end(), '\n') ==
            1024 * (1 + static_cast<int>(GpuPass::Count)) + 2, "benchmark lost rows");
        std::printf("sample=%d us_per_frame=%.3f\n", sample, elapsed / 1024);
    }
}
}

int main(int argc, char** argv)
{
    try
    {
        TestDirectory directory;
        TestNumericContract(directory.path / "numeric.csv");
        if(argc == 2 && std::string(argv[1]) == "--benchmark")
        {
            Benchmark(directory.path);
            ClearMetricsPath();
            return 0;
        }
        const auto disabledPath = directory.path / "disabled.csv";
        ClearMetricsPath();
        {
            Priston::Render::Profiling::FrameMetricsRecorder disabled;
            Require(!disabled.Enabled(), "recorder enabled without its opt-in environment variable");
            disabled.WriteCpu({});
        }
        Require(!std::filesystem::exists(disabledPath), "disabled recorder created a trace");

        const auto path = directory.path / "capture.csv";
        SetMetricsPath(path.string());
        {
            Priston::Render::Profiling::FrameMetricsRecorder recorder;
            Require(recorder.Enabled(), "metrics recorder did not open its opt-in path");
            recorder.WriteMetadata("renderer", "vulkan");
            Priston::Render::Profiling::CpuFrameSample cpu{};
            cpu.frameId = 42; cpu.simulationMs = 3.25; cpu.submitMs = 1.5;
            cpu.presentMs = 0.5; cpu.frameIntervalMs = 16.0; cpu.actors = 4;
            cpu.draws = 8; cpu.triangles = 12; cpu.constantBytes = 16; cpu.textureBytes = 20;
            cpu.uiDraws = 2; cpu.projectedDraws = 3; cpu.uiVertexBytes = 24;
            cpu.projectedVertexBytes = 48; cpu.shadowDraws = 6; cpu.paletteBytes = 64;
            cpu.textureBindings = 7; cpu.pipelineStateChanges = 8; cpu.replaySegments = 9;
            cpu.capturedVertexBytes = 80; cpu.uiTextureBytes = 96;
            cpu.actorPrepareMs = 0.125; cpu.actorCaptureMs = 0.25;
            cpu.testedBatches = 30; cpu.rejectedBatches = 17;
            cpu.pointLightsTested = 170; cpu.pointLightsSelected = 28;
            cpu.pointShadowCandidates = 12; cpu.pointShadowResidents = 10;
            cpu.pointShadowUpdates = 5; cpu.pointShadowDraws = 93;
            cpu.pointShadowCpuMs = 0.375;
            cpu.waitMs = 4.5;
            cpu.imageBarriers = 31;
            recorder.WriteCpu(cpu);
            auto gpu = Priston::Render::Profiling::GpuPassTimes{};
            gpu.fill(std::numeric_limits<double>::quiet_NaN());
            gpu[0] = 2.0; gpu[5] = 0.25;
            gpu[static_cast<std::size_t>(Priston::Render::Profiling::GpuPass::PointShadows)] = 0.75;
            recorder.WriteGpu(40, gpu, true);
            Priston::Render::Profiling::ProjectedCpuSamples projected{};
            projected[0] = {0.375, 2};
            projected[static_cast<std::size_t>(Priston::Render::Profiling::ProjectedCpuSection::ActorEvaluateModels)] =
                {1.5, 600};
            projected[static_cast<std::size_t>(Priston::Render::Profiling::ProjectedCpuSection::ActorNodeTransform)] =
                {0.25, 40};
            recorder.WriteProjectedCpu(42, projected);
            recorder.Flush();
            std::ifstream visible(path);
            const std::string flushed((std::istreambuf_iterator<char>(visible)), std::istreambuf_iterator<char>());
            Require(flushed.find("cpu,42,") != std::string::npos, "Flush did not make a drained trace visible before destruction");
        }
        std::ifstream file(path);
        const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        Require(text.find("cpu,42,3.25,1.5,0.5,16,4,8,12,16,20") != std::string::npos, "CPU row was not recorded");
        Require(text.find("20,,,,,2,3,24,48,6,64,7,8,9,80,96,0.125,0.25,30,17,,,,170,28,12,10,5,93,0.375,4.5,31\n") != std::string::npos,
            "streaming and replay counters lost their CSV column order");
        Require(text.find("gpu,40,,,,,,,,,,world,2") != std::string::npos, "delayed GPU world row lost source frame id");
        Require(text.find("cpuScope,42" + std::string(29, ',') + "GeomVertex2D,0.375,2\n") != std::string::npos &&
            text.find("cpuScope,42" + std::string(29, ',') + "DxProjectionWork,0,0\n") != std::string::npos,
            "projected CPU scopes lost timing, call counts or explicit zero-work rows");
        // Actor pose evaluation on the game thread has scopes of its own, outside actorPrepareMs.
        Require(text.find("cpuScope,42" + std::string(29, ',') + "EvaluateModels,1.5,600\n") != std::string::npos &&
            text.find("cpuScope,42" + std::string(29, ',') + "GetNodeTransform,0.25,40\n") != std::string::npos,
            "actor pose evaluation scopes are missing");
        Require(text.find("gpu,40,,,,,,,,,,ui,0.25") != std::string::npos, "GPU UI row was not recorded");
        Require(text.find("gpu,40,,,,,,,,,,pointShadows,0.75") != std::string::npos,
            "local shadow timing lost its own scope");
        Require(text.find("metadata,,,,,,,,,,,,,\"renderer\",\"vulkan\"") != std::string::npos, "metadata row did not preserve fixed conditions");
        const auto existingPath = directory.path / "existing.csv";
        {
            std::ofstream existing(existingPath);
            existing << "preexisting trace";
        }
        SetMetricsPath(existingPath.string());
        {
            Priston::Render::Profiling::FrameMetricsRecorder rejected;
            Require(!rejected.Enabled(), "recorder accepted an existing trace path");
        }
        std::ifstream existing(existingPath);
        std::string existingText;
        std::getline(existing, existingText);
        Require(existingText == "preexisting trace", "recorder overwrote an existing trace");

        const auto longPath = directory.path / "long.csv";
        SetMetricsPath(longPath.string());
        {
            Priston::Render::Profiling::FrameMetricsRecorder recorder;
            Require(recorder.Enabled(), "long metrics recorder did not open");
            Priston::Render::Profiling::CpuFrameSample sample{};
            sample.simulationMs = 1.0; sample.frameIntervalMs = 1000.0 / 144.0;
            for(std::uint64_t frame = 0; frame < 30000; ++frame)
            {
                sample.frameId = frame;
                recorder.WriteCpu(sample);
                if((frame % 10) == 0) std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            recorder.Flush();
        }
        std::ifstream longFile(longPath);
        const std::string longText((std::istreambuf_iterator<char>(longFile)), std::istreambuf_iterator<char>());
        std::size_t rows = 0, position = 0;
        while((position = longText.find("cpu,", position)) != std::string::npos) { ++rows; position += 4; }
        Require(rows == 30000 && longText.size() > 1024 * 1024,
                "asynchronous writer did not sustain a capture larger than its bounded queue");
        Require(longText.find("\"captureComplete\",\"true\"") != std::string::npos, "writer did not persist completion marker");
        ClearMetricsPath();
    }
    catch(const std::exception& error)
    {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
    return 0;
}
