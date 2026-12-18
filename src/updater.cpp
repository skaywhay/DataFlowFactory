#include "updater.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <thread>
#include <vector>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winhttp.h>
#endif

namespace df {

namespace {

constexpr const char* DEFAULT_RELEASE_URL =
    "https://github.com/skaywhay/DataFlowFactory/releases/latest";

std::array<int, 3> parseSemver(const std::string& raw) {
    std::array<int, 3> parts{0, 0, 0};
    size_t i = 0;
    while (i < raw.size() && (raw[i] == ' ' || raw[i] == 'v' || raw[i] == 'V')) {
        ++i;
    }
    for (int p = 0; p < 3 && i < raw.size(); ++p) {
        int val = 0;
        bool any = false;
        while (i < raw.size() && std::isdigit(static_cast<unsigned char>(raw[i]))) {
            val = val * 10 + (raw[i] - '0');
            any = true;
            ++i;
        }
        if (!any) break;
        parts[static_cast<size_t>(p)] = val;
        if (i < raw.size() && raw[i] == '.') {
            ++i;
        } else {
            break;
        }
    }
    return parts;
}

std::string extractJsonString(const std::string& json, const char* key) {
    std::string pattern = std::string("\"") + key + "\"";
    size_t pos = json.find(pattern);
    if (pos == std::string::npos) return {};
    pos = json.find(':', pos + pattern.size());
    if (pos == std::string::npos) return {};
    pos = json.find('"', pos + 1);
    if (pos == std::string::npos) return {};
    ++pos;

    std::string out;
    while (pos < json.size()) {
        char c = json[pos++];
        if (c == '\\' && pos < json.size()) {
            char next = json[pos++];
            if (next == '"' || next == '\\' || next == '/') out.push_back(next);
            continue;
        }
        if (c == '"') break;
        out.push_back(c);
    }
    return out;
}

std::string normalizeTag(const std::string& tag) {
    if (tag.empty()) return {};
    if (tag[0] == 'v' || tag[0] == 'V') return "v" + tag.substr(1);
    return "v" + tag;
}

#ifdef _WIN32
struct HttpResult {
    bool ok = false;
    DWORD statusCode = 0;
    std::string body;
};

HttpResult fetchLatestReleaseJson(const std::string& currentVersion) {
    HttpResult res;
    std::wstring ua = L"DataFlowFactory/";
    for (char c : currentVersion) {
        ua.push_back(static_cast<wchar_t>(static_cast<unsigned char>(c)));
    }

    HINTERNET hSession = WinHttpOpen(
        ua.c_str(),
        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
        WINHTTP_NO_PROXY_NAME,
        WINHTTP_NO_PROXY_BYPASS,
        0
    );
    if (!hSession) return res;

    WinHttpSetTimeouts(hSession, 4000, 4000, 5000, 5000);

    HINTERNET hConnect = WinHttpConnect(
        hSession,
        L"api.github.com",
        INTERNET_DEFAULT_HTTPS_PORT,
        0
    );
    if (!hConnect) {
        WinHttpCloseHandle(hSession);
        return res;
    }

    HINTERNET hRequest = WinHttpOpenRequest(
        hConnect,
        L"GET",
        L"/repos/skaywhay/DataFlowFactory/releases/latest",
        nullptr,
        WINHTTP_NO_REFERER,
        WINHTTP_DEFAULT_ACCEPT_TYPES,
        WINHTTP_FLAG_SECURE
    );
    if (!hRequest) {
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return res;
    }

    const wchar_t* headers = L"Accept: application/vnd.github+json\r\n";
    BOOL sent = WinHttpSendRequest(
        hRequest,
        headers,
        static_cast<DWORD>(-1),
        WINHTTP_NO_REQUEST_DATA,
        0,
        0,
        0
    );

    if (sent && WinHttpReceiveResponse(hRequest, nullptr)) {
        DWORD statusCode = 0;
        DWORD statusSize = sizeof(statusCode);
        if (WinHttpQueryHeaders(
                hRequest,
                WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                WINHTTP_HEADER_NAME_BY_INDEX,
                &statusCode,
                &statusSize,
                WINHTTP_NO_HEADER_INDEX)) {
            res.statusCode = statusCode;
        }

        constexpr size_t MAX_BODY = 65536;
        DWORD avail = 0;
        while (res.body.size() < MAX_BODY &&
               WinHttpQueryDataAvailable(hRequest, &avail) && avail > 0) {
            size_t toRead = std::min<size_t>(avail, MAX_BODY - res.body.size());
            std::vector<char> chunk(toRead);
            DWORD readBytes = 0;
            if (!WinHttpReadData(hRequest, chunk.data(), static_cast<DWORD>(toRead), &readBytes) ||
                readBytes == 0) {
                break;
            }
            res.body.append(chunk.data(), readBytes);
        }
        res.ok = true;
    }

    WinHttpCloseHandle(hRequest);
    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);
    return res;
}
#endif

}

bool isNewerVersion(const std::string& latest, const std::string& current) {
    auto l = parseSemver(latest);
    auto c = parseSemver(current);
    return l > c;
}

UpdateChecker::UpdateChecker() : shared(std::make_shared<SharedState>()) {}

void UpdateChecker::startCheck(const std::string& currentVersion, bool manual) {
    {
        std::lock_guard<std::mutex> lock(shared->mtx);
        if (shared->status.state == UpdateState::Checking) return;
        shared->status.state = UpdateState::Checking;
        shared->status.manual = manual;
    }

    auto statePtr = shared;
    std::thread([statePtr, currentVersion]() {
#ifdef _WIN32
        HttpResult http = fetchLatestReleaseJson(currentVersion);
        UpdateStatus next;
        {
            std::lock_guard<std::mutex> lock(statePtr->mtx);
            next.manual = statePtr->status.manual;
        }
        next.releaseUrl = DEFAULT_RELEASE_URL;

        if (!http.ok) {
            next.state = UpdateState::Error;
        } else if (http.statusCode == 404) {
            // Релизы ещё не опубликованы — не пугаем пользователя ошибкой
            next.state = UpdateState::UpToDate;
        } else if (http.statusCode == 200) {
            std::string tag = extractJsonString(http.body, "tag_name");
            std::string url = extractJsonString(http.body, "html_url");
            if (tag.empty()) {
                next.state = UpdateState::Error;
            } else {
                next.latestVersion = normalizeTag(tag);
                if (!url.empty()) next.releaseUrl = url;
                next.state = isNewerVersion(tag, currentVersion)
                    ? UpdateState::UpdateAvailable
                    : UpdateState::UpToDate;
            }
        } else {
            next.state = UpdateState::Error;
        }

        std::lock_guard<std::mutex> lock(statePtr->mtx);
        statePtr->status = std::move(next);
#else
        (void)currentVersion;
        std::lock_guard<std::mutex> lock(statePtr->mtx);
        statePtr->status.state = UpdateState::UpToDate;
#endif
    }).detach();
}

UpdateStatus UpdateChecker::snapshot() const {
    std::lock_guard<std::mutex> lock(shared->mtx);
    return shared->status;
}

bool UpdateChecker::isChecking() const {
    std::lock_guard<std::mutex> lock(shared->mtx);
    return shared->status.state == UpdateState::Checking;
}

}
