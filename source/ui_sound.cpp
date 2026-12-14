#include "ui_sound.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace ui_sound {
namespace {

constexpr int kSampleRate = 44100;
constexpr double kTau = 6.28318530717958647692;

std::vector<std::int16_t> synthesize(
    const std::vector<std::pair<double, unsigned int>>& notes,
    unsigned int durationMs, float volume) {
    const std::size_t sampleCount =
        static_cast<std::size_t>(kSampleRate) * durationMs / 1000;
    std::vector<std::int16_t> samples(sampleCount, 0);
    const std::size_t attack = std::max<std::size_t>(1, sampleCount / 20);
    const std::size_t release = std::max<std::size_t>(1, sampleCount / 5);

    for (std::size_t index = 0; index < sampleCount; ++index) {
        float envelope = 1.0f;
        if (index < attack) {
            envelope = static_cast<float>(index) / static_cast<float>(attack);
        } else if (sampleCount - index < release) {
            envelope = static_cast<float>(sampleCount - index) /
                       static_cast<float>(release);
        }

        double sample = 0.0;
        for (const auto& note : notes) {
            const double frequency = note.first;
            const std::size_t noteStart =
                static_cast<std::size_t>(kSampleRate) * note.second / 1000;
            if (index >= noteStart) {
                sample += std::sin(kTau * frequency *
                                   static_cast<double>(index - noteStart) /
                                   static_cast<double>(kSampleRate));
            }
        }
        sample /= static_cast<double>(std::max<std::size_t>(1, notes.size()));
        sample *= static_cast<double>(volume * envelope * 32767.0f);
        samples[index] = static_cast<std::int16_t>(
            std::max(-32767.0, std::min(32767.0, sample)));
    }
    return samples;
}

}  // namespace

Effects::~Effects() {
    shutdown();
}

bool Effects::initialize() {
    if (device_ != 0) {
        return true;
    }
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
        return false;
    }
    audioSubsystemReady_ = true;

    SDL_AudioSpec desired{};
    desired.freq = kSampleRate;
    desired.format = AUDIO_S16SYS;
    desired.channels = 1;
    desired.samples = 1024;
    desired.callback = nullptr;
    device_ = SDL_OpenAudioDevice(nullptr, 0, &desired, nullptr, 0);
    if (device_ == 0) {
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        audioSubsystemReady_ = false;
        return false;
    }
    SDL_PauseAudioDevice(device_, 0);
    return true;
}

void Effects::shutdown() {
    if (device_ != 0) {
        SDL_ClearQueuedAudio(device_);
        SDL_CloseAudioDevice(device_);
        device_ = 0;
    }
    if (audioSubsystemReady_) {
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        audioSubsystemReady_ = false;
    }
}

bool Effects::available() const {
    return device_ != 0;
}

void Effects::playNotes(
    const std::vector<std::pair<double, unsigned int>>& notes,
    unsigned int durationMs, float volume) {
    if (device_ == 0) {
        return;
    }
    const std::vector<std::int16_t> samples =
        synthesize(notes, durationMs, volume);
    SDL_ClearQueuedAudio(device_);
    SDL_QueueAudio(device_, samples.data(),
                   static_cast<Uint32>(samples.size() * sizeof(samples[0])));
}

void Effects::playSequence(
    const std::vector<std::pair<double, unsigned int>>& notes,
    unsigned int noteDurationMs, float volume) {
    if (device_ == 0) {
        return;
    }
    std::vector<std::int16_t> samples;
    for (const auto& note : notes) {
        std::vector<std::int16_t> segment =
            synthesize({{note.first, 0}}, noteDurationMs, volume);
        samples.insert(samples.end(), segment.begin(), segment.end());
    }
    SDL_ClearQueuedAudio(device_);
    SDL_QueueAudio(device_, samples.data(),
                   static_cast<Uint32>(samples.size() * sizeof(samples[0])));
}

void Effects::playSweep(double startFrequency, double endFrequency,
                        unsigned int durationMs, float volume) {
    if (device_ == 0) {
        return;
    }
    const std::size_t sampleCount =
        static_cast<std::size_t>(kSampleRate) * durationMs / 1000;
    std::vector<std::int16_t> samples(sampleCount);
    double phase = 0.0;
    for (std::size_t index = 0; index < sampleCount; ++index) {
        const double progress = sampleCount <= 1
            ? 1.0
            : static_cast<double>(index) / static_cast<double>(sampleCount - 1);
        const double frequency =
            startFrequency + (endFrequency - startFrequency) * progress;
        const double envelope = std::min(
            1.0, std::min(static_cast<double>(index) / 500.0,
                          static_cast<double>(sampleCount - index) / 2200.0));
        samples[index] = static_cast<std::int16_t>(
            std::sin(phase) * envelope * volume * 32767.0);
        phase += kTau * frequency / static_cast<double>(kSampleRate);
    }
    SDL_ClearQueuedAudio(device_);
    SDL_QueueAudio(device_, samples.data(),
                   static_cast<Uint32>(samples.size() * sizeof(samples[0])));
}

void Effects::playMove() {
    playNotes({{940.0, 0}}, 30, 0.12f);
}

void Effects::playTabSwitch() {
    playSweep(480.0, 740.0, 55, 0.16f);
}

void Effects::playConfirm() {
    playSequence({{580.0, 0}, {880.0, 0}}, 42, 0.19f);
}

void Effects::playBack() {
    playSequence({{520.0, 0}, {360.0, 0}}, 48, 0.15f);
}

void Effects::playSuccess() {
    playNotes({{523.25, 0}, {659.25, 0}, {783.99, 0}}, 150, 0.20f);
}

void Effects::playError() {
    playSequence({{220.0, 0}, {185.0, 0}}, 65, 0.15f);
}

}  // namespace ui_sound
