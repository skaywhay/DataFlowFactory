#pragma once

#include <array>
#include <string>

namespace df {

struct CampaignProgress {
    static constexpr int LEVEL_COUNT = 8;

    int unlocked = 1;
    std::array<bool, LEVEL_COUNT> completed{};
    std::array<float, LEVEL_COUNT> bestTime{}; // 0 — нет рекорда
    int bestFreeplayContracts = 0;

    void reset();
    int nextShiftToPlay() const; // 1..8: первая непройденная доступная смена
    void recordWin(int shiftNumber, float elapsedSec);
    void recordFreeplay(int contractsDone);

    bool load(const std::string& path = "");
    bool save(const std::string& path = "") const;
};

}
