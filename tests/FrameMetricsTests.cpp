#include "engine/Render/profiling/FrameMetrics.h"

#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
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
#ifdef _WIN32
    Require(_putenv_s("PRISTON_FRAME_METRICS", path.c_str()) == 0, "could not set metrics path");
#else
    Require(setenv("PRISTON_FRAME_METRICS", path.c_str(), 1) == 0, "could not set metrics path");
#endif
}

void ClearMetricsPath()
{
#ifdef _WIN32
    Require(_putenv_s("PRISTON_FRAME_METRICS", "") == 0, "could not clear metrics path");
#else
    Require(unsetenv("PRISTON_FRAME_METRICS") == 0, "could not clear metrics path");
#endif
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
}

int main()
{
    try
    {
        TestDirectory directory;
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
            recorder.WriteMetadata("renderer", "opengl");
            Priston::Render::Profiling::CpuFrameSample cpu{};
            cpu.frameId = 42; cpu.simulationMs = 3.25; cpu.submitMs = 1.5;
            cpu.presentMs = 0.5; cpu.frameIntervalMs = 16.0; cpu.actors = 4;
            cpu.draws = 8; cpu.triangles = 12; cpu.constantBytes = 16; cpu.textureBytes = 20;
            recorder.WriteCpu(cpu);
            auto gpu = Priston::Render::Profiling::GpuPassTimes{};
            gpu.fill(std::numeric_limits<double>::quiet_NaN());
            gpu[0] = 2.0; gpu[5] = 0.25;
            recorder.WriteGpu(40, gpu, true);
            recorder.Flush();
            std::ifstream visible(path);
            const std::string flushed((std::istreambuf_iterator<char>(visible)), std::istreambuf_iterator<char>());
            Require(flushed.find("cpu,42,") != std::string::npos, "Flush did not make a drained trace visible before destruction");
        }
        std::ifstream file(path);
        const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        Require(text.find("cpu,42,3.25,1.5,0.5,16,4,8,12,16,20") != std::string::npos, "CPU row was not recorded");
        Require(text.find("gpu,40,,,,,,,,,,world,2") != std::string::npos, "delayed GPU world row lost source frame id");
        Require(text.find("gpu,40,,,,,,,,,,ui,0.25") != std::string::npos, "GPU UI row was not recorded");
        Require(text.find("metadata,,,,,,,,,,,,,\"renderer\",\"opengl\"") != std::string::npos, "metadata row did not preserve fixed conditions");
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
