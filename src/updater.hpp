#pragma once

#include <memory>
#include <mutex>
#include <string>

namespace df {

enum class UpdateState {
    Idle,
    Checking,
    UpToDate,
    UpdateAvailable,
    Error
};

struct UpdateStatus {
    UpdateState state = UpdateState::Idle;
    std::string latestVersion;
    std::string releaseUrl = "https://github.com/skaywhay/DataFlowFactory/releases/latest";
    bool manual = false;
};

bool isNewerVersion(const std::string& latest, const std::string& current);

class UpdateChecker {
public:
    UpdateChecker();
    void startCheck(const std::string& currentVersion, bool manual);
    UpdateStatus snapshot() const;
    bool isChecking() const;

private:
    struct SharedState {
        mutable std::mutex mtx;
        UpdateStatus status;
    };
    std::shared_ptr<SharedState> shared;
};

}
