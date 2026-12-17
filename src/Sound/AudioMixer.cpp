#include "Sound/AudioMixer.h"

#include "platform/Platform.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>

namespace Priston::Audio
{
namespace
{
constexpr std::size_t kMaximumWaveBytes = 512u * 1024u * 1024u;
constexpr float kInt16Scale = 1.0f / 32768.0f;

std::uint16_t ReadU16(const std::uint8_t *bytes)
{
    return static_cast<std::uint16_t>(bytes[0] | (bytes[1] << 8u));
}

std::uint32_t ReadU32(const std::uint8_t *bytes)
{
    return static_cast<std::uint32_t>(bytes[0]) | (static_cast<std::uint32_t>(bytes[1]) << 8u) |
        (static_cast<std::uint32_t>(bytes[2]) << 16u) | (static_cast<std::uint32_t>(bytes[3]) << 24u);
}

bool HasFourCC(const std::uint8_t *bytes, const char (&fourCC)[5])
{
    return std::memcmp(bytes, fourCC, 4) == 0;
}

void ReadFormatChunk(const std::uint8_t *chunk, std::uint32_t size, WaveFormat &format)
{
    format.format = ReadU16(chunk);
    format.channels = ReadU16(chunk + 2);
    format.rate = ReadU32(chunk + 4);
    format.blockAlign = ReadU16(chunk + 12);
    format.bits = ReadU16(chunk + 14);
    if (format.format == 0xfffeu && size >= 40)
        format.format = ReadU16(chunk + 24);
}

bool Supported(const WaveFormat &format, std::size_t dataBytes, bool hasData)
{
    const bool pcm = format.format == 1u &&
        (format.bits == 8u || format.bits == 16u || format.bits == 24u || format.bits == 32u);
    const bool floating = format.format == 3u && format.bits == 32u;
    const std::uint32_t bytesPerSample = format.bits / 8u;
    return (pcm || floating) && format.channels != 0 && format.channels <= 8 && format.rate != 0 &&
        bytesPerSample != 0 && format.blockAlign >= format.channels * bytesPerSample && hasData &&
        dataBytes >= format.blockAlign;
}

bool IsFloatStorage(const WaveFormat &format)
{
    return format.format == 3u || format.bits > 16u;
}

float SampleAsFloat(const WaveFormat &format, const std::uint8_t *sample)
{
    if (format.format == 3u)
    {
        float value = 0.0f;
        std::memcpy(&value, sample, sizeof(value));
        return std::isfinite(value) ? value : 0.0f;
    }
    if (format.bits == 24u)
    {
        std::int32_t value = static_cast<std::int32_t>(sample[0]) | (static_cast<std::int32_t>(sample[1]) << 8u) |
            (static_cast<std::int32_t>(sample[2]) << 16u);
        if ((value & 0x00800000) != 0)
            value |= static_cast<std::int32_t>(0xff000000u);
        return static_cast<float>(value) / 8388608.0f;
    }
    return static_cast<float>(static_cast<double>(static_cast<std::int32_t>(ReadU32(sample))) / 2147483648.0);
}

std::int16_t SampleAsInt16(const WaveFormat &format, const std::uint8_t *sample)
{
    if (format.bits == 8u)
        return static_cast<std::int16_t>((static_cast<int>(sample[0]) - 128) * 256);
    return static_cast<std::int16_t>(ReadU16(sample));
}

// The frame's sample of an output channel: a mono source feeds both, a wider one gives its first two.
const std::uint8_t *SampleOf(const WaveFormat &format, const std::uint8_t *frame, std::uint32_t channel)
{
    const std::uint32_t source = format.channels == 1 ? 0 : channel;
    return frame + source * (format.bits / 8u);
}

void ConvertFrames(const WaveFormat &format, const std::uint8_t *bytes, std::size_t frames, SoundData &sound)
{
    const std::uint32_t channels = std::min<std::uint32_t>(format.channels, 2u);
    sound.channels = channels;
    sound.rate = format.rate;
    sound.frames = frames;
    if (IsFloatStorage(format))
    {
        sound.pcmFloat.resize(frames * channels);
        for (std::size_t frame = 0; frame < frames; ++frame)
            for (std::uint32_t channel = 0; channel < channels; ++channel)
                sound.pcmFloat[frame * channels + channel] =
                    SampleAsFloat(format, SampleOf(format, bytes + frame * format.blockAlign, channel));
        return;
    }
    sound.pcm16.resize(frames * channels);
    for (std::size_t frame = 0; frame < frames; ++frame)
        for (std::uint32_t channel = 0; channel < channels; ++channel)
            sound.pcm16[frame * channels + channel] =
                SampleAsInt16(format, SampleOf(format, bytes + frame * format.blockAlign, channel));
}

template <class Sample, std::uint32_t Channels>
void MixFrames(Voice &voice, const Sample *data, std::size_t sourceFrames, float scale, float *output,
    std::size_t outputFrames)
{
    for (std::size_t outputFrame = 0; outputFrame < outputFrames && voice.active; ++outputFrame)
    {
        std::size_t first = static_cast<std::size_t>(voice.frame);
        if (first >= sourceFrames)
        {
            if (!voice.loop)
            {
                voice.active = false;
                break;
            }
            voice.frame = std::fmod(voice.frame, static_cast<double>(sourceFrames));
            first = static_cast<std::size_t>(voice.frame);
        }
        const std::size_t second = first + 1 < sourceFrames ? first + 1 : (voice.loop ? 0 : first);
        const float fraction = static_cast<float>(voice.frame - static_cast<double>(first));
        const float firstLeft = static_cast<float>(data[first * Channels]) * scale;
        const float left = firstLeft + (static_cast<float>(data[second * Channels]) * scale - firstLeft) * fraction;
        float right = left;
        if constexpr (Channels == 2)
        {
            const float firstRight = static_cast<float>(data[first * 2 + 1]) * scale;
            right = firstRight + (static_cast<float>(data[second * 2 + 1]) * scale - firstRight) * fraction;
        }
        output[outputFrame * 2u] += left * voice.gain;
        output[outputFrame * 2u + 1u] += right * voice.gain;
        voice.frame += voice.step;
    }
}
} // namespace

bool ParseWave(const std::uint8_t *bytes, std::size_t size, WaveFormat &format, std::size_t &dataOffset,
    std::size_t &dataBytes)
{
    if (!bytes || size < 12 || (!HasFourCC(bytes, "RIFF") && !HasFourCC(bytes, "JODO")) ||
        !HasFourCC(bytes + 8, "WAVE"))
        return false;
    format = {};
    bool hasData = false;
    std::size_t offset = 12;
    while (offset + 8 <= size)
    {
        const std::uint8_t *chunk = bytes + offset;
        const std::uint32_t chunkSize = ReadU32(chunk + 4);
        const std::size_t body = offset + 8;
        if (chunkSize > size - body)
            return false;
        if (HasFourCC(chunk, "fmt "))
        {
            if (chunkSize < 16)
                return false;
            ReadFormatChunk(bytes + body, chunkSize, format);
        }
        else if (HasFourCC(chunk, "data"))
        {
            hasData = true;
            dataOffset = body;
            dataBytes = chunkSize;
        }
        const std::size_t padded = static_cast<std::size_t>(chunkSize) + (chunkSize & 1u);
        if (padded > size - body)
            break;
        offset = body + padded;
    }
    if (!Supported(format, dataBytes, hasData))
        return false;
    dataBytes -= dataBytes % format.blockAlign;
    return true;
}

bool DecodeWave(const std::uint8_t *bytes, std::size_t size, SoundData &sound)
{
    WaveFormat format;
    std::size_t dataOffset = 0, dataBytes = 0;
    if (!ParseWave(bytes, size, format, dataOffset, dataBytes))
        return false;
    sound = {};
    ConvertFrames(format, bytes + dataOffset, dataBytes / format.blockAlign, sound);
    return sound.Valid();
}

bool ReadWaveFile(const char *fileName, SoundData &sound)
{
    if (!fileName || !fileName[0])
        return false;
    const std::string path = Priston::Platform::NormalizeAssetPath(fileName);
    std::FILE *file = std::fopen(path.c_str(), "rb");
    if (!file)
        return false;
    std::vector<std::uint8_t> bytes;
    bool read = false;
    if (std::fseek(file, 0, SEEK_END) == 0)
    {
        const long size = std::ftell(file);
        if (size >= 12 && static_cast<std::size_t>(size) <= kMaximumWaveBytes && std::fseek(file, 0, SEEK_SET) == 0)
        {
            bytes.resize(static_cast<std::size_t>(size));
            read = std::fread(bytes.data(), 1, bytes.size(), file) == bytes.size();
        }
    }
    std::fclose(file);
    return read && DecodeWave(bytes.data(), bytes.size(), sound);
}

void MixVoice(Voice &voice, const SoundData &sound, float *output, std::size_t frames)
{
    if (!sound.Valid())
    {
        voice.active = false;
        return;
    }
    if (!sound.pcmFloat.empty())
    {
        if (sound.channels == 2)
            MixFrames<float, 2>(voice, sound.pcmFloat.data(), sound.frames, 1.0f, output, frames);
        else
            MixFrames<float, 1>(voice, sound.pcmFloat.data(), sound.frames, 1.0f, output, frames);
    }
    else if (sound.channels == 2)
        MixFrames<std::int16_t, 2>(voice, sound.pcm16.data(), sound.frames, kInt16Scale, output, frames);
    else
        MixFrames<std::int16_t, 1>(voice, sound.pcm16.data(), sound.frames, kInt16Scale, output, frames);
}

float VolumeGain(std::uint32_t volume)
{
    const double clamped = static_cast<double>(std::min<std::uint32_t>(volume, 400u));
    return static_cast<float>(std::pow(10.0, (clamped - 400.0) * 10.0 / 2000.0));
}

WaveStream::~WaveStream()
{
    if (file_)
        std::fclose(file_);
}

bool WaveStream::Open(const char *fileName)
{
    if (!fileName || !fileName[0] || file_)
        return false;
    const std::string path = Priston::Platform::NormalizeAssetPath(fileName);
    std::FILE *file = std::fopen(path.c_str(), "rb");
    if (!file)
        return false;
    std::uint8_t header[12];
    long size = 0;
    bool valid = std::fseek(file, 0, SEEK_END) == 0 && (size = std::ftell(file)) >= 12 &&
        static_cast<std::size_t>(size) <= kMaximumWaveBytes && std::fseek(file, 0, SEEK_SET) == 0 &&
        std::fread(header, 1, sizeof(header), file) == sizeof(header) &&
        (HasFourCC(header, "RIFF") || HasFourCC(header, "JODO")) && HasFourCC(header + 8, "WAVE");
    WaveFormat format;
    bool hasData = false;
    std::size_t dataOffset = 0, dataBytes = 0;
    std::size_t offset = 12;
    const std::size_t fileSize = static_cast<std::size_t>(std::max(size, 0L));
    while (valid && offset + 8 <= fileSize)
    {
        std::uint8_t chunk[8];
        if (std::fseek(file, static_cast<long>(offset), SEEK_SET) != 0 || std::fread(chunk, 1, 8, file) != 8)
        {
            valid = false;
            break;
        }
        const std::uint32_t chunkSize = ReadU32(chunk + 4);
        const std::size_t body = offset + 8;
        if (chunkSize > fileSize - body)
        {
            valid = false;
            break;
        }
        if (HasFourCC(chunk, "fmt "))
        {
            std::uint8_t body40[40] = {};
            if (chunkSize < 16 || std::fread(body40, 1, std::min<std::uint32_t>(chunkSize, 40u), file) !=
                std::min<std::uint32_t>(chunkSize, 40u))
            {
                valid = false;
                break;
            }
            ReadFormatChunk(body40, chunkSize, format);
        }
        else if (HasFourCC(chunk, "data"))
        {
            hasData = true;
            dataOffset = body;
            dataBytes = chunkSize;
        }
        const std::size_t padded = static_cast<std::size_t>(chunkSize) + (chunkSize & 1u);
        if (padded > fileSize - body)
            break;
        offset = body + padded;
    }
    if (!valid || !Supported(format, dataBytes, hasData))
    {
        std::fclose(file);
        return false;
    }
    file_ = file;
    format_ = format;
    dataOffset_ = dataOffset;
    dataFrames_ = dataBytes / format.blockAlign;
    bytes_.resize(kReadFrames * format.blockAlign);
    Restart();
    return true;
}

void WaveStream::Restart()
{
    if (file_)
        std::fseek(file_, static_cast<long>(dataOffset_), SEEK_SET);
    nextFrame_ = 0;
    written_.store(0, std::memory_order_relaxed);
    read_.store(0, std::memory_order_relaxed);
}

bool WaveStream::Hungry() const
{
    return file_ && kCapacity - (written_.load(std::memory_order_relaxed) - read_.load(std::memory_order_acquire)) >=
        kReadFrames;
}

bool WaveStream::Fill(std::size_t limit)
{
    if (!file_)
        return false;
    std::uint64_t written = written_.load(std::memory_order_relaxed);
    std::size_t filled = 0;
    while (filled < limit && kCapacity - (written - read_.load(std::memory_order_acquire)) >= kReadFrames)
    {
        if (nextFrame_ == dataFrames_)
        {
            if (std::fseek(file_, static_cast<long>(dataOffset_), SEEK_SET) != 0)
                return false;
            nextFrame_ = 0;
        }
        const std::size_t frames = std::min(kReadFrames, dataFrames_ - nextFrame_);
        if (std::fread(bytes_.data(), format_.blockAlign, frames, file_) != frames)
            return false;
        const bool floating = IsFloatStorage(format_);
        for (std::size_t frame = 0; frame < frames; ++frame)
        {
            const std::uint8_t *source = bytes_.data() + frame * format_.blockAlign;
            float *target = ring_.data() + ((written + frame) & (kCapacity - 1)) * 2;
            for (std::uint32_t channel = 0; channel < 2; ++channel)
            {
                const std::uint8_t *sample = SampleOf(format_, source, channel);
                target[channel] = floating ? SampleAsFloat(format_, sample) :
                    static_cast<float>(SampleAsInt16(format_, sample)) * kInt16Scale;
            }
        }
        nextFrame_ += frames;
        filled += frames;
        written += frames;
        written_.store(written, std::memory_order_release);
    }
    return true;
}

void WaveStream::Mix(Voice &voice, float *output, std::size_t frames)
{
    const std::uint64_t read = read_.load(std::memory_order_relaxed);
    const std::size_t available = static_cast<std::size_t>(written_.load(std::memory_order_acquire) - read);
    for (std::size_t outputFrame = 0; outputFrame < frames && voice.active; ++outputFrame)
    {
        const std::size_t first = static_cast<std::size_t>(voice.frame);
        if (first + 1 >= available)
            break;
        const float fraction = static_cast<float>(voice.frame - static_cast<double>(first));
        const float *a = ring_.data() + ((read + first) & (kCapacity - 1)) * 2;
        const float *b = ring_.data() + ((read + first + 1) & (kCapacity - 1)) * 2;
        output[outputFrame * 2u] += (a[0] + (b[0] - a[0]) * fraction) * voice.gain;
        output[outputFrame * 2u + 1u] += (a[1] + (b[1] - a[1]) * fraction) * voice.gain;
        voice.frame += voice.step;
    }
    const std::size_t consumed = std::min(static_cast<std::size_t>(voice.frame), available);
    voice.frame -= static_cast<double>(consumed);
    read_.store(read + consumed, std::memory_order_release);
}
} // namespace Priston::Audio
