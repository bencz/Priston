#include "presentation/media/ParkDXPlayer.h"

#include "platform/Platform.h"
#include "platform/sdl/SubsystemLease.h"
#include "compat/render/GameRenderDevice.h"

#include <SDL.h>

extern "C"
{
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/channel_layout.h>
#include <libavutil/error.h>
#include <libavutil/imgutils.h>
#include <libavutil/mathematics.h>
#include <libswresample/swresample.h>
#include <libswscale/swscale.h>
}

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <limits>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace
{
using Clock = std::chrono::steady_clock;

constexpr int kAudioSampleRate = 48000;
constexpr int kAudioChannels = 2;
constexpr std::size_t kMaximumQueuedAudioBytes =
    static_cast<std::size_t>(kAudioSampleRate) * kAudioChannels * sizeof(std::int16_t) * 2u;
constexpr auto kInputTimeout = std::chrono::seconds(15);

std::string AvError(int error)
{
    char message[AV_ERROR_MAX_STRING_SIZE] = {};
    if(av_strerror(error, message, sizeof(message)) < 0)
        return "unknown FFmpeg error";
    return message;
}

void ReportAvError(const char* operation, int error)
{
    std::fprintf(stderr, "Park player: %s: %s\n", operation, AvError(error).c_str());
}

bool HasUrlScheme(const char* path)
{
    if(!path)
        return false;
    const char* separator = std::strstr(path, "://");
    return separator && separator != path;
}

std::string ResolveMediaPath(const char* path)
{
    if(HasUrlScheme(path))
        return path;
    return Priston::Platform::ResolveCaseInsensitivePath(
        Priston::Platform::NormalizeAssetPath(path));
}

void PresentParkPlayer();
}

struct CParkPlayer::Impl
{
    AVFormatContext* format = nullptr;
    AVCodecContext* videoCodec = nullptr;
    AVCodecContext* audioCodec = nullptr;
    SwsContext* scaler = nullptr;
    SwrContext* resampler = nullptr;
    AVChannelLayout resamplerInputLayout{};
    AVSampleFormat resamplerInputFormat = AV_SAMPLE_FMT_NONE;
    int resamplerInputRate = 0;
    int videoStream = -1;
    int audioStream = -1;

    Priston::Platform::SdlSubsystemLease audioSubsystem{SDL_INIT_AUDIO};
    SDL_AudioDeviceID audioDevice = 0;
    std::thread decodeThread;
    std::atomic<bool> stopRequested{false};
    std::atomic<bool> playing{false};
    std::atomic<bool> loaded{false};
    std::atomic<std::int64_t> inputDeadlineNanoseconds{0};
    std::mutex waitMutex;
    std::condition_variable waitCondition;

    std::mutex frameMutex;
    std::vector<std::uint8_t> pendingRgba;
    int pendingWidth = 0;
    int pendingHeight = 0;
    std::uint64_t pendingSequence = 0;
    std::uint64_t displayedSequence = 0;
    std::unique_ptr<GameSurface> surface;
    RECT destination{};

    static int InterruptIo(void* opaque)
    {
        auto* self = static_cast<Impl*>(opaque);
        if(!self || self->stopRequested.load(std::memory_order_relaxed))
            return 1;
        const std::int64_t deadline = self->inputDeadlineNanoseconds.load(std::memory_order_relaxed);
        if(deadline <= 0)
            return 0;
        const auto now = Clock::now().time_since_epoch();
        return std::chrono::duration_cast<std::chrono::nanoseconds>(now).count() >= deadline ? 1 : 0;
    }

    void SetInputDeadline()
    {
        const auto deadline = (Clock::now() + kInputTimeout).time_since_epoch();
        inputDeadlineNanoseconds.store(
            std::chrono::duration_cast<std::chrono::nanoseconds>(deadline).count(),
            std::memory_order_relaxed);
    }

    void ClearInputDeadline()
    {
        inputDeadlineNanoseconds.store(0, std::memory_order_relaxed);
    }

    static AVCodecContext* OpenDecoder(AVFormatContext* input, int streamIndex)
    {
        if(!input || streamIndex < 0 || static_cast<unsigned int>(streamIndex) >= input->nb_streams)
            return nullptr;
        AVStream* stream = input->streams[streamIndex];
        const AVCodec* codec = avcodec_find_decoder(stream->codecpar->codec_id);
        if(!codec)
            return nullptr;
        AVCodecContext* context = avcodec_alloc_context3(codec);
        if(!context)
            return nullptr;
        int result = avcodec_parameters_to_context(context, stream->codecpar);
        if(result >= 0)
        {
            context->pkt_timebase = stream->time_base;
            result = avcodec_open2(context, codec, nullptr);
        }
        if(result < 0)
        {
            ReportAvError("cannot open decoder", result);
            avcodec_free_context(&context);
        }
        return context;
    }

    bool OpenAudioDevice()
    {
        if(!audioCodec)
            return false;
        if(!audioSubsystem.Acquire())
        {
            std::fprintf(stderr, "Park player: cannot initialize SDL audio: %s\n", SDL_GetError());
            return false;
        }

        SDL_AudioSpec requested{};
        requested.freq = kAudioSampleRate;
        requested.format = AUDIO_S16SYS;
        requested.channels = kAudioChannels;
        requested.samples = 2048;
        requested.callback = nullptr;
        SDL_AudioSpec obtained{};
        audioDevice = SDL_OpenAudioDevice(nullptr, 0, &requested, &obtained, 0);
        if(audioDevice == 0)
        {
            std::fprintf(stderr, "Park player: cannot open SDL audio device: %s\n", SDL_GetError());
            audioSubsystem.Reset();
            return false;
        }
        return true;
    }

    void CloseMedia()
    {
        if(audioDevice != 0)
        {
            SDL_ClearQueuedAudio(audioDevice);
            SDL_CloseAudioDevice(audioDevice);
            audioDevice = 0;
        }
        audioSubsystem.Reset();
        swr_free(&resampler);
        av_channel_layout_uninit(&resamplerInputLayout);
        resamplerInputFormat = AV_SAMPLE_FMT_NONE;
        resamplerInputRate = 0;
        sws_freeContext(scaler);
        scaler = nullptr;
        avcodec_free_context(&audioCodec);
        avcodec_free_context(&videoCodec);
        avformat_close_input(&format);
        videoStream = -1;
        audioStream = -1;
        surface.reset();
        {
            std::lock_guard<std::mutex> lock(frameMutex);
            pendingRgba.clear();
            pendingWidth = 0;
            pendingHeight = 0;
            pendingSequence = 0;
            displayedSequence = 0;
        }
        loaded.store(false, std::memory_order_release);
    }

    bool ConfigureResampler(const AVFrame& frame)
    {
        AVChannelLayout inputLayout{};
        int result = 0;
        if(av_channel_layout_check(&frame.ch_layout))
            result = av_channel_layout_copy(&inputLayout, &frame.ch_layout);
        else
            av_channel_layout_default(&inputLayout, std::max(frame.ch_layout.nb_channels, 1));
        if(result < 0 || !av_channel_layout_check(&inputLayout))
        {
            av_channel_layout_uninit(&inputLayout);
            return false;
        }

        const auto inputFormat = static_cast<AVSampleFormat>(frame.format);
        const int inputRate = frame.sample_rate > 0 ? frame.sample_rate : audioCodec->sample_rate;
        const bool unchanged = resampler && resamplerInputRate == inputRate &&
            resamplerInputFormat == inputFormat &&
            av_channel_layout_compare(&resamplerInputLayout, &inputLayout) == 0;
        if(unchanged)
        {
            av_channel_layout_uninit(&inputLayout);
            return true;
        }

        swr_free(&resampler);
        av_channel_layout_uninit(&resamplerInputLayout);
        AVChannelLayout outputLayout = AV_CHANNEL_LAYOUT_STEREO;
        result = swr_alloc_set_opts2(&resampler, &outputLayout, AV_SAMPLE_FMT_S16,
            kAudioSampleRate, &inputLayout, inputFormat, inputRate, 0, nullptr);
        if(result >= 0)
            result = swr_init(resampler);
        if(result < 0)
        {
            ReportAvError("cannot initialize audio conversion", result);
            swr_free(&resampler);
            av_channel_layout_uninit(&inputLayout);
            return false;
        }
        result = av_channel_layout_copy(&resamplerInputLayout, &inputLayout);
        av_channel_layout_uninit(&inputLayout);
        if(result < 0)
        {
            swr_free(&resampler);
            return false;
        }
        resamplerInputFormat = inputFormat;
        resamplerInputRate = inputRate;
        return true;
    }

    void DecodeAudioFrame(const AVFrame& frame)
    {
        if(audioDevice == 0 || frame.nb_samples <= 0 || !ConfigureResampler(frame))
            return;
        const std::int64_t delay = swr_get_delay(resampler, resamplerInputRate);
        const std::int64_t capacity64 = av_rescale_rnd(delay + frame.nb_samples,
            kAudioSampleRate, resamplerInputRate, AV_ROUND_UP);
        if(capacity64 <= 0 || capacity64 > std::numeric_limits<int>::max())
            return;
        const int capacity = static_cast<int>(capacity64);
        std::vector<std::uint8_t> output(
            static_cast<std::size_t>(capacity) * kAudioChannels * sizeof(std::int16_t));
        std::uint8_t* planes[] = {output.data()};
        const int converted = swr_convert(resampler, planes, capacity,
            const_cast<const std::uint8_t**>(frame.extended_data), frame.nb_samples);
        if(converted <= 0)
            return;
        output.resize(static_cast<std::size_t>(converted) * kAudioChannels * sizeof(std::int16_t));

        std::unique_lock<std::mutex> lock(waitMutex);
        while(!stopRequested.load(std::memory_order_relaxed) &&
            SDL_GetQueuedAudioSize(audioDevice) > kMaximumQueuedAudioBytes)
            waitCondition.wait_for(lock, std::chrono::milliseconds(10));
        if(!stopRequested.load(std::memory_order_relaxed) &&
            SDL_QueueAudio(audioDevice, output.data(), static_cast<Uint32>(output.size())) != 0)
            std::fprintf(stderr, "Park player: cannot queue audio: %s\n", SDL_GetError());
    }

    void PublishVideoFrame(const AVFrame& frame)
    {
        if(frame.width <= 0 || frame.height <= 0)
            return;
        const std::uint64_t byteCount = static_cast<std::uint64_t>(frame.width) * frame.height * 4u;
        if(byteCount > std::numeric_limits<std::size_t>::max())
            return;
        std::vector<std::uint8_t> rgba(static_cast<std::size_t>(byteCount));
        scaler = sws_getCachedContext(scaler, frame.width, frame.height,
            static_cast<AVPixelFormat>(frame.format), frame.width, frame.height,
            AV_PIX_FMT_RGBA, SWS_BILINEAR, nullptr, nullptr, nullptr);
        if(!scaler)
            return;
        std::uint8_t* destinationPlanes[] = {rgba.data()};
        int destinationLines[] = {frame.width * 4};
        if(sws_scale(scaler, frame.data, frame.linesize, 0, frame.height,
            destinationPlanes, destinationLines) != frame.height)
            return;

        std::lock_guard<std::mutex> lock(frameMutex);
        pendingRgba = std::move(rgba);
        pendingWidth = frame.width;
        pendingHeight = frame.height;
        ++pendingSequence;
    }

    void ReceiveFrames(AVCodecContext* decoder, AVFrame* frame, bool video,
        AVStream* stream, Clock::time_point playbackStart, double& firstVideoTimestamp,
        double& fallbackVideoTimestamp)
    {
        for(;;)
        {
            const int result = avcodec_receive_frame(decoder, frame);
            if(result == AVERROR(EAGAIN) || result == AVERROR_EOF)
                return;
            if(result < 0)
            {
                ReportAvError("cannot decode frame", result);
                return;
            }

            if(video)
            {
                double timestamp = fallbackVideoTimestamp;
                if(frame->best_effort_timestamp != AV_NOPTS_VALUE)
                    timestamp = frame->best_effort_timestamp * av_q2d(stream->time_base);
                if(!std::isfinite(firstVideoTimestamp))
                    firstVideoTimestamp = timestamp;
                const double relativeSeconds = std::max(0.0, timestamp - firstVideoTimestamp);
                const auto presentationTime = playbackStart +
                    std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(relativeSeconds));
                {
                    std::unique_lock<std::mutex> lock(waitMutex);
                    waitCondition.wait_until(lock, presentationTime, [&] {
                        return stopRequested.load(std::memory_order_relaxed);
                    });
                }
                if(stopRequested.load(std::memory_order_relaxed))
                {
                    av_frame_unref(frame);
                    return;
                }
                PublishVideoFrame(*frame);

                AVRational rate = av_guess_frame_rate(format, stream, frame);
                const double duration = rate.num > 0 && rate.den > 0 ? av_q2d(av_inv_q(rate)) : 1.0 / 30.0;
                fallbackVideoTimestamp = timestamp + std::clamp(duration, 1.0 / 240.0, 1.0);
            }
            else
            {
                DecodeAudioFrame(*frame);
            }
            av_frame_unref(frame);
        }
    }

    void DecodeLoop()
    {
        AVPacket* packet = av_packet_alloc();
        AVFrame* frame = av_frame_alloc();
        if(!packet || !frame)
        {
            av_packet_free(&packet);
            av_frame_free(&frame);
            playing.store(false, std::memory_order_release);
            return;
        }

        const Clock::time_point playbackStart = Clock::now();
        double firstVideoTimestamp = std::numeric_limits<double>::quiet_NaN();
        double fallbackVideoTimestamp = 0.0;
        while(!stopRequested.load(std::memory_order_relaxed))
        {
            SetInputDeadline();
            const int readResult = av_read_frame(format, packet);
            ClearInputDeadline();
            if(readResult < 0)
            {
                if(readResult != AVERROR_EOF && !stopRequested.load(std::memory_order_relaxed))
                    ReportAvError("cannot read media", readResult);
                break;
            }

            AVCodecContext* decoder = nullptr;
            bool video = false;
            if(packet->stream_index == videoStream)
            {
                decoder = videoCodec;
                video = true;
            }
            else if(packet->stream_index == audioStream)
            {
                decoder = audioCodec;
            }
            if(decoder)
            {
                const int sendResult = avcodec_send_packet(decoder, packet);
                if(sendResult >= 0 || sendResult == AVERROR(EAGAIN))
                    ReceiveFrames(decoder, frame, video, format->streams[packet->stream_index],
                        playbackStart, firstVideoTimestamp, fallbackVideoTimestamp);
                else if(sendResult != AVERROR_EOF)
                    ReportAvError("cannot submit media packet", sendResult);
            }
            av_packet_unref(packet);
        }

        if(!stopRequested.load(std::memory_order_relaxed))
        {
            avcodec_send_packet(videoCodec, nullptr);
            ReceiveFrames(videoCodec, frame, true, format->streams[videoStream],
                playbackStart, firstVideoTimestamp, fallbackVideoTimestamp);
            if(audioCodec)
            {
                avcodec_send_packet(audioCodec, nullptr);
                ReceiveFrames(audioCodec, frame, false, format->streams[audioStream],
                    playbackStart, firstVideoTimestamp, fallbackVideoTimestamp);
            }
        }

        av_packet_free(&packet);
        av_frame_free(&frame);
        playing.store(false, std::memory_order_release);
    }
};

CParkPlayer ParkDXPlay;

namespace
{
void PresentParkPlayer()
{
    ParkDXPlay.Present();
}
}

CParkPlayer::CParkPlayer() : impl_(std::make_unique<Impl>())
{
}

CParkPlayer::~CParkPlayer()
{
    Priston::Render::SetFrameOverlayCallback(nullptr);
    StopPlayer();
}

void CParkPlayer::InitPlayer()
{
    static std::once_flag networkInitialization;
    std::call_once(networkInitialization, [] { avformat_network_init(); });
    Priston::Render::SetFrameOverlayCallback(&PresentParkPlayer);
}

BOOL CParkPlayer::LoadPlayerFile(HWND, char* fileName)
{
    if(!fileName || !fileName[0])
        return FALSE;
    StopPlayer();
    InitPlayer();

    impl_->stopRequested.store(false, std::memory_order_release);
    impl_->format = avformat_alloc_context();
    if(!impl_->format)
        return FALSE;
    impl_->format->interrupt_callback.callback = &Impl::InterruptIo;
    impl_->format->interrupt_callback.opaque = impl_.get();

    const std::string source = ResolveMediaPath(fileName);
    AVDictionary* options = nullptr;
    av_dict_set(&options, "rw_timeout", "15000000", 0);
    impl_->SetInputDeadline();
    int result = avformat_open_input(&impl_->format, source.c_str(), nullptr, &options);
    av_dict_free(&options);
    impl_->ClearInputDeadline();
    if(result < 0)
    {
        ReportAvError("cannot open media", result);
        impl_->CloseMedia();
        return FALSE;
    }

    impl_->SetInputDeadline();
    result = avformat_find_stream_info(impl_->format, nullptr);
    impl_->ClearInputDeadline();
    if(result < 0)
    {
        ReportAvError("cannot read media streams", result);
        impl_->CloseMedia();
        return FALSE;
    }

    impl_->videoStream = av_find_best_stream(impl_->format, AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
    if(impl_->videoStream < 0)
    {
        ReportAvError("media has no playable video stream", impl_->videoStream);
        impl_->CloseMedia();
        return FALSE;
    }
    impl_->videoCodec = Impl::OpenDecoder(impl_->format, impl_->videoStream);
    if(!impl_->videoCodec)
    {
        impl_->CloseMedia();
        return FALSE;
    }

    impl_->audioStream = av_find_best_stream(impl_->format, AVMEDIA_TYPE_AUDIO, -1,
        impl_->videoStream, nullptr, 0);
    if(impl_->audioStream >= 0)
    {
        impl_->audioCodec = Impl::OpenDecoder(impl_->format, impl_->audioStream);
        if(!impl_->audioCodec || !impl_->OpenAudioDevice())
        {
            avcodec_free_context(&impl_->audioCodec);
            impl_->audioStream = -1;
        }
    }

    const int width = std::max(impl_->videoCodec->width, 1);
    const int height = std::max(impl_->videoCodec->height, 1);
    impl_->destination = {0, 0, static_cast<LONG>(width), static_cast<LONG>(height)};
    impl_->loaded.store(true, std::memory_order_release);
    return TRUE;
}

void CParkPlayer::PlaySize(int x, int y, int cx, int cy)
{
    if(cx <= 0 || cy <= 0)
        return;
    impl_->destination.left = static_cast<LONG>(x);
    impl_->destination.top = static_cast<LONG>(y);
    impl_->destination.right = static_cast<LONG>(x + cx);
    impl_->destination.bottom = static_cast<LONG>(y + cy);
}

void CParkPlayer::PlayPlayer()
{
    if(!impl_->loaded.load(std::memory_order_acquire) || impl_->playing.load(std::memory_order_acquire))
        return;
    if(impl_->decodeThread.joinable())
        impl_->decodeThread.join();
    impl_->stopRequested.store(false, std::memory_order_release);
    impl_->playing.store(true, std::memory_order_release);
    if(impl_->audioDevice != 0)
    {
        SDL_ClearQueuedAudio(impl_->audioDevice);
        SDL_PauseAudioDevice(impl_->audioDevice, 0);
    }
    try
    {
        impl_->decodeThread = std::thread([this] { impl_->DecodeLoop(); });
    }
    catch(...)
    {
        impl_->playing.store(false, std::memory_order_release);
    }
}

void CParkPlayer::StopPlayer()
{
    impl_->stopRequested.store(true, std::memory_order_release);
    impl_->waitCondition.notify_all();
    if(impl_->decodeThread.joinable())
        impl_->decodeThread.join();
    impl_->playing.store(false, std::memory_order_release);
    impl_->CloseMedia();
}

void CParkPlayer::Present()
{
    if(!impl_->loaded.load(std::memory_order_acquire))
        return;

    std::vector<std::uint8_t> pixels;
    int width = 0;
    int height = 0;
    {
        std::lock_guard<std::mutex> lock(impl_->frameMutex);
        if(impl_->pendingSequence != impl_->displayedSequence)
        {
            pixels = impl_->pendingRgba;
            width = impl_->pendingWidth;
            height = impl_->pendingHeight;
            impl_->displayedSequence = impl_->pendingSequence;
        }
    }
    if(!pixels.empty())
    {
        if(!impl_->surface || impl_->surface->Width() != width || impl_->surface->Height() != height)
            impl_->surface = std::make_unique<GameSurface>(GameSurface::Kind::Dynamic, width, height);
        DDSURFACEDESC2 description{};
        if(impl_->surface->Lock(nullptr, &description, DDLOCK_WAIT, nullptr) == S_OK)
        {
            const std::size_t rowBytes = static_cast<std::size_t>(width) * 4u;
            auto* destination = static_cast<std::uint8_t*>(description.lpSurface);
            for(int row = 0; row < height; ++row)
                std::memcpy(destination + static_cast<std::ptrdiff_t>(row) * description.lPitch,
                    pixels.data() + static_cast<std::size_t>(row) * rowBytes, rowBytes);
            impl_->surface->Unlock(nullptr);
        }
    }

    if(impl_->surface && lpDDSBack)
        renderDevice.Blt(lpDDSBack, &impl_->destination, impl_->surface.get(), nullptr,
            DDBLT_WAIT, nullptr);
}
