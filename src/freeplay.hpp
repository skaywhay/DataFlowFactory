#pragma once

#include <array>
#include <cstdint>
#include <string>
#include "levels.hpp"
#include "types.hpp"
#include "world.hpp"

namespace df {

enum class FreeplayPerk : uint8_t {
    CpuOverclock = 0,  // +12% скорость серверов
    HardwareDpi  = 1,  // +25% скорость фаерволов
    UpsBackup    = 2,  // +15% генерация питания
    LiquidCooling = 3, // радиус кулеров +1 (до 4)
    FastIngress  = 4,  // +15% скорость портов
    CashBonus    = 5   // +$250 к награде
};

enum class IncidentKind : uint8_t {
    None          = 0,
    TrafficSpike  = 1, // пик нагрузки: порты 1.75x
    RoyDdos       = 2, // волна «Роя»: каждый 2-й пакет DDoS
    PowerBrownout = 3, // просадка питания: генерация -20%
    AcFailure     = 4  // сбой кондиционера: фоновая температура 42°C
};

struct SlaContract {
    const char* clientName = "";
    ObjKind kind1 = ObjKind::Deliver;
    PacketType packet1 = PacketType::Http;
    int target1 = 0;
    const char* label1 = "";

    ObjKind kind2 = ObjKind::Deliver;
    PacketType packet2 = PacketType::None;
    int target2 = 0; // 0 — без второй цели
    const char* label2 = "";

    float timeLimit = 120.0f;
    int rewardMoney = 350;

    FreeplayPerk perk = FreeplayPerk::CpuOverclock;
    const char* perkTitle = "";
    const char* perkDesc = "";
};

struct FreeplayUpdateResult {
    bool contractCompleted = false;
    bool contractFailed = false;
    bool gameOver = false;
    bool playAlert = false;
    bool playVictory = false;
    bool hasChat = false;
    Speaker chatWho = Speaker::Palych;
    std::string chatText;
};

class FreeplayState {
public:
    static constexpr int MAX_STRIKES = 3;
    static constexpr int MAX_CONTRACT_DDOS = 3;

    int contractsDone = 0;
    int slaStrikes = 0;
    bool pickingContract = true;

    std::array<SlaContract, 3> choices{};
    SlaContract activeContract{};
    float contractTimeLeft = 0.0f;

    std::array<int, static_cast<size_t>(PacketType::Count)> baseDelivered{};
    int baseResearch = 0;
    int baseDdosPenalties = 0;

    // Постоянные апгрейды, накопленные за выполненные SLA-контракты
    float permMachineMult = 1.0f;
    float permFirewallMult = 1.0f;
    float permPowerMult = 1.0f;
    float permIngressMult = 1.0f;
    int permCoolerRadius = 2;

    IncidentKind incidentKind = IncidentKind::None;
    bool incidentWarning = false;
    float incidentTimer = 0.0f;
    float nextIncidentCooldown = 45.0f;
    uint32_t rngState = 0x51A247u;

    void init(World& world, uint32_t seed = 0x51A247u);
    void generateChoices();
    void pickContract(World& world, int choiceIdx);
    void applyModifiersToWorld(World& world) const;
    FreeplayUpdateResult update(World& world, float dt);

    int contractProgress1(const World& world) const;
    int contractProgress2(const World& world) const;
    int contractDdosPenalties(const World& world) const;

    static const char* incidentNameRu(IncidentKind k);
    std::string activePerksSummary() const;

private:
    uint32_t nextRand();
    int randRange(int lo, int hi);
    void applyPerk(FreeplayPerk perk, World& world);
    SlaContract makeContract(int tier, int slot);
};

}
