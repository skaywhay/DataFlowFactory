#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>

namespace df {

enum class UpdateState {
    Idle,
    Checking,
    UpToDate,
    UpdateAvailable,
    Downloading,
    Installing,
    ReadyToRestart,
    Error
};

struct UpdateStatus {
    UpdateState state = UpdateState::Idle;
    std::string latestVersion;
    std::string releaseUrl = "https://github.com/skaywhay/DataFlowFactory/releases/latest";
    std::string downloadUrl;
    std::string errorText;
    bool manual = false;

    uint64_t downloadBytes = 0;
    uint64_t downloadTotal = 0;
    float downloadProgress = 0.0f;
    double downloadSpeedBps = 0.0;

    uint64_t installBytes = 0;
    uint64_t installTotal = 0;
    float installProgress = 0.0f;
    double installSpeedBps = 0.0;
};

bool isNewerVersion(const std::string& latest, const std::string& current);
std::string formatBytes(uint64_t bytes);
std::string formatSpeed(double bytesPerSec);
bool findPortableZipAsset(const std::string& releaseJson, std::string& outUrl, uint64_t& outSize);

void cleanupOldUpdateBinary();
bool launchUpdatedExecutable();

class UpdateChecker {
public:
    UpdateChecker();
    void startCheck(const std::string& currentVersion, bool manual);
    void requestCancel();
    UpdateStatus snapshot() const;
    bool isChecking() const;
    bool isBusy() const;

private:
    struct SharedState {
        mutable std::mutex mtx;
        UpdateStatus status;
        std::atomic<bool> cancelRequested{false};
    };
    std::shared_ptr<SharedState> shared;
};

}
