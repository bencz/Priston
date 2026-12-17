#include "platform/Types.h"
#include "app/sinLinkHeader.h"
#include "app/playmain.h"
#include "presentation/audio/effectsnd.h"
#include "Sound/AudioMixer.h"
#include "Sound/Dxwav.h"
#include "core/jobs/JobSystem.h"

#include <SDL.h>

#include <chrono>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <future>
#include <iostream>
#include <limits>
#include <random>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

extern int SkillSoundNum;

namespace
{
using namespace Priston::Audio;

void Require(bool value, const char *message)
{
    if (!value)
        throw std::runtime_error(message);
}

void Put16(std::vector<std::uint8_t> &bytes, std::uint16_t value)
{
    bytes.push_back(static_cast<std::uint8_t>(value));
    bytes.push_back(static_cast<std::uint8_t>(value >> 8));
}

void Put32(std::vector<std::uint8_t> &bytes, std::uint32_t value)
{
    for (int shift = 0; shift < 32; shift += 8)
        bytes.push_back(static_cast<std::uint8_t>(value >> shift));
}

// A WAVE file with a LIST chunk of odd size before its data, as some game files have.
std::vector<std::uint8_t> MakeWave(std::uint16_t format, std::uint16_t channels, std::uint32_t rate,
    std::uint16_t bits, const std::vector<std::uint8_t> &data)
{
    std::vector<std::uint8_t> bytes;
    const std::uint16_t blockAlign = static_cast<std::uint16_t>(channels * bits / 8);
    bytes.insert(bytes.end(), {'R', 'I', 'F', 'F'});
    Put32(bytes, 0);
    bytes.insert(bytes.end(), {'W', 'A', 'V', 'E', 'f', 'm', 't', ' '});
    Put32(bytes, 16);
    Put16(bytes, format);
    Put16(bytes, channels);
    Put32(bytes, rate);
    Put32(bytes, rate * blockAlign);
    Put16(bytes, blockAlign);
    Put16(bytes, bits);
    bytes.insert(bytes.end(), {'L', 'I', 'S', 'T'});
    Put32(bytes, 3);
    bytes.insert(bytes.end(), {1, 2, 3, 0});
    bytes.insert(bytes.end(), {'d', 'a', 't', 'a'});
    Put32(bytes, static_cast<std::uint32_t>(data.size()));
    bytes.insert(bytes.end(), data.begin(), data.end());
    const std::uint32_t riffSize = static_cast<std::uint32_t>(bytes.size() - 8);
    std::memcpy(bytes.data() + 4, &riffSize, 4);
    return bytes;
}

// The mixer's former sample rule, read from the file's bytes on every use.
float ReferenceSample(const std::vector<std::uint8_t> &data, std::uint16_t format, std::uint16_t channels,
    std::uint16_t bits, std::size_t frame, std::size_t outputChannel)
{
    const std::size_t channel = channels == 1 ? 0 : std::min<std::size_t>(outputChannel, channels - 1);
    const std::uint8_t *sample = data.data() + frame * channels * (bits / 8) + channel * (bits / 8);
    if (format == 3)
    {
        float value;
        std::memcpy(&value, sample, 4);
        return std::isfinite(value) ? value : 0.0f;
    }
    switch (bits)
    {
    case 8:
        return (static_cast<float>(sample[0]) - 128.0f) / 128.0f;
    case 16:
        return static_cast<float>(static_cast<std::int16_t>(sample[0] | (sample[1] << 8))) / 32768.0f;
    case 24:
    {
        std::int32_t value = sample[0] | (sample[1] << 8) | (sample[2] << 16);
        if (value & 0x00800000)
            value |= static_cast<std::int32_t>(0xff000000u);
        return static_cast<float>(value) / 8388608.0f;
    }
    default:
    {
        std::int32_t value;
        std::memcpy(&value, sample, 4);
        return static_cast<float>(static_cast<double>(value) / 2147483648.0);
    }
    }
}

std::vector<float> ReferenceMix(const std::vector<std::uint8_t> &data, std::uint16_t format, std::uint16_t channels,
    std::uint16_t bits, Voice voice, std::size_t outputFrames)
{
    std::vector<float> output(outputFrames * 2, 0.0f);
    const std::size_t sourceFrames = data.size() / (channels * bits / 8);
    for (std::size_t outputFrame = 0; outputFrame < outputFrames && voice.active; ++outputFrame)
    {
        std::size_t first = static_cast<std::size_t>(voice.frame);
        if (first >= sourceFrames)
        {
            if (!voice.loop)
                break;
            voice.frame = std::fmod(voice.frame, static_cast<double>(sourceFrames));
            first = static_cast<std::size_t>(voice.frame);
        }
        const std::size_t second = first + 1 < sourceFrames ? first + 1 : (voice.loop ? 0 : first);
        const float fraction = static_cast<float>(voice.frame - static_cast<double>(first));
        for (std::size_t channel = 0; channel < 2; ++channel)
        {
            const float a = ReferenceSample(data, format, channels, bits, first, channel);
            const float b = ReferenceSample(data, format, channels, bits, second, channel);
            output[outputFrame * 2 + channel] += (a + (b - a) * fraction) * voice.gain;
        }
        voice.frame += voice.step;
    }
    return output;
}

std::vector<std::uint8_t> RandomBytes(std::size_t count, std::mt19937 &random)
{
    std::vector<std::uint8_t> bytes(count);
    for (auto &byte : bytes)
        byte = static_cast<std::uint8_t>(random());
    return bytes;
}

void WriteFile(const std::filesystem::path &path, const std::vector<std::uint8_t> &bytes)
{
    std::ofstream file(path, std::ios::binary);
    file.write(reinterpret_cast<const char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
}

void TestDecodeAndMix()
{
    std::mt19937 random(7);
    struct Case
    {
        std::uint16_t format, channels, bits;
    };
    std::vector<float> nanSamples(64, 0.25f);
    nanSamples[5] = std::numeric_limits<float>::quiet_NaN();
    nanSamples[9] = std::numeric_limits<float>::infinity();
    for (const Case test : {Case{1, 1, 8}, Case{1, 2, 8}, Case{1, 1, 16}, Case{1, 2, 16}, Case{1, 4, 16},
             Case{1, 1, 24}, Case{1, 2, 32}, Case{3, 2, 32}})
    {
        const std::size_t frames = 97;
        std::vector<std::uint8_t> data = RandomBytes(frames * test.channels * test.bits / 8, random);
        if (test.format == 3)
            std::memcpy(data.data(), nanSamples.data(), nanSamples.size() * sizeof(float));
        const auto wave = MakeWave(test.format, test.channels, 22050, test.bits, data);
        SoundData sound;
        Require(DecodeWave(wave.data(), wave.size(), sound) && sound.frames == frames &&
                sound.channels == std::min<std::uint16_t>(test.channels, 2),
            "A supported wave did not decode to its frames and two channels at most");
        for (const bool loop : {false, true})
        {
            Voice voice;
            voice.active = true;
            voice.loop = loop;
            voice.step = 0.73;
            voice.gain = VolumeGain(360);
            const std::size_t outputFrames = 300;
            const auto expected = ReferenceMix(data, test.format, test.channels, test.bits, voice, outputFrames);
            std::vector<float> output(outputFrames * 2, 0.0f);
            MixVoice(voice, sound, output.data(), outputFrames);
            Require(std::memcmp(output.data(), expected.data(), output.size() * sizeof(float)) == 0,
                "The decoded mix differs from the former per-sample mix");
            Require(voice.active == loop, "A one-shot voice did not stop at its end, or a loop did");
        }
    }
    const auto bad = MakeWave(1, 1, 22050, 12, std::vector<std::uint8_t>(64));
    SoundData sound;
    Require(!DecodeWave(bad.data(), bad.size(), sound), "An unsupported sample width decoded");
}

void TestStream(const std::filesystem::path &directory, const std::string &run)
{
    std::mt19937 random(11);
    const std::size_t frames = 3000;
    const auto data = RandomBytes(frames * 2 * 2, random);
    const auto wave = MakeWave(1, 2, 24000, 16, data);
    const auto path = directory / ("stream-" + run + ".wav");
    WriteFile(path, wave);
    SoundData whole;
    Require(DecodeWave(wave.data(), wave.size(), whole), "Stream fixture did not decode");

    {
        WaveStream stream;
        Require(stream.Open(path.string().c_str()) && stream.Rate() == 24000, "The stream did not open its file");
        Voice streamed, decoded;
        streamed.active = decoded.active = true;
        streamed.loop = decoded.loop = true;
        streamed.step = decoded.step = 0.5;
        streamed.gain = decoded.gain = VolumeGain(400);
        // A mix past the ring's frames leaves the rest silent and keeps its place until the file is read on.
        stream.Fill(WaveStream::kReadFrames);
        {
            std::vector<float> dry(WaveStream::kReadFrames * 4 * 2, 0.0f);
            Voice ahead = streamed;
            stream.Mix(ahead, dry.data(), WaveStream::kReadFrames * 4);
            Require(dry.back() == 0.0f && dry[2] != 0.0f && ahead.frame < WaveStream::kReadFrames,
                "A dry ring did not leave the rest of the mix silent");
            stream.Restart();
            stream.Fill(WaveStream::kReadFrames);
        }
        const std::size_t block = 1024;
        const std::size_t blocks = 3 * frames * 2 / block;
        for (std::size_t index = 0; index < blocks; ++index)
        {
            std::vector<float> expected(block * 2, 0.0f), output(block * 2, 0.0f);
            MixVoice(decoded, whole, expected.data(), block);
            stream.Mix(streamed, output.data(), block);
            Require(std::memcmp(output.data(), expected.data(), output.size() * sizeof(float)) == 0,
                "Streamed music differs from the decoded loop");
            stream.Fill();
        }
    }
    std::filesystem::remove(path);
    WaveStream missing;
    Require(!missing.Open((directory / ("missing-" + run + ".wav")).string().c_str()),
        "A missing music file opened");
}

// Polls until the slot neither plays nor waits to, for at most the limit.
bool Quiet(DWORD slot, std::chrono::milliseconds limit)
{
    const auto start = std::chrono::steady_clock::now();
    while (IsPlayWav(slot))
    {
        if (std::chrono::steady_clock::now() - start > limit)
            return false;
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    return true;
}

void TestSlots(const std::filesystem::path &directory, const std::string &run)
{
    std::mt19937 random(13);
    const auto longWave = MakeWave(1, 1, 22050, 16, RandomBytes(22050 * 4 * 2, random));
    const auto shortWave = MakeWave(1, 1, 22050, 16, RandomBytes(22050 / 30 * 2, random));
    const auto longPath = directory / ("slot-long-" + run + ".wav");
    const auto shortPath = directory / ("slot-short-" + run + ".wav");
    WriteFile(longPath, longWave);
    WriteFile(shortPath, shortWave);
    SDL_SetHint(SDL_HINT_AUDIODRIVER, "dummy");
    InitDirectSound();
    Require(g_bSoundPresent != FALSE, "Cannot open the dummy audio device");
    auto &jobs = Priston::Jobs::JobSystem::Instance();

    // With every worker busy, a play only requests the load: the four-second file removed before the workers are
    // freed is never read, so the slot soon neither plays nor waits (a load on the call would play for seconds).
    const DWORD slot = 300;
    std::strcpy(sangJuWav[slot - 1], longPath.string().c_str());
    {
        std::promise<void> release;
        std::shared_future<void> released = release.get_future().share();
        std::vector<Priston::Jobs::JobHandle> blockers;
        for (unsigned int worker = 0; worker < jobs.WorkerCount(); ++worker)
            blockers.push_back(jobs.Submit([released] { released.wait(); }));
        Require(PlayWav2(slot) == TRUE && IsPlayWav(slot) == TRUE,
            "A sound waiting for its load does not count as playing");
        const auto moved = directory / ("slot-moved-" + run + ".wav");
        std::filesystem::rename(longPath, moved);
        release.set_value();
        for (const auto &blocker : blockers)
            jobs.Wait(blocker);
        Require(Quiet(slot, std::chrono::milliseconds(1000)), "The play read its file before returning");
        PlayWav2(slot);
        Require(IsPlayWav(slot) == FALSE, "A sound that failed to load was read again");
        std::filesystem::rename(moved, longPath);
    }

    // A short sound loads on a job, plays to its end, and then plays at once.
    const DWORD shortSlot = 301;
    std::strcpy(sangJuWav[shortSlot - 1], shortPath.string().c_str());
    Require(PlayWav2(shortSlot) == TRUE && IsPlayWav(shortSlot) == TRUE, "A sound to load was not requested");
    Require(Quiet(shortSlot, std::chrono::milliseconds(3000)), "A loaded one-shot sound never ended");
    Require(PlayWav2(shortSlot) == TRUE && IsPlayWav(shortSlot) == TRUE, "A loaded sound did not play at once");
    StopWav(static_cast<int>(shortSlot));
    Require(IsPlayWav(shortSlot) == FALSE, "A stopped sound kept playing");

    // A replacement loads on a job too; a missing file is refused on the call.
    Require(CreateBufferFromWaveFile2(longPath.string().c_str(), 302) == TRUE, "A slot's replacement was refused");
    PlayWav2(302, 1, 200);
    Require(IsPlayWav(302) == TRUE, "A replaced slot's play was lost while it loaded");
    StopWav(302);
    Require(CreateBufferFromWaveFile2((directory / ("none-" + run + ".wav")).string().c_str(), 303) == FALSE,
        "A missing file was accepted as a slot's sound");

    // A skill sound out of hearing requests nothing; within it, it is requested.
    smCHAR listener{};
    smCHAR *previous = lpCurPlayer;
    lpCurPlayer = &listener;
    SkillSoundNum = 500;
    std::strcpy(sangJuWav[SkillSoundNum - 1], shortPath.string().c_str());
    SkillPlaySound(SKILL_SOUND_LEARN, 4000 * fONE, 0, 0);
    Require(IsPlayWav(SkillSoundNum) == FALSE, "An inaudible skill sound was requested");
    SkillPlaySound(SKILL_SOUND_LEARN, 10 * fONE, 0, 0);
    Require(IsPlayWav(SkillSoundNum) == TRUE, "An audible skill sound was not requested");
    lpCurPlayer = previous;
    sangJuWav[SkillSoundNum - 1][0] = 0;
    SkillSoundNum = 0;
    sangJuWav[slot - 1][0] = 0;
    sangJuWav[shortSlot - 1][0] = 0;
    TermDX_Wav();
    std::filesystem::remove(longPath);
    std::filesystem::remove(shortPath);
}
} // namespace

int RunAudioMixerTests()
{
    std::random_device device;
    const std::string run = std::to_string(device()) + "-" + std::to_string(device());
    const auto directory = std::filesystem::current_path();
    TestDecodeAndMix();
    TestStream(directory, run);
    TestSlots(directory, run);
    std::cout << "Sounds decode once and mix as before, music streams from its file, and slots load on jobs.\n";
    return 0;
}
