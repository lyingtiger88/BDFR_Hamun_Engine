// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

namespace Hamun::Audio {

struct Vector3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

struct EngineConfig {
    // Zero lets the active output device choose its native format.
    // In no-device mode, zero defaults to 48000 Hz and stereo.
    std::uint32_t sampleRate = 0;
    std::uint32_t channels = 0;
    bool noDevice = false;
};

struct SourceConfig {
    std::string filePath;
    bool streaming = false;
    bool spatialized = true;
    bool looping = false;
    float volume = 1.0f;
    float pitch = 1.0f;
    float minDistance = 1.0f;
    float maxDistance = 100.0f;
    float rolloff = 1.0f;
};

namespace detail {
struct EngineState;
}

class AudioEngine;

class AudioSource final {
public:
    ~AudioSource();

    AudioSource(const AudioSource&) = delete;
    AudioSource& operator=(const AudioSource&) = delete;
    AudioSource(AudioSource&&) noexcept;
    AudioSource& operator=(AudioSource&&) noexcept;

    [[nodiscard]] bool Play();
    [[nodiscard]] bool Stop();
    [[nodiscard]] bool IsPlaying() const noexcept;

    void SetVolume(float volume) noexcept;
    void SetPitch(float pitch) noexcept;
    void SetLooping(bool looping) noexcept;
    void SetSpatializationEnabled(bool enabled) noexcept;
    void SetPosition(Vector3 position) noexcept;
    void SetVelocity(Vector3 velocity) noexcept;

private:
    struct Impl;
    explicit AudioSource(std::unique_ptr<Impl> impl);

    std::unique_ptr<Impl> impl_;

    friend class AudioEngine;
};

class AudioEngine final {
public:
    AudioEngine() = default;
    ~AudioEngine();

    AudioEngine(const AudioEngine&) = delete;
    AudioEngine& operator=(const AudioEngine&) = delete;
    AudioEngine(AudioEngine&&) noexcept;
    AudioEngine& operator=(AudioEngine&&) noexcept;

    [[nodiscard]] bool Initialize(const EngineConfig& config = {});
    void Shutdown() noexcept;

    [[nodiscard]] bool IsInitialized() const noexcept;
    [[nodiscard]] std::uint32_t SampleRate() const noexcept;
    [[nodiscard]] std::string_view LastError() const noexcept;

    [[nodiscard]] std::unique_ptr<AudioSource> CreateSource(
        const SourceConfig& config);

    [[nodiscard]] bool SetMasterVolume(float volume) noexcept;
    void SetListenerTransform(
        Vector3 position,
        Vector3 forward,
        Vector3 up = {0.0f, 1.0f, 0.0f}) noexcept;

private:
    std::shared_ptr<detail::EngineState> state_;
    std::string lastError_;
};

} // namespace Hamun::Audio
