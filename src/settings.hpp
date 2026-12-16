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

enum class TextScale : uint8_t {
    Normal = 0, // 100%
    Large  = 1, // 115%
    XLarge = 2  // 130%
};

float textScaleFactor(TextScale ts);

struct GameSettings {
    float volume = 0.8f; // 0.0 .. 1.0
    bool muted = false;
    DisplayMode displayMode = DisplayMode::Windowed;
    TextScale textScale = TextScale::Normal;

    bool load(const std::string& path = "");
    bool save(const std::string& path = "") const;
};

void applyAudioSettings(const GameSettings& settings, SoundBank& sounds);
void applyDisplayMode(DisplayMode mode);
void updateDisplayFocus(DisplayMode mode);

}
