#pragma once

#include <cstdint>
#include <string>
#include "sprites.hpp"

namespace df {

enum class DisplayMode : uint8_t {
    Windowed   = 0,
    Borderless = 1,
    Fullscreen = 2
};

struct GameSettings {
    float volume = 0.8f; // 0.0 .. 1.0
    bool muted = false;
    DisplayMode displayMode = DisplayMode::Windowed;

    bool load(const std::string& path = "settings.dat");
    bool save(const std::string& path = "settings.dat") const;
};

void applyAudioSettings(const GameSettings& settings, SoundBank& sounds);
void applyDisplayMode(DisplayMode mode);
void updateDisplayFocus(DisplayMode mode);

}
