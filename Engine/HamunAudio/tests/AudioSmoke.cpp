// SPDX-License-Identifier: GPL-3.0-or-later
#include <Hamun/Audio/AudioEngine.hpp>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <vector>

namespace {

void WriteU16(std::ofstream& file, std::uint16_t value)
{
    const char bytes[2] = {
        static_cast<char>(value & 0xFFu),
        static_cast<char>((value >> 8u) & 0xFFu)
    };
    file.write(bytes, sizeof(bytes));
}

void WriteU32(std::ofstream& file, std::uint32_t value)
{
    const char bytes[4] = {
        static_cast<char>(value & 0xFFu),
        static_cast<char>((value >> 8u) & 0xFFu),
        static_cast<char>((value >> 16u) & 0xFFu),
        static_cast<char>((value >> 24u) & 0xFFu)
    };
    file.write(bytes, sizeof(bytes));
}

bool WriteSilentWave(const std::filesystem::path& path)
{
    constexpr std::uint32_t sampleRate = 48000;
    constexpr std::uint16_t channels = 1;
    constexpr std::uint16_t bitsPerSample = 16;
    constexpr std::uint32_t frameCount = 4800;
    constexpr std::uint32_t dataSize =
        frameCount * channels * (bitsPerSample / 8);

    std::ofstream file(path, std::ios::binary);
    if (!file) {
        return false;
    }

    file.write("RIFF", 4);
    WriteU32(file, 36 + dataSize);
    file.write("WAVE", 4);
    file.write("fmt ", 4);
    WriteU32(file, 16);
    WriteU16(file, 1);
    WriteU16(file, channels);
    WriteU32(file, sampleRate);
    WriteU32(file, sampleRate * channels * (bitsPerSample / 8));
    WriteU16(file, channels * (bitsPerSample / 8));
    WriteU16(file, bitsPerSample);
    file.write("data", 4);
    WriteU32(file, dataSize);

    const std::vector<std::int16_t> samples(frameCount, 0);
    file.write(
        reinterpret_cast<const char*>(samples.data()),
        static_cast<std::streamsize>(samples.size() * sizeof(samples[0])));

    return file.good();
}

} // namespace

int main()
{
    using namespace Hamun::Audio;

    const auto wavePath =
        std::filesystem::temp_directory_path() / "hamun_audio_smoke.wav";

    if (!WriteSilentWave(wavePath)) {
        std::cerr << "Could not create temporary WAV test asset.\n";
        return 1;
    }

    AudioEngine engine;
    EngineConfig engineConfig;
    engineConfig.noDevice = true;
    engineConfig.sampleRate = 48000;
    engineConfig.channels = 2;

    if (!engine.Initialize(engineConfig)) {
        std::cerr << "Audio initialization failed: "
                  << engine.LastError() << '\n';
        std::filesystem::remove(wavePath);
        return 2;
    }

    if (engine.SampleRate() != 48000) {
        std::cerr << "Unexpected audio sample rate.\n";
        std::filesystem::remove(wavePath);
        return 3;
    }

    if (!engine.SetMasterVolume(0.8f)) {
        std::cerr << "Could not set master volume.\n";
        std::filesystem::remove(wavePath);
        return 4;
    }

    engine.SetListenerTransform(
        {0.0f, 0.0f, 0.0f},
        {0.0f, 0.0f, -1.0f});

    SourceConfig sourceConfig;
    sourceConfig.filePath = wavePath.string();
    sourceConfig.spatialized = true;
    sourceConfig.looping = true;

    auto source = engine.CreateSource(sourceConfig);
    if (!source) {
        std::cerr << "Audio source creation failed: "
                  << engine.LastError() << '\n';
        std::filesystem::remove(wavePath);
        return 5;
    }

    source->SetPosition({1.0f, 0.0f, -2.0f});
    source->SetVelocity({0.0f, 0.0f, 0.0f});
    source->SetVolume(0.5f);
    source->SetPitch(1.0f);

    if (!source->Play() || !source->IsPlaying()) {
        std::cerr << "Audio source playback start failed.\n";
        std::filesystem::remove(wavePath);
        return 6;
    }

    if (!source->Stop()) {
        std::cerr << "Audio source stop failed.\n";
        std::filesystem::remove(wavePath);
        return 7;
    }

    source.reset();
    engine.Shutdown();
    std::filesystem::remove(wavePath);

    if (engine.IsInitialized()) {
        std::cerr << "Audio engine did not shut down.\n";
        return 8;
    }

    std::cout << "HamunAudio smoke test passed.\n";
    return 0;
}
