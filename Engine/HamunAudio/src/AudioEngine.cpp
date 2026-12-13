// SPDX-License-Identifier: GPL-3.0-or-later
#include <Hamun/Audio/AudioEngine.hpp>

#include <algorithm>
#include <memory>
#include <utility>

#include <miniaudio.h>

namespace Hamun::Audio::detail {

struct EngineState {
    ma_engine engine{};
    bool initialized = false;

    ~EngineState()
    {
        if (initialized) {
            ma_engine_uninit(&engine);
            initialized = false;
        }
    }
};

} // namespace Hamun::Audio::detail

namespace Hamun::Audio {

struct AudioSource::Impl {
    std::shared_ptr<detail::EngineState> state;
    ma_sound sound{};
    bool initialized = false;

    ~Impl()
    {
        if (initialized) {
            ma_sound_uninit(&sound);
            initialized = false;
        }
    }
};

AudioSource::AudioSource(std::unique_ptr<Impl> impl)
    : impl_(std::move(impl))
{
}

AudioSource::~AudioSource() = default;
AudioSource::AudioSource(AudioSource&&) noexcept = default;
AudioSource& AudioSource::operator=(AudioSource&&) noexcept = default;

bool AudioSource::Play()
{
    return impl_ && impl_->initialized &&
           ma_sound_start(&impl_->sound) == MA_SUCCESS;
}

bool AudioSource::Stop()
{
    return impl_ && impl_->initialized &&
           ma_sound_stop(&impl_->sound) == MA_SUCCESS;
}

bool AudioSource::IsPlaying() const noexcept
{
    return impl_ && impl_->initialized &&
           ma_sound_is_playing(&impl_->sound) == MA_TRUE;
}

void AudioSource::SetVolume(float volume) noexcept
{
    if (impl_ && impl_->initialized) {
        ma_sound_set_volume(&impl_->sound, std::max(0.0f, volume));
    }
}

void AudioSource::SetPitch(float pitch) noexcept
{
    if (impl_ && impl_->initialized && pitch > 0.0f) {
        ma_sound_set_pitch(&impl_->sound, pitch);
    }
}

void AudioSource::SetLooping(bool looping) noexcept
{
    if (impl_ && impl_->initialized) {
        ma_sound_set_looping(&impl_->sound, looping ? MA_TRUE : MA_FALSE);
    }
}

void AudioSource::SetSpatializationEnabled(bool enabled) noexcept
{
    if (impl_ && impl_->initialized) {
        ma_sound_set_spatialization_enabled(
            &impl_->sound,
            enabled ? MA_TRUE : MA_FALSE);
    }
}

void AudioSource::SetPosition(Vector3 position) noexcept
{
    if (impl_ && impl_->initialized) {
        ma_sound_set_position(
            &impl_->sound, position.x, position.y, position.z);
    }
}

void AudioSource::SetVelocity(Vector3 velocity) noexcept
{
    if (impl_ && impl_->initialized) {
        ma_sound_set_velocity(
            &impl_->sound, velocity.x, velocity.y, velocity.z);
    }
}

AudioEngine::~AudioEngine()
{
    Shutdown();
}

AudioEngine::AudioEngine(AudioEngine&&) noexcept = default;
AudioEngine& AudioEngine::operator=(AudioEngine&&) noexcept = default;

bool AudioEngine::Initialize(const EngineConfig& config)
{
    Shutdown();

    auto state = std::make_shared<detail::EngineState>();
    ma_engine_config nativeConfig = ma_engine_config_init();

    nativeConfig.noDevice = config.noDevice ? MA_TRUE : MA_FALSE;

    if (config.sampleRate != 0) {
        nativeConfig.sampleRate = config.sampleRate;
    }
    if (config.channels != 0) {
        nativeConfig.channels = config.channels;
    }

    if (config.noDevice) {
        if (nativeConfig.sampleRate == 0) {
            nativeConfig.sampleRate = 48000;
        }
        if (nativeConfig.channels == 0) {
            nativeConfig.channels = 2;
        }
    }

    const ma_result result = ma_engine_init(&nativeConfig, &state->engine);
    if (result != MA_SUCCESS) {
        lastError_ = ma_result_description(result);
        return false;
    }

    state->initialized = true;
    state_ = std::move(state);
    lastError_.clear();
    return true;
}

void AudioEngine::Shutdown() noexcept
{
    // AudioSource instances retain shared ownership of the engine state.
    // The device is released after the last source is destroyed.
    state_.reset();
}

bool AudioEngine::IsInitialized() const noexcept
{
    return state_ && state_->initialized;
}

std::uint32_t AudioEngine::SampleRate() const noexcept
{
    return IsInitialized() ? ma_engine_get_sample_rate(&state_->engine) : 0;
}

std::string_view AudioEngine::LastError() const noexcept
{
    return lastError_;
}

std::unique_ptr<AudioSource> AudioEngine::CreateSource(
    const SourceConfig& config)
{
    if (!IsInitialized()) {
        lastError_ = "Audio engine is not initialized.";
        return {};
    }

    if (config.filePath.empty()) {
        lastError_ = "Audio source file path is empty.";
        return {};
    }

    auto source = std::make_unique<AudioSource::Impl>();
    source->state = state_;

    ma_uint32 flags = config.streaming
        ? MA_SOUND_FLAG_STREAM
        : MA_SOUND_FLAG_DECODE;

    if (!config.spatialized) {
        flags |= MA_SOUND_FLAG_NO_SPATIALIZATION;
    }

    const ma_result result = ma_sound_init_from_file(
        &state_->engine,
        config.filePath.c_str(),
        flags,
        nullptr,
        nullptr,
        &source->sound);

    if (result != MA_SUCCESS) {
        lastError_ = ma_result_description(result);
        return {};
    }

    source->initialized = true;

    ma_sound_set_looping(
        &source->sound, config.looping ? MA_TRUE : MA_FALSE);
    ma_sound_set_volume(&source->sound, std::max(0.0f, config.volume));

    if (config.pitch > 0.0f) {
        ma_sound_set_pitch(&source->sound, config.pitch);
    }

    const float minDistance = std::max(0.001f, config.minDistance);
    const float maxDistance = std::max(minDistance, config.maxDistance);
    ma_sound_set_min_distance(&source->sound, minDistance);
    ma_sound_set_max_distance(&source->sound, maxDistance);
    ma_sound_set_rolloff(
        &source->sound, std::max(0.0f, config.rolloff));

    lastError_.clear();
    return std::unique_ptr<AudioSource>(
        new AudioSource(std::move(source)));
}

bool AudioEngine::SetMasterVolume(float volume) noexcept
{
    if (!IsInitialized()) {
        return false;
    }

    return ma_engine_set_volume(
        &state_->engine, std::max(0.0f, volume)) == MA_SUCCESS;
}

void AudioEngine::SetListenerTransform(
    Vector3 position,
    Vector3 forward,
    Vector3 up) noexcept
{
    if (!IsInitialized()) {
        return;
    }

    ma_engine_listener_set_position(
        &state_->engine, 0, position.x, position.y, position.z);
    ma_engine_listener_set_direction(
        &state_->engine, 0, forward.x, forward.y, forward.z);
    ma_engine_listener_set_world_up(
        &state_->engine, 0, up.x, up.y, up.z);
}

} // namespace Hamun::Audio
