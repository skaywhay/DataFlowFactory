#include "settings.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <raylib.h>
#include "win_console.hpp"

namespace df {

namespace {

constexpr int DEFAULT_WIN_W = 1440;
constexpr int DEFAULT_WIN_H = 900;

std::filesystem::path resolveSettingsPath(const std::string& path) {
    if (!path.empty()) return std::filesystem::path(path);
    auto dir = getAppDirectory();
    return dir.empty() ? std::filesystem::path(L"settings.dat") : (dir / L"settings.dat");
}

void centerWindowOnCurrentMonitor(int w, int h) {
    int m = GetCurrentMonitor();
    int mw = GetMonitorWidth(m);
    int mh = GetMonitorHeight(m);
    Vector2 mpos = GetMonitorPosition(m);
    int targetW = std::min(w, std::max(1100, mw - 40));
    int targetH = std::min(h, std::max(700, mh - 80));
    SetWindowSize(targetW, targetH);
    int px = static_cast<int>(mpos.x) + std::max(0, (mw - targetW) / 2);
    int py = static_cast<int>(mpos.y) + std::max(0, (mh - targetH) / 2);
    SetWindowPosition(px, py);
}

}

float textScaleFactor(TextScale ts) {
    switch (ts) {
        case TextScale::Large:  return 1.15f;
        case TextScale::XLarge: return 1.30f;
        default:                return 1.0f;
    }
}

bool GameSettings::load(const std::string& path) {
    std::ifstream in(resolveSettingsPath(path));
    if (!in) return false;

    std::string header;
    if (!std::getline(in, header) || header != "DATAFLOW_SETTINGS_V1") {
        return false;
    }

    float vol = 0.8f;
    int muteInt = 0;
    int modeInt = 0;
    if (!(in >> vol >> muteInt >> modeInt) || !std::isfinite(vol)) return false;

    volume = std::clamp(vol, 0.0f, 1.0f);
    muted = (muteInt != 0);
    displayMode = static_cast<DisplayMode>(std::clamp(modeInt, 0, 2));

    int scaleInt = 0;
    if (in >> scaleInt) {
        textScale = static_cast<TextScale>(std::clamp(scaleInt, 0, 2));
    } else {
        textScale = TextScale::Normal;
    }
    return true;
}

bool GameSettings::save(const std::string& path) const {
    std::ofstream out(resolveSettingsPath(path), std::ios::trunc);
    if (!out) return false;

    out << "DATAFLOW_SETTINGS_V1\n";
    out << volume << " " << (muted ? 1 : 0) << " "
        << static_cast<int>(displayMode) << " "
        << static_cast<int>(textScale) << "\n";
    return out.good();
}

void applyAudioSettings(const GameSettings& settings, SoundBank& sounds) {
    sounds.muted = settings.muted;
    if (IsAudioDeviceReady()) {
        SetMasterVolume(settings.muted ? 0.0f : std::clamp(settings.volume, 0.0f, 1.0f));
    }
}

void applyDisplayMode(DisplayMode mode) {
    bool isFs = IsWindowFullscreen();

    if (mode == DisplayMode::Windowed) {
        if (isFs) ToggleFullscreen();
        ClearWindowState(FLAG_WINDOW_UNDECORATED | FLAG_WINDOW_TOPMOST);
        SetWindowState(FLAG_WINDOW_RESIZABLE);
        centerWindowOnCurrentMonitor(DEFAULT_WIN_W, DEFAULT_WIN_H);
        return;
    }

    int m = GetCurrentMonitor();
    int mw = GetMonitorWidth(m);
    int mh = GetMonitorHeight(m);
    Vector2 mpos = GetMonitorPosition(m);

    if (mode == DisplayMode::Borderless) {
        // Не используем ToggleBorderlessWindowed, т.к. raylib 5.5 принудительно включает в нём TOPMOST
        if (isFs) ToggleFullscreen();
        ClearWindowState(FLAG_WINDOW_TOPMOST | FLAG_WINDOW_RESIZABLE);
        SetWindowState(FLAG_WINDOW_UNDECORATED);
        if (mw > 0 && mh > 0) {
            SetWindowSize(mw, mh);
            SetWindowPosition(static_cast<int>(mpos.x), static_cast<int>(mpos.y));
        }
        return;
    }

    // Полный экран: снимаем рамку и выставляем нативное разрешение монитора
    ClearWindowState(FLAG_WINDOW_UNDECORATED | FLAG_WINDOW_TOPMOST);
    if (!isFs) {
        if (mw > 0 && mh > 0) {
            SetWindowSize(mw, mh);
        }
        ToggleFullscreen();
    }
}

void updateDisplayFocus(DisplayMode mode) {
    // Raylib отключает GLFW_AUTO_ICONIFY, поэтому сворачиваем fullscreen вручную при потере фокуса (Alt+Tab)
    static bool prevFocused = true;
    bool focused = IsWindowFocused();
    if (mode == DisplayMode::Fullscreen && IsWindowFullscreen() && prevFocused && !focused) {
        MinimizeWindow();
    }
    prevFocused = focused;
}

}
