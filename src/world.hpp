#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>
#include "types.hpp"

namespace df {

struct BeltSlot {
    PacketType item = PacketType::None;
    float progress = 0.0f;
    Dir fromDir = Dir::South;
};

struct Tile {
    TileGround ground = TileGround::Floor;
    uint8_t floorVariant = 0;

    BuildingType type = BuildingType::None;
    Dir dir = Dir::East;
    bool locked = false;

    BeltSlot slotIn{};
    BeltSlot slotOut{};

    BeltSlot bridgeH{};
    BeltSlot bridgeV{};

    // Входы свитча относительно dir: 0 — слева, 1 — сзади, 2 — справа
    std::array<PacketType, 3> mergerIn{PacketType::None, PacketType::None, PacketType::None};
    uint8_t roundRobin = 0;

    std::array<int, static_cast<size_t>(PacketType::Count)> inBuf{};
    PacketType processingItem = PacketType::None;
    PacketType outputItem = PacketType::None;
    float craftProgress = 0.0f;
    float stalledTimer = 0.0f;
    uint32_t spawnCounter = 0;

    float temperature = 24.0f;
    float thermalEff = 1.0f;
    bool cooledThisTick = false;
    bool activeThisTick = false;
    float activeHoldTimer = 0.0f;

    void clearBuilding() {
        type = BuildingType::None;
        dir = Dir::East;
        locked = false;
        slotIn = {};
        slotOut = {};
        bridgeH = {};
        bridgeV = {};
        mergerIn = {PacketType::None, PacketType::None, PacketType::None};
        roundRobin = 0;
        inBuf.fill(0);
        processingItem = PacketType::None;
        outputItem = PacketType::None;
        craftProgress = 0.0f;
        stalledTimer = 0.0f;
        spawnCounter = 0;
        temperature = 24.0f;
        thermalEff = 1.0f;
        cooledThisTick = false;
        activeThisTick = false;
        activeHoldTimer = 0.0f;
    }
};

struct FloatingText {
    float x = 0.0f;
    float y = 0.0f;
    float vy = -20.0f;
    float life = 1.0f;
    float maxLife = 1.0f;
    std::string text;
    Color color = WHITE;
};

struct SimEvents {
    bool ddosBlocked = false;
    bool alertTriggered = false;
    bool anyOverheat = false;
    bool anyPowerShortage = false;
    bool anyOutputStalled = false;
};

struct WorldModifiers {
    float ingressRateMult = 1.0f;
    float machineSpeedMult = 1.0f;
    float firewallSpeedMult = 1.0f;
    float powerGenMult = 1.0f;
    int coolerRadius = 2;
    float ambientTemp = 24.0f;
};

class World {
public:
    int width = 28;
    int height = 18;
    std::vector<Tile> tiles;

    std::array<bool, static_cast<size_t>(BuildingType::Count)> allowed{};

    int money = 300;
    int spent = 0;
    int researchPoints = 0;
    std::array<int, static_cast<size_t>(PacketType::Count)> delivered{};
    int totalDelivered = 0;
    int ddosBlocked = 0;
    int ddosPenalties = 0;
    int ddosEvery = 0; // 0 — без DDoS, N — каждый N-й пакет с ISP

    int powerGenKw = 0;
    int powerDemandKw = 0;
    float powerRatio = 1.0f;

    float simTime = 0.0f;

    std::vector<FloatingText> popups;
    SimEvents events{};
    WorldModifiers modifiers{};

    World();
    void resetEmpty(int w, int h);
    void allowAllBuildings();

    bool inBounds(int x, int y) const {
        return x >= 0 && y >= 0 && x < width && y < height;
    }

    Tile& at(int x, int y) { return tiles[static_cast<size_t>(y * width + x)]; }
    const Tile& at(int x, int y) const { return tiles[static_cast<size_t>(y * width + x)]; }

    bool isBuildingAllowed(BuildingType bt) const;
    bool canPlace(int x, int y, BuildingType bt, std::string* reasonOut = nullptr) const;
    bool placeBuilding(int x, int y, BuildingType bt, Dir d, bool freePlacement = false, bool lockTile = false);
    bool removeBuilding(int x, int y, bool refund = true);

    // 0 — прямо, -1 — поворот слева, +1 — поворот справа
    int getBeltVisualBend(int x, int y) const;

    void step(float dt);

private:
    bool tryAcceptPacket(int x, int y, Dir fromDir, PacketType pkt);
    bool tryPushToNeighbor(int x, int y, Dir outDir, PacketType pkt);
    void spawnPenaltyPopup(int tx, int ty);
    void updatePowerAndCooling(float dt);
    void updateMachines(float dt);
    void updateTransport(float dt);
    void updatePopups(float dt);
};

}
