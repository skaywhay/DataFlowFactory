#pragma once

#include <utility>
#include <vector>
#include <raylib.h>
#include "types.hpp"
#include "world.hpp"

namespace df {

enum class Speaker {
    Palych,
    Roy,
    System
};

struct ChatLine {
    Speaker who = Speaker::Palych;
    const char* text = "";
};

struct FeatureRect {
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
};

enum class ObjKind {
    Deliver,
    Research
};

struct Objective {
    ObjKind kind = ObjKind::Deliver;
    PacketType packet = PacketType::None;
    int target = 0;
    const char* label = "";
};

enum class StepCond {
    Next,
    PlacedAny,
    PlacedAt,
    Delivered,
    Final
};

struct TutorialStep {
    const char* text = "";
    StepCond cond = StepCond::Next;
    BuildingType building = BuildingType::None;
    Rectangle area{0, 0, 0, 0}; // в клетках; width == 0 — без подсветки
    Dir dir = Dir::East;
    PacketType packet = PacketType::None;
    int count = 0;
};

struct TimedEvent {
    float atTime = 0.0f;
    int atDelivered = -1; // -1 — только по времени
    PacketType atPacket = PacketType::None;
    ChatLine line{};
    int setDdosEvery = -1; // -1 — не менять
};

struct LevelDef {
    int number = 1;
    const char* title = "";
    const char* clock = "";
    const char* summary = "";
    int width = 28;
    int height = 18;
    std::vector<FeatureRect> isp;
    std::vector<FeatureRect> archive;
    std::vector<FeatureRect> walls;
    std::vector<std::pair<int, int>> prods;
    int startMoney = 300;
    std::vector<BuildingType> allowed;
    std::vector<Objective> objectives;
    int maxPenalties = -1; // -1 — без лимита
    int ddosEvery = 0;
    std::vector<ChatLine> briefing;
    std::vector<ChatLine> debrief;
    std::vector<TutorialStep> tutorial;
    std::vector<TimedEvent> events;
};

const std::vector<LevelDef>& allLevels();
const std::vector<const char*>& endingLines();

const char* hintOverheat();
const char* hintPowerShortage();
const char* hintFirstPenalty();
const char* hintOutputStalled();

void loadLevel(World& world, const LevelDef& lvl);
int objectiveCurrent(const World& world, const Objective& obj);
bool evaluateObjectives(const World& world, const LevelDef& lvl);
bool isLevelFailed(const World& world, const LevelDef& lvl);
bool isTutorialStepSatisfied(const World& world, const TutorialStep& step);

}
