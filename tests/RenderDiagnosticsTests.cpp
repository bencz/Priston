#include "render/profiling/RenderDiagnostics.h"

#include <cstdio>
#include <stdexcept>

void Require(bool condition, const char* message)
{
    if(!condition) throw std::runtime_error(message);
}

int main()
{
    using namespace Priston::Render;
    try
    {
        RenderDiagnosticsWindow window;
        Require(!window.Snapshot().valid, "diagnostics fabricated an unrendered frame");
        RenderDiagnostics frame;
        frame.valid = true;
        frame.worldDraws = 42;
        window.Record(frame);
        Require(window.Snapshot().valid && window.Snapshot().frameMs == 0,
            "first frame fabricated a present interval");
        Require(window.Snapshot().worldDraws == 42, "first completed counters missing");
        frame.frameMs = 10;
        frame.cpuSubmitMs = 2;
        frame.cpuWaitMs = 6;
        frame.presentMs = 1;
        window.Record(frame);
        Require(window.Snapshot().frameMs == 10, "first timed interval missing");
        frame.frameMs = 20;
        frame.cpuSubmitMs = 4;
        frame.cpuWaitMs = 13;
        frame.presentMs = 3;
        for(int i = 0; i < 12; ++i) window.Record(frame);
        Require(window.Snapshot().frameMs == 10, "timing window refreshed before 250ms");
        frame.frameMs = 10;
        frame.cpuSubmitMs = 2;
        frame.cpuWaitMs = 6;
        frame.presentMs = 1;
        frame.worldDraws = 81;
        frame.width = 1920;
        frame.height = 1080;
        frame.sampleCount = 8;
        window.Record(frame);
        Require(window.Snapshot().frameMs == 250.0 / 13, "incorrect averaged frame interval");
        Require(window.Snapshot().cpuSubmitMs == 50.0 / 13, "incorrect averaged CPU submission");
        Require(window.Snapshot().presentMs == 37.0 / 13, "incorrect averaged present time");
        Require(window.Snapshot().cpuWaitMs == 162.0 / 13, "incorrect averaged latency wait");
        Require(window.Snapshot().worldDraws == 81 && window.Snapshot().sampleCount == 8 &&
            window.Snapshot().width == 1920 && window.Snapshot().height == 1080,
            "snapshot did not retain latest completed counters/target");
        window = {};
        Require(!window.Snapshot().valid && window.Snapshot().frameMs == 0,
            "renderer reset retained old diagnostics");
    }
    catch(const std::exception& error)
    {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
    return 0;
}
