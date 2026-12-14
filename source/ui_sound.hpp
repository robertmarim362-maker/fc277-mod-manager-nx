#pragma once

#include <SDL.h>

#include <cstdint>
#include <utility>
#include <vector>

namespace ui_sound {

class Effects {
public:
    Effects() = default;
    ~Effects();

    Effects(const Effects&) = delete;
    Effects& operator=(const Effects&) = delete;

    bool initialize();
    void shutdown();
    void playMove();
    void playTabSwitch();
    void playConfirm();
    void playBack();
    void playSuccess();
    void playError();
    bool available() const;

private:
    SDL_AudioDeviceID device_ = 0;
    bool audioSubsystemReady_ = false;

    void playNotes(const std::vector<std::pair<double, unsigned int>>& notes,
                   unsigned int durationMs, float volume);
    void playSweep(double startFrequency, double endFrequency,
                   unsigned int durationMs, float volume);
    void playSequence(const std::vector<std::pair<double, unsigned int>>& notes,
                      unsigned int noteDurationMs, float volume);
};

}  // namespace ui_sound
