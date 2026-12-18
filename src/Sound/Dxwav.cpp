#include "Dxwav.h"

#include "Sound/AudioMixer.h"
#include "core/jobs/JobSystem.h"
#include "platform/Platform.h"
#include "platform/sdl/SubsystemLease.h"

#include <SDL.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace
{
using Priston::Audio::SoundData;
using Priston::Audio::Voice;
using Priston::Audio::WaveStream;

constexpr int RequestedOutputRate = 48000;
constexpr Uint16 RequestedOutputSamples = 1024;
// A sound first played while it loads still starts if it loaded within this time; later it would be out of place.
constexpr auto kLatePlayLimit = std::chrono::milliseconds(250);

class AudioMixer
{
public:
	~AudioMixer() { Shutdown(); }

	bool Initialize()
	{
		if (device_ != 0)
			return true;
		if (!audioSubsystem_.Acquire())
			return false;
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
			audioSubsystem_.Reset();
			return false;
		}
		active_.reserve(NUM_SOUNDS);
		stopping_ = false;
		streamer_ = std::thread([this] { Stream(); });
		SDL_PauseAudioDevice(device_, 0);
		return true;
	}

	void Shutdown()
	{
		if (device_ != 0)
		{
			{
				std::lock_guard<std::mutex> lock(streamMutex_);
				stopping_ = true;
			}
			streamWake_.notify_all();
			streamer_.join();
			SDL_PauseAudioDevice(device_, 1);
			SDL_LockAudioDevice(device_);
			voices_.fill(Voice{});
			listed_.fill(false);
			active_.clear();
			for (SoundData &sound : sounds_)
				sound = SoundData{};
			bgmVoice_ = Voice{};
			bgm_.reset();
			SDL_UnlockAudioDevice(device_);
			SDL_CloseAudioDevice(device_);
			device_ = 0;
		}
		audioSubsystem_.Reset();
	}

	void LoadSlot(std::size_t slot, SoundData sound)
	{
		SDL_LockAudioDevice(device_);
		voices_[slot] = Voice{};
		sounds_[slot] = std::move(sound);
		SDL_UnlockAudioDevice(device_);
	}

	void ClearSlot(std::size_t slot)
	{
		SDL_LockAudioDevice(device_);
		voices_[slot] = Voice{};
		sounds_[slot] = SoundData{};
		SDL_UnlockAudioDevice(device_);
	}

	bool Play(std::size_t slot, bool loop, DWORD volume, DWORD frequency, bool restart)
	{
		SDL_LockAudioDevice(device_);
		Voice &voice = voices_[slot];
		const bool valid = sounds_[slot].Valid();
		if (valid && (!voice.active || restart))
		{
			voice.active = true;
			voice.loop = loop;
			voice.frame = 0.0;
			voice.step = FrequencyStep(frequency);
			voice.gain = Priston::Audio::VolumeGain(volume);
			if (!listed_[slot])
			{
				listed_[slot] = true;
				active_.push_back(static_cast<std::uint16_t>(slot));
			}
		}
		SDL_UnlockAudioDevice(device_);
		return valid;
	}

	void Stop(std::size_t slot)
	{
		SDL_LockAudioDevice(device_);
		voices_[slot].active = false;
		voices_[slot].frame = 0.0;
		SDL_UnlockAudioDevice(device_);
	}

	void StopAll()
	{
		SDL_LockAudioDevice(device_);
		for (const std::uint16_t slot : active_)
		{
			voices_[slot].active = false;
			voices_[slot].frame = 0.0;
		}
		SDL_UnlockAudioDevice(device_);
	}

	bool IsPlaying(std::size_t slot) const
	{
		SDL_LockAudioDevice(device_);
		const bool active = voices_[slot].active;
		SDL_UnlockAudioDevice(device_);
		return active;
	}

	bool SetVolume(std::size_t slot, DWORD volume)
	{
		SDL_LockAudioDevice(device_);
		Voice &voice = voices_[slot];
		if (voice.active)
			voice.gain = Priston::Audio::VolumeGain(volume);
		SDL_UnlockAudioDevice(device_);
		return voice.active;
	}

	bool OpenBgm(const char *fileName)
	{
		auto stream = std::make_unique<WaveStream>();
		if (!stream->Open(fileName))
			return false;
		std::unique_ptr<WaveStream> previous;
		{
			std::lock_guard<std::mutex> lock(streamMutex_);
			SDL_LockAudioDevice(device_);
			bgmVoice_ = Voice{};
			previous = std::move(bgm_);
			bgm_ = std::move(stream);
			SDL_UnlockAudioDevice(device_);
		}
		streamWake_.notify_all();
		return true;
	}

	void ClearBgm()
	{
		if (device_ == 0)
			return;
		std::unique_ptr<WaveStream> previous;
		std::lock_guard<std::mutex> lock(streamMutex_);
		SDL_LockAudioDevice(device_);
		bgmVoice_ = Voice{};
		previous = std::move(bgm_);
		SDL_UnlockAudioDevice(device_);
	}

	bool PlayBgm()
	{
		if (device_ == 0)
			return false;
		{
			std::lock_guard<std::mutex> lock(streamMutex_);
			if (!bgm_)
				return false;
			SDL_LockAudioDevice(device_);
			bgmVoice_.active = false;
			SDL_UnlockAudioDevice(device_);
			bgm_->Restart();
			bgm_->Fill(WaveStream::kReadFrames);
			SDL_LockAudioDevice(device_);
			bgmVoice_.active = true;
			bgmVoice_.loop = true;
			bgmVoice_.frame = 0.0;
			bgmVoice_.step = static_cast<double>(bgm_->Rate()) / static_cast<double>(output_.freq);
			bgmVoice_.gain = Priston::Audio::VolumeGain(bgmVolume_);
			SDL_UnlockAudioDevice(device_);
		}
		streamWake_.notify_all();
		return true;
	}

	void StopBgm()
	{
		if (device_ == 0)
			return;
		SDL_LockAudioDevice(device_);
		bgmVoice_.active = false;
		bgmVoice_.frame = 0.0;
		SDL_UnlockAudioDevice(device_);
	}

	void SetBgmVolume(DWORD volume)
	{
		bgmVolume_ = std::min<DWORD>(volume, 400u);
		if (device_ == 0)
			return;
		SDL_LockAudioDevice(device_);
		bgmVoice_.gain = Priston::Audio::VolumeGain(bgmVolume_);
		SDL_UnlockAudioDevice(device_);
	}

private:
	double FrequencyStep(DWORD legacyFrequency) const
	{
		const std::uint64_t requested = static_cast<std::uint64_t>(legacyFrequency) * 10u;
		const std::uint64_t hertz = std::max<std::uint64_t>(100u, std::min<std::uint64_t>(requested, 200000u));
		return static_cast<double>(hertz) / static_cast<double>(output_.freq);
	}

	// Keeps the music's ring filled, reading the file off the game and audio threads.
	void Stream()
	{
		std::unique_lock<std::mutex> lock(streamMutex_);
		while (!stopping_)
		{
			if (bgm_ && bgm_->Hungry())
				bgm_->Fill();
			streamWake_.wait_for(lock, std::chrono::milliseconds(20));
		}
	}

	static void AudioCallback(void *userData, Uint8 *stream, int byteCount)
	{
		static_cast<AudioMixer *>(userData)->Mix(reinterpret_cast<float *>(stream),
			static_cast<std::size_t>(byteCount) / (sizeof(float) * 2u));
	}

	void Mix(float *output, std::size_t frameCount)
	{
		std::fill(output, output + frameCount * 2u, 0.0f);
		std::size_t kept = 0;
		for (const std::uint16_t slot : active_)
		{
			if (voices_[slot].active)
				Priston::Audio::MixVoice(voices_[slot], sounds_[slot], output, frameCount);
			if (voices_[slot].active)
				active_[kept++] = slot;
			else
				listed_[slot] = false;
		}
		active_.resize(kept);
		if (bgmVoice_.active && bgm_)
			bgm_->Mix(bgmVoice_, output, frameCount);
		for (std::size_t index = 0; index < frameCount * 2u; ++index)
			output[index] = std::max(-1.0f, std::min(1.0f, output[index]));
	}

	SDL_AudioDeviceID device_ = 0;
	SDL_AudioSpec output_{};
	Priston::Platform::SdlSubsystemLease audioSubsystem_{SDL_INIT_AUDIO};
	std::array<SoundData, NUM_SOUNDS> sounds_{};
	std::array<Voice, NUM_SOUNDS> voices_{};
	std::array<bool, NUM_SOUNDS> listed_{};
	std::vector<std::uint16_t> active_;
	std::unique_ptr<WaveStream> bgm_;
	Voice bgmVoice_{};
	DWORD bgmVolume_ = 400;
	std::thread streamer_;
	std::mutex streamMutex_;
	std::condition_variable streamWake_;
	bool stopping_ = false;
};

AudioMixer audio;

// A slot's sound is read and decoded on a job the first time it is played or replaced; a play requested meanwhile
// starts when it is loaded.
enum class SlotState : std::uint8_t
{
	Empty,
	Loading,
	Ready,
	Failed
};

struct PendingPlay
{
	bool active = false;
	bool loop = false;
	bool restart = false;
	bool timed = false;
	DWORD volume = 400;
	DWORD frequency = 2205;
	std::chrono::steady_clock::time_point deadline{};
};

struct SlotLoad
{
	SlotState state = SlotState::Empty;
	std::uint32_t generation = 0;
	PendingPlay pending;
};

std::mutex slotsMutex;
std::array<SlotLoad, NUM_SOUNDS> slots{};
std::vector<Priston::Jobs::JobHandle> loadJobs;

void InstallLoaded(std::size_t slot, std::uint32_t generation, SoundData sound)
{
	std::lock_guard<std::mutex> lock(slotsMutex);
	SlotLoad &load = slots[slot];
	if (load.generation != generation || load.state != SlotState::Loading)
		return;
	const PendingPlay pending = load.pending;
	load.pending = {};
	if (!sound.Valid())
	{
		load.state = SlotState::Failed;
		return;
	}
	audio.LoadSlot(slot, std::move(sound));
	load.state = SlotState::Ready;
	if (pending.active && (!pending.timed || std::chrono::steady_clock::now() <= pending.deadline))
		audio.Play(slot, pending.loop, pending.volume, pending.frequency, pending.restart);
}

// With slotsMutex held.
void RequestLoad(std::size_t slot, std::string fileName)
{
	SlotLoad &load = slots[slot];
	load.state = SlotState::Loading;
	load.pending = {};
	const std::uint32_t generation = ++load.generation;
	audio.ClearSlot(slot);
	loadJobs.erase(std::remove_if(loadJobs.begin(), loadJobs.end(),
		[](const Priston::Jobs::JobHandle &job) { return job.Done(); }), loadJobs.end());
	loadJobs.push_back(Priston::Jobs::JobSystem::Instance().Submit([slot, generation, fileName = std::move(fileName)] {
		SoundData sound;
		if (!Priston::Audio::ReadWaveFile(fileName.c_str(), sound))
			sound = SoundData{};
		InstallLoaded(slot, generation, std::move(sound));
	}));
}

void WaitForLoads()
{
	std::vector<Priston::Jobs::JobHandle> jobs;
	{
		std::lock_guard<std::mutex> lock(slotsMutex);
		jobs.swap(loadJobs);
	}
	for (const auto &job : jobs)
		Priston::Jobs::JobSystem::Instance().Wait(job);
}

BOOL PlaySlot(DWORD sound, DWORD flags, DWORD volume, DWORD frequency, bool restart)
{
	if (!g_bSoundPresent)
		return TRUE;
	if (sound >= NUM_SOUNDS)
		return FALSE;
	std::lock_guard<std::mutex> lock(slotsMutex);
	SlotLoad &load = slots[sound];
	if (load.state == SlotState::Ready)
		return audio.Play(sound, flags != 0, volume, frequency, restart) ? TRUE : FALSE;
	if (load.state == SlotState::Empty)
	{
		if (sound == 0 || !sangJuWav[sound - 1][0])
			return TRUE;
		RequestLoad(sound, sangJuWav[sound - 1]);
		load.pending.timed = true;
		load.pending.deadline = std::chrono::steady_clock::now() + kLatePlayLimit;
	}
	if (load.state == SlotState::Loading && (restart || !load.pending.active))
	{
		load.pending.active = true;
		load.pending.loop = flags != 0;
		load.pending.restart = restart;
		load.pending.volume = volume;
		load.pending.frequency = frequency;
	}
	return TRUE;
}

bool InitializeAudio()
{
	g_bSoundPresent = audio.Initialize() ? TRUE : FALSE;
	return g_bSoundPresent == TRUE;
}
} // namespace

BOOL g_bSoundPresent = FALSE;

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

void TermDX_Wav()
{
	WaitForLoads();
	audio.Shutdown();
	{
		std::lock_guard<std::mutex> lock(slotsMutex);
		for (SlotLoad &load : slots)
		{
			load.state = SlotState::Empty;
			load.pending = {};
			++load.generation;
		}
	}
	g_bSoundPresent = FALSE;
}

BOOL StopAllWav()
{
	if (!g_bSoundPresent)
		return FALSE;
	std::lock_guard<std::mutex> lock(slotsMutex);
	for (SlotLoad &load : slots)
		load.pending.active = false;
	audio.StopAll();
	return TRUE;
}

BOOL CreateBufferFromWaveFile2(const char *fileName, int buffer)
{
	if (buffer < 0 || buffer >= NUM_SOUNDS || !g_bSoundPresent || !fileName || !fileName[0])
		return FALSE;
	std::FILE *file = std::fopen(Priston::Platform::NormalizeAssetPath(fileName).c_str(), "rb");
	if (!file)
		return FALSE;
	std::fclose(file);
	std::lock_guard<std::mutex> lock(slotsMutex);
	RequestLoad(static_cast<std::size_t>(buffer), fileName);
	return TRUE;
}

BOOL PlayWav(DWORD sound, DWORD flags, DWORD volume, DWORD frequency)
{
	return PlaySlot(sound, flags, volume, frequency, false);
}

BOOL PlayWav2(DWORD sound, DWORD flags, DWORD volume, DWORD frequency)
{
	return PlaySlot(sound, flags, volume, frequency, true);
}

BOOL PlayWav_VolChange(DWORD sound, DWORD volume)
{
	if (!g_bSoundPresent)
		return TRUE;
	if (sound >= NUM_SOUNDS)
		return FALSE;
	std::lock_guard<std::mutex> lock(slotsMutex);
	SlotLoad &load = slots[sound];
	if (load.state == SlotState::Loading && load.pending.active)
	{
		load.pending.volume = volume;
		return TRUE;
	}
	return load.state == SlotState::Ready && audio.SetVolume(sound, volume) ? TRUE : FALSE;
}

BOOL IsPlayWav(DWORD sound)
{
	if (!g_bSoundPresent || sound >= NUM_SOUNDS)
		return FALSE;
	std::lock_guard<std::mutex> lock(slotsMutex);
	const SlotLoad &load = slots[sound];
	if (load.state == SlotState::Loading)
		return load.pending.active ? TRUE : FALSE;
	return load.state == SlotState::Ready && audio.IsPlaying(sound) ? TRUE : FALSE;
}

BOOL StopWav(int sound)
{
	if (!g_bSoundPresent || sound < 0 || sound >= NUM_SOUNDS)
		return FALSE;
	std::lock_guard<std::mutex> lock(slotsMutex);
	SlotLoad &load = slots[static_cast<std::size_t>(sound)];
	load.pending.active = false;
	if (load.state == SlotState::Ready)
		audio.Stop(static_cast<std::size_t>(sound));
	return TRUE;
}

BOOL InitDX_Wav2(HWND window)
{
	if (!InitializeAudio())
		return FALSE;
	// The sounds the game plays from the start, decoded across the job workers.
	std::vector<std::size_t> eager;
	for (std::size_t slot = 1; slot < NUM_SOUNDS; ++slot)
		if (sangJuWav[slot - 1][0] && sangJuWav_F[slot - 1] != 0)
			eager.push_back(slot);
	std::vector<SoundData> decoded(eager.size());
	Priston::Jobs::JobSystem::Instance().ParallelFor(eager.size(), [&](std::size_t index) {
		if (!Priston::Audio::ReadWaveFile(sangJuWav[eager[index] - 1], decoded[index]))
			decoded[index] = SoundData{};
	}, Priston::Jobs::Priority::Normal);
	{
		std::lock_guard<std::mutex> lock(slotsMutex);
		for (std::size_t index = 0; index < eager.size(); ++index)
		{
			SlotLoad &load = slots[eager[index]];
			++load.generation;
			load.pending = {};
			if (!decoded[index].Valid())
			{
				load.state = SlotState::Failed;
				continue;
			}
			audio.LoadSlot(eager[index], std::move(decoded[index]));
			load.state = SlotState::Ready;
		}
	}
	return Init_BGM(window);
}

void TermDX_Wav2()
{
	Uninit_BGM();
	TermDX_Wav();
}

int isPlaying(int sound)
{
	return sound >= 0 && IsPlayWav(static_cast<DWORD>(sound)) ? TRUE : FALSE;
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
		return FALSE;
	return audio.OpenBgm(fileName) ? TRUE : FALSE;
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

void InitAudioDevice()
{
	InitializeAudio();
}
