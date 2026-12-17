#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <vector>

namespace Priston::Audio
{
// A decoded sound: one or two channels (a source's first two), 16-bit integers for 8- and 16-bit sources and floats
// for 24- and 32-bit and float sources, whose values the mix reads unchanged.
struct SoundData
{
    std::vector<std::int16_t> pcm16;
    std::vector<float> pcmFloat;
    std::uint32_t rate = 0;
    std::uint32_t channels = 0;
    std::size_t frames = 0;

    bool Valid() const { return rate != 0 && channels != 0 && frames != 0; }
};

struct WaveFormat
{
    std::uint16_t format = 0;
    std::uint16_t channels = 0;
    std::uint32_t rate = 0;
    std::uint16_t blockAlign = 0;
    std::uint16_t bits = 0;
};

// The RIFF/JODO WAVE chunks of bytes: the format, and where its sample data starts and how many whole frames it holds.
bool ParseWave(const std::uint8_t *bytes, std::size_t size, WaveFormat &format, std::size_t &dataOffset,
    std::size_t &dataBytes);
bool DecodeWave(const std::uint8_t *bytes, std::size_t size, SoundData &sound);
bool ReadWaveFile(const char *fileName, SoundData &sound);

struct Voice
{
    bool active = false;
    bool loop = false;
    double frame = 0.0;
    double step = 1.0;
    float gain = 1.0f;
};

// Adds frames stereo frames of the voice to output, interpolating between source frames at its fractional cursor; a
// one-shot voice stops at its end, a looping one wraps (interpolating across its last and first frames).
void MixVoice(Voice &voice, const SoundData &sound, float *output, std::size_t frames);

float VolumeGain(std::uint32_t volume);

// Music read from its file while it plays: a producer (Fill, on the streaming thread) converts the file's frames into
// a ring and starts again at the data's beginning when it ends; the audio callback mixes from the ring. Open and
// Restart run while neither runs.
class WaveStream
{
public:
    WaveStream() = default;
    ~WaveStream();
    WaveStream(const WaveStream &) = delete;
    WaveStream &operator=(const WaveStream &) = delete;

    bool Open(const char *fileName);
    // The ring empty and the file at its data's beginning.
    void Restart();
    // Reads into the ring's free space, at most limit frames; false once the file cannot be read.
    bool Fill(std::size_t limit = SIZE_MAX);
    // Whether the ring has room for another read.
    bool Hungry() const;
    // Mixes frames from the ring at the voice's cursor and step (its loop flag is ignored: the file loops); a ring
    // that runs dry leaves the rest silent and the cursor where it is.
    void Mix(Voice &voice, float *output, std::size_t frames);
    std::uint32_t Rate() const { return format_.rate; }

    static constexpr std::size_t kCapacity = std::size_t{1} << 16;
    static constexpr std::size_t kReadFrames = 4096;

private:
    std::FILE *file_ = nullptr;
    WaveFormat format_{};
    std::size_t dataOffset_ = 0;
    std::size_t dataFrames_ = 0;
    std::size_t nextFrame_ = 0;
    std::vector<float> ring_ = std::vector<float>(kCapacity * 2);
    std::vector<std::uint8_t> bytes_;
    std::atomic<std::uint64_t> written_{0};
    std::atomic<std::uint64_t> read_{0};
};
} // namespace Priston::Audio
