#include "Dxwav.h"

#include "platform/Platform.h"

#include <SDL.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace
{
constexpr std::size_t MaximumWaveBytes = 512u * 1024u * 1024u;
constexpr int RequestedOutputRate = 48000;
constexpr Uint16 RequestedOutputSamples = 1024;

std::uint16_t ReadU16(const std::uint8_t *bytes)
{
	return static_cast<std::uint16_t>(bytes[0]) |
	       static_cast<std::uint16_t>(static_cast<std::uint16_t>(bytes[1]) << 8u);
}

std::uint32_t ReadU32(const std::uint8_t *bytes)
{
	return static_cast<std::uint32_t>(bytes[0]) |
	       (static_cast<std::uint32_t>(bytes[1]) << 8u) |
	       (static_cast<std::uint32_t>(bytes[2]) << 16u) |
	       (static_cast<std::uint32_t>(bytes[3]) << 24u);
}

bool HasFourCC(const std::uint8_t *bytes, const char (&fourCC)[5])
{
	return std::memcmp(bytes, fourCC, 4) == 0;
}

struct SoundBuffer
{
	std::vector<std::uint8_t> samples;
	std::uint32_t sampleRate = 0;
	std::uint16_t channels = 0;
	std::uint16_t bitsPerSample = 0;
	std::uint16_t blockAlign = 0;
	std::uint16_t format = 0;

	std::size_t FrameCount() const
	{
		return blockAlign ? samples.size() / blockAlign : 0;
	}

	bool IsValid() const
	{
		return sampleRate != 0 && channels != 0 && blockAlign != 0 && FrameCount() != 0;
	}
};

struct Playback
{
	bool active = false;
	bool loop = false;
	double frame = 0.0;
	double step = 1.0;
	float leftGain = 1.0f;
	float rightGain = 1.0f;
};

bool ParseWave(const std::uint8_t *bytes, std::size_t size, SoundBuffer &result)
{
	if (!bytes || size < 12 ||
	    (!HasFourCC(bytes, "RIFF") && !HasFourCC(bytes, "JODO")) ||
	    !HasFourCC(bytes + 8, "WAVE"))
	{
		return false;
	}

	std::uint16_t format = 0;
	std::uint16_t channels = 0;
	std::uint32_t sampleRate = 0;
	std::uint16_t blockAlign = 0;
	std::uint16_t bitsPerSample = 0;
	const std::uint8_t *sampleData = nullptr;
	std::size_t sampleBytes = 0;

	std::size_t offset = 12;
	while (offset + 8 <= size)
	{
		const std::uint8_t *chunk = bytes + offset;
		const std::uint32_t chunkSize = ReadU32(chunk + 4);
		const std::size_t dataOffset = offset + 8;
		if (chunkSize > size - dataOffset)
		{
			return false;
		}

		if (HasFourCC(chunk, "fmt "))
		{
			if (chunkSize < 16)
			{
				return false;
			}
			format = ReadU16(bytes + dataOffset);
			channels = ReadU16(bytes + dataOffset + 2);
			sampleRate = ReadU32(bytes + dataOffset + 4);
			blockAlign = ReadU16(bytes + dataOffset + 12);
			bitsPerSample = ReadU16(bytes + dataOffset + 14);
			if (format == 0xfffeu && chunkSize >= 40)
			{
				format = ReadU16(bytes + dataOffset + 24);
			}
		}
		else if (HasFourCC(chunk, "data"))
		{
			sampleData = bytes + dataOffset;
			sampleBytes = chunkSize;
		}

		const std::size_t padded = static_cast<std::size_t>(chunkSize) + (chunkSize & 1u);
		if (padded > size - dataOffset)
		{
			break;
		}
		offset = dataOffset + padded;
	}

	const bool supportedPcm = format == 1u &&
		(bitsPerSample == 8u || bitsPerSample == 16u || bitsPerSample == 24u || bitsPerSample == 32u);
	const bool supportedFloat = format == 3u && bitsPerSample == 32u;
	const std::uint32_t bytesPerSample = bitsPerSample / 8u;
	if ((!supportedPcm && !supportedFloat) || channels == 0 || channels > 8 ||
	    sampleRate == 0 || bytesPerSample == 0 || blockAlign < channels * bytesPerSample ||
	    !sampleData || sampleBytes < blockAlign)
	{
		return false;
	}

	sampleBytes -= sampleBytes % blockAlign;
	result.samples.assign(sampleData, sampleData + sampleBytes);
	result.sampleRate = sampleRate;
	result.channels = channels;
	result.bitsPerSample = bitsPerSample;
	result.blockAlign = blockAlign;
	result.format = format;
	return result.IsValid();
}

bool ReadWaveFile(const char *fileName, SoundBuffer &result)
{
	if (!fileName || !fileName[0])
	{
		return false;
	}

	const std::string path = Priston::Platform::NormalizeAssetPath(fileName);
	FILE *file = fopen(path.c_str(), "rb");
	if (!file)
	{
		return false;
	}
	if (fseek(file, 0, SEEK_END) != 0)
	{
		fclose(file);
		return false;
	}
	const long fileSize = ftell(file);
	if (fileSize < 12 || static_cast<std::size_t>(fileSize) > MaximumWaveBytes || fseek(file, 0, SEEK_SET) != 0)
	{
		fclose(file);
		return false;
	}

	std::vector<std::uint8_t> bytes(static_cast<std::size_t>(fileSize));
	const bool read = fread(bytes.data(), 1, bytes.size(), file) == bytes.size();
	fclose(file);
	return read && ParseWave(bytes.data(), bytes.size(), result);
}

float LegacyVolumeGain(DWORD volume)
{
	const double clamped = static_cast<double>(std::min<DWORD>(volume, 400u));
	const double hundredthsOfDecibel = (clamped - 400.0) * 10.0;
	return static_cast<float>(std::pow(10.0, hundredthsOfDecibel / 2000.0));
}

void LegacyPanGains(DWORD pan, float &left, float &right)
{
	const double clamped = static_cast<double>(std::min<DWORD>(pan, 800u));
	const double hundredthsOfDecibel = (clamped - 400.0) * 10.0;
	left = 1.0f;
	right = 1.0f;
	if (hundredthsOfDecibel < 0.0)
	{
		right = static_cast<float>(std::pow(10.0, hundredthsOfDecibel / 2000.0));
	}
	else if (hundredthsOfDecibel > 0.0)
	{
		left = static_cast<float>(std::pow(10.0, -hundredthsOfDecibel / 2000.0));
	}
}

float ReadSample(const SoundBuffer &buffer, std::size_t frame, std::size_t outputChannel)
{
	const std::size_t sourceChannel = buffer.channels == 1 ? 0 : std::min<std::size_t>(outputChannel, buffer.channels - 1);
	const std::size_t byteOffset = frame * buffer.blockAlign + sourceChannel * (buffer.bitsPerSample / 8u);
	const std::uint8_t *sample = buffer.samples.data() + byteOffset;

	if (buffer.format == 3u)
	{
		float value = 0.0f;
		std::memcpy(&value, sample, sizeof(value));
		return std::isfinite(value) ? value : 0.0f;
	}

	switch (buffer.bitsPerSample)
	{
	case 8:
		return (static_cast<float>(sample[0]) - 128.0f) / 128.0f;
	case 16:
		return static_cast<float>(static_cast<std::int16_t>(ReadU16(sample))) / 32768.0f;
	case 24:
	{
		std::int32_t value = static_cast<std::int32_t>(sample[0]) |
			(static_cast<std::int32_t>(sample[1]) << 8u) |
			(static_cast<std::int32_t>(sample[2]) << 16u);
		if ((value & 0x00800000) != 0)
		{
			value |= static_cast<std::int32_t>(0xff000000u);
		}
		return static_cast<float>(value) / 8388608.0f;
	}
	case 32:
		return static_cast<float>(static_cast<double>(static_cast<std::int32_t>(ReadU32(sample))) / 2147483648.0);
	default:
		return 0.0f;
	}
}

class AudioMixer
{
public:
	bool Initialize()
	{
		if (device_ != 0)
		{
			return true;
		}
		ownsAudioSubsystem_ = (SDL_WasInit(SDL_INIT_AUDIO) & SDL_INIT_AUDIO) == 0;
		if (ownsAudioSubsystem_ && SDL_InitSubSystem(SDL_INIT_AUDIO) != 0)
		{
			return false;
		}

		SDL_AudioSpec requested{};
		requested.freq = RequestedOutputRate;
		requested.format = AUDIO_F32SYS;
		requested.channels = 2;
		requested.samples = RequestedOutputSamples;
		requested.callback = &AudioMixer::AudioCallback;
		requested.userdata = this;
		device_ = SDL_OpenAudioDevice(nullptr, 0, &requested, &output_, 0);
		if (device_ == 0)
		{
			if (ownsAudioSubsystem_)
			{
				SDL_QuitSubSystem(SDL_INIT_AUDIO);
				ownsAudioSubsystem_ = false;
			}
			return false;
		}
		SDL_PauseAudioDevice(device_, 0);
		return true;
	}

	void Shutdown()
	{
		if (device_ != 0)
		{
			SDL_PauseAudioDevice(device_, 1);
			SDL_LockAudioDevice(device_);
			voices_.fill(Playback{});
			for (SoundBuffer &buffer : buffers_)
			{
				buffer = SoundBuffer{};
			}
			bgmVoice_ = Playback{};
			bgm_ = SoundBuffer{};
			SDL_UnlockAudioDevice(device_);
			SDL_CloseAudioDevice(device_);
			device_ = 0;
		}
		if (ownsAudioSubsystem_)
		{
			SDL_QuitSubSystem(SDL_INIT_AUDIO);
			ownsAudioSubsystem_ = false;
		}
	}

	bool LoadSlot(std::size_t slot, SoundBuffer buffer)
	{
		if (slot >= buffers_.size() || !buffer.IsValid() || device_ == 0)
		{
			return false;
		}
		SDL_LockAudioDevice(device_);
		voices_[slot] = Playback{};
		buffers_[slot] = std::move(buffer);
		SDL_UnlockAudioDevice(device_);
		return true;
	}

	bool HasSlot(std::size_t slot) const
	{
		if (slot >= buffers_.size() || device_ == 0)
		{
			return false;
		}
		SDL_LockAudioDevice(device_);
		const bool valid = buffers_[slot].IsValid();
		SDL_UnlockAudioDevice(device_);
		return valid;
	}

	bool ClearSlot(std::size_t slot)
	{
		if (slot >= buffers_.size() || device_ == 0)
		{
			return false;
		}
		SDL_LockAudioDevice(device_);
		const bool existed = buffers_[slot].IsValid();
		voices_[slot] = Playback{};
		buffers_[slot] = SoundBuffer{};
		SDL_UnlockAudioDevice(device_);
		return existed;
	}

	bool Play(std::size_t slot, bool loop, DWORD volume, DWORD frequency, DWORD pan, bool restart)
	{
		if (slot >= buffers_.size() || device_ == 0)
		{
			return false;
		}
		SDL_LockAudioDevice(device_);
		SoundBuffer &buffer = buffers_[slot];
		Playback &voice = voices_[slot];
		if (!buffer.IsValid())
		{
			SDL_UnlockAudioDevice(device_);
			return false;
		}
		if (voice.active && !restart)
		{
			SDL_UnlockAudioDevice(device_);
			return true;
		}
		voice.active = true;
		voice.loop = loop;
		voice.frame = 0.0;
		voice.step = FrequencyStep(frequency);
		SetVoiceGains(voice, volume, pan);
		SDL_UnlockAudioDevice(device_);
		return true;
	}

	bool Stop(std::size_t slot)
	{
		if (slot >= voices_.size() || device_ == 0)
		{
			return false;
		}
		SDL_LockAudioDevice(device_);
		voices_[slot].active = false;
		voices_[slot].frame = 0.0;
		SDL_UnlockAudioDevice(device_);
		return true;
	}

	void StopAll()
	{
		if (device_ == 0)
		{
			return;
		}
		SDL_LockAudioDevice(device_);
		for (Playback &voice : voices_)
		{
			voice.active = false;
			voice.frame = 0.0;
		}
		SDL_UnlockAudioDevice(device_);
	}

	bool IsPlaying(std::size_t slot) const
	{
		if (slot >= voices_.size() || device_ == 0)
		{
			return false;
		}
		SDL_LockAudioDevice(device_);
		const bool active = voices_[slot].active;
		SDL_UnlockAudioDevice(device_);
		return active;
	}

	bool SetVolume(std::size_t slot, DWORD volume)
	{
		return ChangeVoice(slot, [volume](Playback &voice) {
			const float previousVolume = std::max(voice.leftGain, voice.rightGain);
			const float panLeft = previousVolume > 0.0f ? voice.leftGain / previousVolume : 1.0f;
			const float panRight = previousVolume > 0.0f ? voice.rightGain / previousVolume : 1.0f;
			const float gain = LegacyVolumeGain(volume);
			voice.leftGain = gain * panLeft;
			voice.rightGain = gain * panRight;
		});
	}

	bool SetFrequency(std::size_t slot, DWORD frequency)
	{
		return ChangeVoice(slot, [this, frequency](Playback &voice) { voice.step = FrequencyStep(frequency); });
	}

	bool SetPan(std::size_t slot, DWORD pan)
	{
		return ChangeVoice(slot, [pan](Playback &voice) {
			const float volume = std::max(voice.leftGain, voice.rightGain);
			float left = 1.0f;
			float right = 1.0f;
			LegacyPanGains(pan, left, right);
			voice.leftGain = volume * left;
			voice.rightGain = volume * right;
		});
	}

	BYTE MouthSample() const
	{
		if (device_ == 0)
		{
			return 0;
		}
		SDL_LockAudioDevice(device_);
		BYTE result = 0;
		const SoundBuffer &buffer = buffers_[0];
		const Playback &voice = voices_[0];
		if (voice.active && buffer.IsValid())
		{
			const std::size_t frame = std::min<std::size_t>(static_cast<std::size_t>(voice.frame), buffer.FrameCount() - 1);
			result = static_cast<BYTE>(std::min(1.0f, std::fabs(ReadSample(buffer, frame, 0))) * 255.0f);
		}
		SDL_UnlockAudioDevice(device_);
		return result;
	}

	bool LoadBgm(SoundBuffer buffer)
	{
		if (!buffer.IsValid() || device_ == 0)
		{
			return false;
		}
		SDL_LockAudioDevice(device_);
		bgmVoice_ = Playback{};
		bgm_ = std::move(buffer);
		SDL_UnlockAudioDevice(device_);
		return true;
	}

	void ClearBgm()
	{
		if (device_ == 0)
		{
			return;
		}
		SDL_LockAudioDevice(device_);
		bgmVoice_ = Playback{};
		bgm_ = SoundBuffer{};
		SDL_UnlockAudioDevice(device_);
	}

	bool PlayBgm()
	{
		if (device_ == 0)
		{
			return false;
		}
		SDL_LockAudioDevice(device_);
		if (!bgm_.IsValid())
		{
			SDL_UnlockAudioDevice(device_);
			return false;
		}
		bgmVoice_.active = true;
		bgmVoice_.loop = true;
		bgmVoice_.frame = 0.0;
		bgmVoice_.step = static_cast<double>(bgm_.sampleRate) / static_cast<double>(output_.freq);
		SetVoiceGains(bgmVoice_, bgmVolume_, 400);
		SDL_UnlockAudioDevice(device_);
		return true;
	}

	void StopBgm()
	{
		if (device_ == 0)
		{
			return;
		}
		SDL_LockAudioDevice(device_);
		bgmVoice_.active = false;
		bgmVoice_.frame = 0.0;
		SDL_UnlockAudioDevice(device_);
	}

	void SetBgmVolume(DWORD volume)
	{
		bgmVolume_ = std::min<DWORD>(volume, 400u);
		if (device_ == 0)
		{
			return;
		}
		SDL_LockAudioDevice(device_);
		SetVoiceGains(bgmVoice_, bgmVolume_, 400);
		SDL_UnlockAudioDevice(device_);
	}

private:
	template <typename Operation>
	bool ChangeVoice(std::size_t slot, Operation operation)
	{
		if (slot >= voices_.size() || device_ == 0)
		{
			return false;
		}
		SDL_LockAudioDevice(device_);
		Playback &voice = voices_[slot];
		const bool changed = voice.active;
		if (changed)
		{
			operation(voice);
		}
		SDL_UnlockAudioDevice(device_);
		return changed;
	}

	double FrequencyStep(DWORD legacyFrequency) const
	{
		const std::uint64_t requested = static_cast<std::uint64_t>(legacyFrequency) * 10u;
		const std::uint64_t hertz = std::max<std::uint64_t>(100u, std::min<std::uint64_t>(requested, 200000u));
		return static_cast<double>(hertz) / static_cast<double>(output_.freq);
	}

	static void SetVoiceGains(Playback &voice, DWORD volume, DWORD pan)
	{
		float left = 1.0f;
		float right = 1.0f;
		LegacyPanGains(pan, left, right);
		const float gain = LegacyVolumeGain(volume);
		voice.leftGain = gain * left;
		voice.rightGain = gain * right;
	}

	static void AudioCallback(void *userData, Uint8 *stream, int byteCount)
	{
		static_cast<AudioMixer *>(userData)->Mix(reinterpret_cast<float *>(stream),
			static_cast<std::size_t>(byteCount) / (sizeof(float) * 2u));
	}

	void Mix(float *output, std::size_t frameCount)
	{
		std::fill(output, output + frameCount * 2u, 0.0f);
		for (std::size_t slot = 0; slot < voices_.size(); ++slot)
		{
			if (voices_[slot].active)
			{
				MixVoice(voices_[slot], buffers_[slot], output, frameCount);
			}
		}
		if (bgmVoice_.active)
		{
			MixVoice(bgmVoice_, bgm_, output, frameCount);
		}
		for (std::size_t index = 0; index < frameCount * 2u; ++index)
		{
			output[index] = std::max(-1.0f, std::min(1.0f, output[index]));
		}
	}

	static void MixVoice(Playback &voice, const SoundBuffer &buffer, float *output, std::size_t outputFrames)
	{
		const std::size_t sourceFrames = buffer.FrameCount();
		if (!buffer.IsValid() || sourceFrames == 0)
		{
			voice.active = false;
			return;
		}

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
			const float firstLeft = ReadSample(buffer, first, 0);
			const float firstRight = ReadSample(buffer, first, 1);
			const float left = firstLeft + (ReadSample(buffer, second, 0) - firstLeft) * fraction;
			const float right = firstRight + (ReadSample(buffer, second, 1) - firstRight) * fraction;
			output[outputFrame * 2u] += left * voice.leftGain;
			output[outputFrame * 2u + 1u] += right * voice.rightGain;
			voice.frame += voice.step;
		}
	}

	SDL_AudioDeviceID device_ = 0;
	SDL_AudioSpec output_{};
	bool ownsAudioSubsystem_ = false;
	std::array<SoundBuffer, NUM_SOUNDS> buffers_{};
	std::array<Playback, NUM_SOUNDS> voices_{};
	SoundBuffer bgm_{};
	Playback bgmVoice_{};
	DWORD bgmVolume_ = 400;
};

AudioMixer audio;

bool EnsureSoundLoaded(DWORD sound)
{
	if (sound >= NUM_SOUNDS)
	{
		return false;
	}
	if (audio.HasSlot(sound))
	{
		return true;
	}
	if (sound == 0 || !sangJuWav[sound - 1][0])
	{
		return false;
	}
	return CreateBufferFromWaveFile(sangJuWav[sound - 1], sound) == TRUE;
}

bool InitializeAudio()
{
	g_bSoundPresent = wav_opt && audio.Initialize() ? TRUE : FALSE;
	return g_bSoundPresent == TRUE;
}
} // namespace

int numSound = 0;
char dataDir[64] = {};
BOOL wav_opt = TRUE;
BOOL g_bSoundPresent = FALSE;
BOOL g_bSoundPaused = FALSE;

char sangJuWav[NUM_SOUNDS][64] = {};
int sangJuWav_F[NUM_SOUNDS] = {1};
char *sangJuWav2[NUM_SOUNDS] = {
	const_cast<char *>("wav\\rain01.wav"),
	const_cast<char *>("wav\\thunder1.wav"),
	const_cast<char *>("wav\\Button.wav"),
	const_cast<char *>("wav\\New.wav"),
	const_cast<char *>("Wav\\CharacterDelete.wav"),
	const_cast<char *>("Wav\\ButtonBack.wav"),
	const_cast<char *>("Wav\\CharacterSelect.wav"),
	const_cast<char *>("Wav\\NewChar.wav"),
	const_cast<char *>("Wav\\Fire.wav"),
	const_cast<char *>("Wav\\Thunder.wav"),
	const_cast<char *>("Wav\\GameStart.wav"),
	const_cast<char *>("Wav\\Login.wav"),
	nullptr};

BOOL InitDX_Wav(HWND)
{
	if (!InitializeAudio())
	{
		return FALSE;
	}
	static const char *initialSounds[] = {
		"wav\\bgm0.wav", "wav\\rain01.wav", "wav\\thunder1.wav", "wav\\step01.wav",
		"Wav\\Effects\\weapon\\one hand swing - small 3.wav"};
	for (std::size_t index = 0; index < sizeof(initialSounds) / sizeof(initialSounds[0]); ++index)
	{
		if (CreateBufferFromWaveFile(initialSounds[index], static_cast<DWORD>(index)))
		{
			++numSound;
		}
	}
	return TRUE;
}

void TermDX_Wav()
{
	audio.Shutdown();
	g_bSoundPresent = FALSE;
}

BOOL StopAllWav()
{
	if (!g_bSoundPresent)
	{
		return FALSE;
	}
	audio.StopAll();
	return TRUE;
}

BOOL CreateBufferFromWaveFile(const char *fileName, DWORD buffer)
{
	if (buffer >= NUM_SOUNDS || !g_bSoundPresent)
	{
		return FALSE;
	}
	SoundBuffer decoded;
	return ReadWaveFile(fileName, decoded) && audio.LoadSlot(buffer, std::move(decoded)) ? TRUE : FALSE;
}

BOOL CreateBufferFromWaveFile2(const char *fileName, int buffer)
{
	if (buffer < 0 || buffer >= NUM_SOUNDS || !g_bSoundPresent)
	{
		return FALSE;
	}
	SoundBuffer decoded;
	return ReadWaveFile(fileName, decoded) && audio.LoadSlot(static_cast<std::size_t>(buffer), std::move(decoded)) ? TRUE : FALSE;
}

BOOL CreateBufferFromWavBUF(unsigned char *waveBuffer, unsigned int buffer)
{
	if (!waveBuffer || buffer >= NUM_SOUNDS || !g_bSoundPresent)
	{
		return FALSE;
	}
	const std::size_t totalBytes = static_cast<std::size_t>(ReadU32(waveBuffer + 4)) + 8u;
	if (totalBytes < 12 || totalBytes > MaximumWaveBytes)
	{
		return FALSE;
	}
	SoundBuffer decoded;
	return ParseWave(waveBuffer, totalBytes, decoded) && audio.LoadSlot(buffer, std::move(decoded)) ? TRUE : FALSE;
}

BOOL sBufferClear(int buffer)
{
	return buffer >= 0 && audio.ClearSlot(static_cast<std::size_t>(buffer)) ? TRUE : FALSE;
}

BOOL PlayWav(DWORD sound, DWORD flags, DWORD volume, DWORD frequency)
{
	if (g_bSoundPaused || !g_bSoundPresent)
	{
		return TRUE;
	}
	if (!EnsureSoundLoaded(sound))
	{
		return sound < NUM_SOUNDS ? TRUE : FALSE;
	}
	return audio.Play(sound, flags != 0, volume, frequency, 400, false) ? TRUE : FALSE;
}

BOOL PlayWav2(DWORD sound, DWORD flags, DWORD volume, DWORD frequency)
{
	if (g_bSoundPaused || !g_bSoundPresent)
	{
		return TRUE;
	}
	if (!EnsureSoundLoaded(sound))
	{
		return sound < NUM_SOUNDS ? TRUE : FALSE;
	}
	return audio.Play(sound, flags != 0, volume, frequency, 400, true) ? TRUE : FALSE;
}

BOOL PlayWav3(DWORD sound, DWORD flags, DWORD volume, DWORD frequency, DWORD pan)
{
	if (g_bSoundPaused || !g_bSoundPresent)
	{
		return TRUE;
	}
	if (!EnsureSoundLoaded(sound))
	{
		return sound < NUM_SOUNDS ? TRUE : FALSE;
	}
	return audio.Play(sound, flags != 0, volume, frequency, pan, true) ? TRUE : FALSE;
}

BOOL PlayWav_VolChange(DWORD sound, DWORD volume)
{
	if (g_bSoundPaused || !g_bSoundPresent)
	{
		return TRUE;
	}
	return sound < NUM_SOUNDS && audio.SetVolume(sound, volume) ? TRUE : FALSE;
}

BOOL PlayWav_FrequencyChange(DWORD sound, DWORD frequency)
{
	if (g_bSoundPaused || !g_bSoundPresent)
	{
		return TRUE;
	}
	return sound < NUM_SOUNDS && audio.SetFrequency(sound, frequency) ? TRUE : FALSE;
}

BOOL PlayWav_PanChange(DWORD sound, DWORD pan)
{
	if (g_bSoundPaused || !g_bSoundPresent)
	{
		return TRUE;
	}
	return sound < NUM_SOUNDS && audio.SetPan(sound, pan) ? TRUE : FALSE;
}

BOOL IsPlayWav(DWORD sound)
{
	return !g_bSoundPaused && g_bSoundPresent && sound < NUM_SOUNDS && audio.IsPlaying(sound) ? TRUE : FALSE;
}

BOOL StopWav(int sound)
{
	return g_bSoundPresent && sound >= 0 && sound < NUM_SOUNDS && audio.Stop(static_cast<std::size_t>(sound)) ? TRUE : FALSE;
}

BOOL InitDX_Wav2(HWND window)
{
	if (!InitializeAudio())
	{
		return FALSE;
	}
	for (int slot = 1; slot < NUM_SOUNDS; ++slot)
	{
		if (sangJuWav[slot - 1][0] && sangJuWav_F[slot - 1] != 0)
		{
			CreateBufferFromWaveFile(sangJuWav[slot - 1], static_cast<DWORD>(slot));
		}
	}
	return Init_BGM(window);
}

void TermDX_Wav2()
{
	Uninit_BGM();
	TermDX_Wav();
}

void allWAVE_playORstop(int flag)
{
	if (flag == 0)
	{
		StopAllWav();
	}
	else if (audio.HasSlot(0))
	{
		audio.Play(0, false, 400, 2205, 400, true);
	}
}

BYTE getmouTH()
{
	return audio.MouthSample();
}

int isPlaying(int sound)
{
	return sound >= 0 && IsPlayWav(static_cast<DWORD>(sound)) ? TRUE : FALSE;
}

int BackMusic_Load(int stageNumber)
{
	static const char *backgroundMusic[] = {"wav\\622s.wav"};
	if (stageNumber < 0 || stageNumber >= static_cast<int>(sizeof(backgroundMusic) / sizeof(backgroundMusic[0])))
	{
		return FALSE;
	}
	std::string fileName = dataDir;
	fileName += backgroundMusic[stageNumber];
	return CreateBufferFromWaveFile(fileName.c_str(), 0);
}

void BackMusicPlay()
{
	PlayWav(0, 1);
}

void BackMusicClr()
{
	StopAllWav();
	sBufferClear(0);
}

void BackMusic_Stop()
{
	StopWav(0);
}

BOOL Init_BGM(HWND)
{
	return InitializeAudio() ? TRUE : FALSE;
}

void Uninit_BGM()
{
	audio.ClearBgm();
}

BOOL OpenBGM(const char *fileName)
{
	if (!InitializeAudio())
	{
		return FALSE;
	}
	SoundBuffer decoded;
	return ReadWaveFile(fileName, decoded) && audio.LoadBgm(std::move(decoded)) ? TRUE : FALSE;
}

void PlayBGM()
{
	audio.PlayBgm();
}

void StopBGM()
{
	audio.StopBgm();
}

void SetVolumeBGM(DWORD volume)
{
	audio.SetBgmVolume(volume);
}

void InitDirectSound()
{
	InitializeAudio();
}
