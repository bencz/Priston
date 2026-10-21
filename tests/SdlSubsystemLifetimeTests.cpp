#include "platform/sdl/SubsystemLease.h"

#include <cstdio>
#include <stdexcept>

namespace
{
void Require(bool condition, const char* message)
{
    if(!condition) throw std::runtime_error(message);
}

void TestConsumers(bool stopMixerFirst)
{
    using Priston::Platform::SdlSubsystemLease;
    SdlSubsystemLease mixer(SDL_INIT_AUDIO);
    SdlSubsystemLease movie(SDL_INIT_AUDIO);
    Require(mixer.Acquire(), SDL_GetError());
    Require(movie.Acquire(), SDL_GetError());
    Require(mixer.Acquire(), "repeat acquisition failed");

    SDL_AudioSpec requested{};
    requested.freq = 48000;
    requested.format = AUDIO_S16SYS;
    requested.channels = 2;
    requested.samples = 256;
    const auto device = SDL_OpenAudioDevice(nullptr, 0, &requested, nullptr, 0);
    Require(device != 0, SDL_GetError());

    // The surviving owner's live device must remain usable in either order.
    auto& first = stopMixerFirst ? mixer : movie;
    auto& survivor = stopMixerFirst ? movie : mixer;
    first.Reset();
    first.Reset();
    Require((SDL_WasInit(SDL_INIT_AUDIO) & SDL_INIT_AUDIO) != 0,
        "one consumer shut down another consumer's audio subsystem");
    Require(SDL_GetAudioDeviceStatus(device) != SDL_AUDIO_STOPPED,
        "one consumer closed another consumer's audio device");
    const short silence[512]{};
    Require(SDL_QueueAudio(device, silence, sizeof(silence)) == 0,
        "surviving device no longer accepts audio");
    SDL_CloseAudioDevice(device);
    survivor.Reset();
    Require(SDL_WasInit(SDL_INIT_AUDIO) == 0, "audio reference leaked");

    // Reinitialization after shutdown and scope cleanup must both work.
    Require(first.Acquire(), SDL_GetError());
}
}

int main()
{
    SDL_SetMainReady();
    SDL_SetHint(SDL_HINT_AUDIODRIVER, "dummy");
    try
    {
        Require(SDL_InitSubSystem(SDL_INIT_TIMER) == 0, SDL_GetError());
        TestConsumers(true);
        Require(SDL_WasInit(SDL_INIT_AUDIO) == 0, "scope cleanup leaked audio");
        TestConsumers(false);
        Require(SDL_WasInit(SDL_INIT_AUDIO) == 0, "reverse scope cleanup leaked audio");
        Require((SDL_WasInit(SDL_INIT_TIMER) & SDL_INIT_TIMER) != 0,
            "audio cleanup stopped an unrelated application subsystem");
        SDL_Quit();
        return 0;
    }
    catch(const std::exception& error)
    {
        std::fprintf(stderr, "%s\n", error.what());
        SDL_Quit();
        return 1;
    }
}
