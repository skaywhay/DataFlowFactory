#include "progress.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <string>
#include "win_console.hpp"

namespace df {

namespace {

std::filesystem::path resolveProgressPath(const std::string& path) {
    if (!path.empty()) return std::filesystem::path(path);
    auto dir = getAppDirectory();
    return dir.empty() ? std::filesystem::path(L"progress.dat") : (dir / L"progress.dat");
}

}

void CampaignProgress::reset() {
    unlocked = 1;
    completed.fill(false);
    bestTime.fill(0.0f);
    bestFreeplayContracts = 0;
}

int CampaignProgress::nextShiftToPlay() const {
    for (int i = 0; i < unlocked && i < LEVEL_COUNT; ++i) {
        if (!completed[static_cast<size_t>(i)]) {
            return i + 1;
        }
    }
    return std::clamp(unlocked, 1, LEVEL_COUNT);
}

void CampaignProgress::recordWin(int shiftNumber, float elapsedSec) {
    if (shiftNumber < 1 || shiftNumber > LEVEL_COUNT) return;
    size_t idx = static_cast<size_t>(shiftNumber - 1);
    completed[idx] = true;
    if (bestTime[idx] <= 0.0f || elapsedSec < bestTime[idx]) {
        bestTime[idx] = elapsedSec;
    }
    if (shiftNumber < LEVEL_COUNT) {
        unlocked = std::max(unlocked, shiftNumber + 1);
    }
}

void CampaignProgress::recordFreeplay(int contractsDone) {
    bestFreeplayContracts = std::max(bestFreeplayContracts, std::max(0, contractsDone));
}

bool CampaignProgress::load(const std::string& path) {
    std::ifstream in(resolveProgressPath(path));
    if (!in) return false;

    std::string header;
    if (!std::getline(in, header) || header != "DATAFLOW_PROGRESS_V1") {
        return false;
    }

    CampaignProgress tmp;
    tmp.reset();

    int unl = 1;
    if (!(in >> unl)) return false;
    tmp.unlocked = std::clamp(unl, 1, LEVEL_COUNT);

    for (size_t i = 0; i < LEVEL_COUNT; ++i) {
        int c = 0;
        if (!(in >> c)) return false;
        tmp.completed[i] = (c != 0);
    }
    for (size_t i = 0; i < LEVEL_COUNT; ++i) {
        float bt = 0.0f;
        if (!(in >> bt) || !std::isfinite(bt)) return false;
        tmp.bestTime[i] = std::max(0.0f, bt);
    }
    int fp = 0;
    if (in >> fp) {
        tmp.bestFreeplayContracts = std::max(0, fp);
    }

    *this = tmp;
    return true;
}

bool CampaignProgress::save(const std::string& path) const {
    std::ofstream out(resolveProgressPath(path), std::ios::trunc);
    if (!out) return false;

    out << "DATAFLOW_PROGRESS_V1\n";
    out << unlocked << "\n";
    for (size_t i = 0; i < LEVEL_COUNT; ++i) {
        out << (completed[i] ? 1 : 0) << (i + 1 < LEVEL_COUNT ? " " : "\n");
    }
    for (size_t i = 0; i < LEVEL_COUNT; ++i) {
        out << bestTime[i] << (i + 1 < LEVEL_COUNT ? " " : "\n");
    }
    out << bestFreeplayContracts << "\n";
    return out.good();
}

}
