#pragma once

#include <array>
#include <raylib.h>
#include "types.hpp"

namespace df {

class SpriteBank {
public:
    static constexpr int ANIM_FRAMES = 4;

    std::array<Texture2D, 4> floorTiles{};
    std::array<Texture2D, 2> wallTiles{};
    std::array<Texture2D, ANIM_FRAMES> ispNode{};
    std::array<Texture2D, ANIM_FRAMES> archiveNode{};

    std::array<Texture2D, ANIM_FRAMES> cableStraight{};
    std::array<Texture2D, ANIM_FRAMES> cableLeft{};
    std::array<Texture2D, ANIM_FRAMES> cableRight{};

    std::array<Texture2D, ANIM_FRAMES> fiberStraight{};
    std::array<Texture2D, ANIM_FRAMES> fiberLeft{};
    std::array<Texture2D, ANIM_FRAMES> fiberRight{};

    std::array<std::array<Texture2D, ANIM_FRAMES>, static_cast<size_t>(BuildingType::Count)> building{};
    std::array<Texture2D, static_cast<size_t>(PacketType::Count)> packet{};

    Texture2D portraitPalych{};
    Texture2D portraitRoy{};

    void init();
    void unload();

private:
    Texture2D finalizePixelTexture(Image img);
};

class SoundBank {
public:
    Sound sfxPlace{};
    Sound sfxRemove{};
    Sound sfxBlock{};
    Sound sfxAlert{};
    Sound sfxVictory{};
    bool initialized = false;
    bool muted = false;
    double lastPlaceTime = -10.0;
    double lastRemoveTime = -10.0;
    double lastBlockPlayTime = -10.0;
    uint32_t pitchStep = 1;

    void init();
    void unload();

    void playPlace();
    void playRemove();
    void playBlock();
    void playAlert();
    void playVictory();
};

}
