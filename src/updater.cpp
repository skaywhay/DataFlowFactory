#include "updater.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <thread>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winhttp.h>
#endif

extern "C" {
unsigned char* DecompressData(const unsigned char* compData, int compDataSize, int* dataSize);
void MemFree(void* ptr);
}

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

uint64_t extractJsonUint64(const std::string& json, const char* key) {
    std::string pattern = std::string("\"") + key + "\"";
    size_t pos = json.find(pattern);
    if (pos == std::string::npos) return 0;
    pos = json.find(':', pos + pattern.size());
    if (pos == std::string::npos) return 0;
    ++pos;
    while (pos < json.size() && std::isspace(static_cast<unsigned char>(json[pos]))) {
        ++pos;
    }
    uint64_t val = 0;
    while (pos < json.size() && std::isdigit(static_cast<unsigned char>(json[pos]))) {
        val = val * 10 + static_cast<uint64_t>(json[pos] - '0');
        ++pos;
    }
    return val;
}

bool equalsCaseInsensitive(const std::string& a, const char* b) {
    size_t blen = std::strlen(b);
    if (a.size() != blen) return false;
    for (size_t i = 0; i < blen; ++i) {
        if (std::tolower(static_cast<unsigned char>(a[i])) !=
            std::tolower(static_cast<unsigned char>(b[i]))) {
            return false;
        }
    }
    return true;
}

bool endsWithCaseInsensitive(const std::string& s, const char* suffix) {
    size_t slen = std::strlen(suffix);
    if (s.size() < slen) return false;
    size_t start = s.size() - slen;
    for (size_t i = 0; i < slen; ++i) {
        if (std::tolower(static_cast<unsigned char>(s[start + i])) !=
            std::tolower(static_cast<unsigned char>(suffix[i]))) {
            return false;
        }
    }
    return true;
}

std::string normalizeTag(const std::string& tag) {
    if (tag.empty()) return {};
    if (tag[0] == 'v' || tag[0] == 'V') return "v" + tag.substr(1);
    return "v" + tag;
}

uint16_t readU16(const std::vector<uint8_t>& buf, size_t off) {
    return static_cast<uint16_t>(buf[off]) |
           (static_cast<uint16_t>(buf[off + 1]) << 8);
}

uint32_t readU32(const std::vector<uint8_t>& buf, size_t off) {
    return static_cast<uint32_t>(buf[off]) |
           (static_cast<uint32_t>(buf[off + 1]) << 8) |
           (static_cast<uint32_t>(buf[off + 2]) << 16) |
           (static_cast<uint32_t>(buf[off + 3]) << 24);
}

#ifdef _WIN32

std::wstring utf8ToWide(const std::string& s) {
    if (s.empty()) return {};
    int needed = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    if (needed <= 0) return {};
    std::wstring out(static_cast<size_t>(needed), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), out.data(), needed);
    return out;
}

std::wstring getCurrentExePath() {
    std::vector<wchar_t> buf(MAX_PATH);
    for (;;) {
        DWORD len = GetModuleFileNameW(nullptr, buf.data(), static_cast<DWORD>(buf.size()));
        if (len == 0) return {};
        if (len < buf.size() - 1) {
            return std::wstring(buf.data(), len);
        }
        buf.resize(buf.size() * 2);
    }
}

std::wstring getParentDir(const std::wstring& path) {
    size_t pos = path.find_last_of(L"\\/");
    if (pos == std::wstring::npos) return L".";
    return path.substr(0, pos);
}

std::wstring getTempZipPath() {
    wchar_t tempDir[MAX_PATH + 1]{};
    DWORD len = GetTempPathW(MAX_PATH, tempDir);
    if (len == 0 || len > MAX_PATH) {
        return getParentDir(getCurrentExePath()) + L"\\DataFlowFactory-update.zip";
    }
    std::wstring base(tempDir, len);
    if (!base.empty() && base.back() != L'\\' && base.back() != L'/') {
        base.push_back(L'\\');
    }
    return base + L"DataFlowFactory-update.zip";
}

struct HttpResult {
    bool ok = false;
    DWORD statusCode = 0;
    std::string body;
};

HttpResult fetchLatestReleaseJson(const std::string& currentVersion) {
    HttpResult res;
    std::wstring ua = L"DataFlowFactory/" + utf8ToWide(currentVersion);

    HINTERNET hSession = WinHttpOpen(
        ua.c_str(),
        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
        WINHTTP_NO_PROXY_NAME,
        WINHTTP_NO_PROXY_BYPASS,
        0
    );
    if (!hSession) return res;

    WinHttpSetTimeouts(hSession, 5000, 5000, 6000, 8000);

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

        constexpr size_t MAX_BODY = 262144;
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

template <typename SharedPtr>
bool downloadFileWithProgress(const std::string& url,
                              uint64_t expectedSize,
                              const std::string& currentVersion,
                              const std::wstring& destPath,
                              const SharedPtr& statePtr,
                              std::string& outError) {
    std::wstring wUrl = utf8ToWide(url);
    if (wUrl.empty()) {
        outError = "Некорректная ссылка загрузки";
        return false;
    }

    wchar_t hostBuf[256]{};
    wchar_t pathBuf[2048]{};
    wchar_t extraBuf[1024]{};
    URL_COMPONENTSW uc{};
    uc.dwStructSize = sizeof(uc);
    uc.lpszHostName = hostBuf;
    uc.dwHostNameLength = static_cast<DWORD>(std::size(hostBuf));
    uc.lpszUrlPath = pathBuf;
    uc.dwUrlPathLength = static_cast<DWORD>(std::size(pathBuf));
    uc.lpszExtraInfo = extraBuf;
    uc.dwExtraInfoLength = static_cast<DWORD>(std::size(extraBuf));

    if (!WinHttpCrackUrl(wUrl.c_str(), static_cast<DWORD>(wUrl.size()), 0, &uc)) {
        outError = "Не удалось разобрать URL";
        return false;
    }

    std::wstring host(uc.lpszHostName, uc.dwHostNameLength);
    std::wstring fullPath(uc.lpszUrlPath, uc.dwUrlPathLength);
    if (uc.dwExtraInfoLength > 0) {
        fullPath.append(uc.lpszExtraInfo, uc.dwExtraInfoLength);
    }
    if (fullPath.empty()) fullPath = L"/";

    std::wstring ua = L"DataFlowFactory/" + utf8ToWide(currentVersion);
    HINTERNET hSession = WinHttpOpen(
        ua.c_str(),
        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
        WINHTTP_NO_PROXY_NAME,
        WINHTTP_NO_PROXY_BYPASS,
        0
    );
    if (!hSession) {
        outError = "Ошибка инициализации сети";
        return false;
    }

    WinHttpSetTimeouts(hSession, 10000, 10000, 15000, 30000);

    HINTERNET hConnect = WinHttpConnect(hSession, host.c_str(), uc.nPort, 0);
    if (!hConnect) {
        WinHttpCloseHandle(hSession);
        outError = "Не удалось подключиться к серверу";
        return false;
    }

    DWORD reqFlags = (uc.nScheme == INTERNET_SCHEME_HTTPS) ? WINHTTP_FLAG_SECURE : 0;
    HINTERNET hRequest = WinHttpOpenRequest(
        hConnect,
        L"GET",
        fullPath.c_str(),
        nullptr,
        WINHTTP_NO_REFERER,
        WINHTTP_DEFAULT_ACCEPT_TYPES,
        reqFlags
    );
    if (!hRequest) {
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        outError = "Ошибка создания запроса";
        return false;
    }

    DWORD redirPolicy = WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP;
    WinHttpSetOption(hRequest, WINHTTP_OPTION_REDIRECT_POLICY, &redirPolicy, sizeof(redirPolicy));

    const wchar_t* headers = L"Accept: application/octet-stream\r\n";
    BOOL sent = WinHttpSendRequest(
        hRequest,
        headers,
        static_cast<DWORD>(-1),
        WINHTTP_NO_REQUEST_DATA,
        0,
        0,
        0
    );

    bool ok = false;
    HANDLE hFile = INVALID_HANDLE_VALUE;

    if (sent && WinHttpReceiveResponse(hRequest, nullptr)) {
        DWORD statusCode = 0;
        DWORD statusSize = sizeof(statusCode);
        WinHttpQueryHeaders(
            hRequest,
            WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
            WINHTTP_HEADER_NAME_BY_INDEX,
            &statusCode,
            &statusSize,
            WINHTTP_NO_HEADER_INDEX
        );

        if (statusCode != 200) {
            outError = "Сервер вернул код " + std::to_string(statusCode);
        } else {
            uint64_t totalBytes = expectedSize;
            wchar_t clBuf[64]{};
            DWORD clBufBytes = sizeof(clBuf);
            if (WinHttpQueryHeaders(
                    hRequest,
                    WINHTTP_QUERY_CONTENT_LENGTH,
                    WINHTTP_HEADER_NAME_BY_INDEX,
                    clBuf,
                    &clBufBytes,
                    WINHTTP_NO_HEADER_INDEX)) {
                uint64_t parsedLen = std::wcstoull(clBuf, nullptr, 10);
                if (parsedLen > 0) totalBytes = parsedLen;
            }

            {
                std::lock_guard<std::mutex> lock(statePtr->mtx);
                statePtr->status.state = UpdateState::Downloading;
                statePtr->status.downloadBytes = 0;
                statePtr->status.downloadTotal = totalBytes;
                statePtr->status.downloadProgress = 0.0f;
                statePtr->status.downloadSpeedBps = 0.0;
            }

            hFile = CreateFileW(
                destPath.c_str(),
                GENERIC_WRITE,
                0,
                nullptr,
                CREATE_ALWAYS,
                FILE_ATTRIBUTE_NORMAL,
                nullptr
            );
            if (hFile == INVALID_HANDLE_VALUE) {
                outError = "Не удалось создать временный файл";
            } else {
                constexpr DWORD CHUNK_SIZE = 32768;
                std::vector<uint8_t> buf(CHUNK_SIZE);
                uint64_t downloaded = 0;
                uint64_t sampleBytes = 0;
                double smoothedSpeed = 0.0;
                auto startTime = std::chrono::steady_clock::now();
                auto lastSampleTime = startTime;
                bool readFailed = false;

                while (true) {
                    if (statePtr->cancelRequested.load()) {
                        readFailed = true;
                        outError = "Загрузка отменена";
                        break;
                    }

                    DWORD avail = 0;
                    if (!WinHttpQueryDataAvailable(hRequest, &avail)) {
                        readFailed = true;
                        outError = "Обрыв соединения при скачивании";
                        break;
                    }
                    if (avail == 0) {
                        break;
                    }

                    DWORD toRead = std::min<DWORD>(avail, CHUNK_SIZE);
                    DWORD readBytes = 0;
                    if (!WinHttpReadData(hRequest, buf.data(), toRead, &readBytes)) {
                        readFailed = true;
                        outError = "Ошибка чтения данных";
                        break;
                    }
                    if (readBytes == 0) {
                        break;
                    }

                    DWORD written = 0;
                    if (!WriteFile(hFile, buf.data(), readBytes, &written, nullptr) ||
                        written != readBytes) {
                        readFailed = true;
                        outError = "Ошибка записи на диск";
                        break;
                    }

                    downloaded += readBytes;
                    sampleBytes += readBytes;

                    auto now = std::chrono::steady_clock::now();
                    double dtSample = std::chrono::duration<double>(now - lastSampleTime).count();
                    double dtTotal = std::chrono::duration<double>(now - startTime).count();
                    if (dtSample >= 0.04) {
                        double instant = static_cast<double>(sampleBytes) / dtSample;
                        smoothedSpeed = (smoothedSpeed <= 0.0)
                            ? instant
                            : (0.35 * instant + 0.65 * smoothedSpeed);
                        lastSampleTime = now;
                        sampleBytes = 0;
                    }
                    double reportedSpeed = (smoothedSpeed > 0.0)
                        ? smoothedSpeed
                        : (static_cast<double>(downloaded) / std::max(dtTotal, 0.001));

                    uint64_t effTotal = std::max(totalBytes, downloaded);
                    float prog = (effTotal > 0)
                        ? std::clamp(static_cast<float>(static_cast<double>(downloaded) / static_cast<double>(effTotal)), 0.0f, 1.0f)
                        : 0.0f;

                    std::lock_guard<std::mutex> lock(statePtr->mtx);
                    statePtr->status.downloadBytes = downloaded;
                    statePtr->status.downloadTotal = effTotal;
                    statePtr->status.downloadProgress = prog;
                    statePtr->status.downloadSpeedBps = reportedSpeed;
                }

                CloseHandle(hFile);
                hFile = INVALID_HANDLE_VALUE;

                if (!readFailed && downloaded > 0) {
                    auto now = std::chrono::steady_clock::now();
                    double dtTotal = std::chrono::duration<double>(now - startTime).count();
                    double finalSpeed = (smoothedSpeed > 0.0)
                        ? smoothedSpeed
                        : (static_cast<double>(downloaded) / std::max(dtTotal, 0.001));
                    std::lock_guard<std::mutex> lock(statePtr->mtx);
                    statePtr->status.downloadBytes = downloaded;
                    statePtr->status.downloadTotal = std::max(totalBytes, downloaded);
                    statePtr->status.downloadProgress = 1.0f;
                    statePtr->status.downloadSpeedBps = finalSpeed;
                    ok = true;
                } else {
                    DeleteFileW(destPath.c_str());
                    if (outError.empty()) outError = "Получен пустой файл";
                }
            }
        }
    } else {
        outError = "Нет ответа от сервера загрузки";
    }

    if (hFile != INVALID_HANDLE_VALUE) {
        CloseHandle(hFile);
    }
    WinHttpCloseHandle(hRequest);
    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);
    return ok;
}

struct ZipEntry {
    std::string name;
    uint16_t method = 0;
    uint32_t compSize = 0;
    uint32_t uncompSize = 0;
    size_t dataOffset = 0;
    bool isExe = false;
};

bool isSafeFlatFilename(const std::string& name) {
    if (name.empty()) return false;
    if (name.find("..") != std::string::npos) return false;
    for (char c : name) {
        if (c == '/' || c == '\\' || c == ':' || c == '\0') return false;
    }
    return true;
}

bool parseZipArchive(const std::vector<uint8_t>& zip,
                     std::vector<ZipEntry>& outEntries,
                     uint64_t& outTotalUncompressed,
                     std::string& outError) {
    outEntries.clear();
    outTotalUncompressed = 0;

    if (zip.size() < 22) {
        outError = "Архив обновления повреждён";
        return false;
    }

    size_t minSearch = (zip.size() > 65557) ? (zip.size() - 65557) : 0;
    size_t eocdPos = std::string::npos;
    for (size_t i = zip.size() - 22; ; --i) {
        if (readU32(zip, i) == 0x06054b50u) {
            uint16_t commentLen = readU16(zip, i + 20);
            if (i + 22 + commentLen == zip.size()) {
                eocdPos = i;
                break;
            }
        }
        if (i == minSearch) break;
    }

    if (eocdPos == std::string::npos) {
        outError = "Не найден заголовок ZIP";
        return false;
    }

    uint16_t cdCount = readU16(zip, eocdPos + 10);
    uint32_t cdSize = readU32(zip, eocdPos + 12);
    uint32_t cdOffset = readU32(zip, eocdPos + 16);
    if (static_cast<uint64_t>(cdOffset) + static_cast<uint64_t>(cdSize) > zip.size()) {
        outError = "Повреждён каталог ZIP";
        return false;
    }

    size_t pos = cdOffset;
    bool foundExe = false;
    for (uint16_t idx = 0; idx < cdCount; ++idx) {
        if (pos + 46 > zip.size() || readU32(zip, pos) != 0x02014b50u) {
            outError = "Ошибка структуры ZIP";
            return false;
        }
        uint16_t method = readU16(zip, pos + 10);
        uint32_t compSize = readU32(zip, pos + 20);
        uint32_t uncompSize = readU32(zip, pos + 24);
        uint16_t nameLen = readU16(zip, pos + 28);
        uint16_t extraLen = readU16(zip, pos + 30);
        uint16_t commentLen = readU16(zip, pos + 32);
        uint32_t localOffset = readU32(zip, pos + 42);

        if (pos + 46 + nameLen + extraLen + commentLen > zip.size()) {
            outError = "Обрезанная запись ZIP";
            return false;
        }

        std::string name(reinterpret_cast<const char*>(zip.data() + pos + 46), nameLen);
        pos += 46 + nameLen + extraLen + commentLen;

        if (!name.empty() && name.back() == '/') {
            continue;
        }
        if (!isSafeFlatFilename(name)) {
            outError = "Небезопасный путь в архиве";
            return false;
        }
        if (static_cast<uint64_t>(localOffset) + 30 > zip.size() ||
            readU32(zip, localOffset) != 0x04034b50u) {
            outError = "Повреждён локальный заголовок ZIP";
            return false;
        }

        uint16_t localNameLen = readU16(zip, localOffset + 26);
        uint16_t localExtraLen = readU16(zip, localOffset + 28);
        uint64_t dataOffset = static_cast<uint64_t>(localOffset) + 30 + localNameLen + localExtraLen;
        if (dataOffset + compSize > zip.size()) {
            outError = "Данные файла выходят за границы ZIP";
            return false;
        }

        ZipEntry entry;
        entry.name = name;
        entry.method = method;
        entry.compSize = compSize;
        entry.uncompSize = uncompSize;
        entry.dataOffset = static_cast<size_t>(dataOffset);
        entry.isExe = equalsCaseInsensitive(name, "DataflowFactory.exe");
        if (entry.isExe) foundExe = true;

        outTotalUncompressed += uncompSize;
        outEntries.push_back(std::move(entry));
    }

    if (!foundExe || outTotalUncompressed == 0) {
        outError = "В архиве не найден DataflowFactory.exe";
        return false;
    }
    return true;
}

template <typename SharedPtr>
bool installFromZipWithProgress(const std::wstring& zipPath,
                                const SharedPtr& statePtr,
                                std::string& outError) {
    HANDLE hZip = CreateFileW(
        zipPath.c_str(),
        GENERIC_READ,
        FILE_SHARE_READ,
        nullptr,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        nullptr
    );
    if (hZip == INVALID_HANDLE_VALUE) {
        outError = "Не удалось открыть архив";
        return false;
    }

    LARGE_INTEGER fileSize{};
    if (!GetFileSizeEx(hZip, &fileSize) || fileSize.QuadPart <= 0 ||
        fileSize.QuadPart > 64LL * 1024 * 1024) {
        CloseHandle(hZip);
        outError = "Некорректный размер архива";
        return false;
    }

    std::vector<uint8_t> zipBuf(static_cast<size_t>(fileSize.QuadPart));
    DWORD totalRead = 0;
    while (totalRead < zipBuf.size()) {
        DWORD got = 0;
        if (!ReadFile(hZip, zipBuf.data() + totalRead,
                      static_cast<DWORD>(zipBuf.size() - totalRead), &got, nullptr) ||
            got == 0) {
            break;
        }
        totalRead += got;
    }
    CloseHandle(hZip);
    if (totalRead != zipBuf.size()) {
        outError = "Не удалось прочитать архив";
        return false;
    }

    std::vector<ZipEntry> entries;
    uint64_t totalUncompressed = 0;
    if (!parseZipArchive(zipBuf, entries, totalUncompressed, outError)) {
        return false;
    }

    std::wstring currentExe = getCurrentExePath();
    if (currentExe.empty()) {
        outError = "Не определён путь приложения";
        return false;
    }
    std::wstring exeDir = getParentDir(currentExe);
    std::wstring exeNewPath = currentExe + L".new";
    std::wstring exeOldPath = currentExe + L".old";

    {
        std::lock_guard<std::mutex> lock(statePtr->mtx);
        statePtr->status.state = UpdateState::Installing;
        statePtr->status.installBytes = 0;
        statePtr->status.installTotal = totalUncompressed;
        statePtr->status.installProgress = 0.0f;
        statePtr->status.installSpeedBps = 0.0;
    }

    uint64_t installedBytes = 0;
    uint64_t sampleBytes = 0;
    double smoothedSpeed = 0.0;
    auto startTime = std::chrono::steady_clock::now();
    auto lastSampleTime = startTime;

    for (const ZipEntry& entry : entries) {
        if (statePtr->cancelRequested.load()) {
            DeleteFileW(exeNewPath.c_str());
            outError = "Установка отменена";
            return false;
        }

        std::vector<uint8_t> plain;
        if (entry.method == 0) {
            if (entry.compSize != entry.uncompSize) {
                DeleteFileW(exeNewPath.c_str());
                outError = "Ошибка размера файла в архиве";
                return false;
            }
            plain.assign(zipBuf.begin() + static_cast<std::ptrdiff_t>(entry.dataOffset),
                         zipBuf.begin() + static_cast<std::ptrdiff_t>(entry.dataOffset + entry.compSize));
        } else if (entry.method == 8) {
            int outLen = 0;
            unsigned char* raw = DecompressData(
                zipBuf.data() + entry.dataOffset,
                static_cast<int>(entry.compSize),
                &outLen
            );
            if (!raw || outLen != static_cast<int>(entry.uncompSize)) {
                if (raw) MemFree(raw);
                DeleteFileW(exeNewPath.c_str());
                outError = "Ошибка распаковки " + entry.name;
                return false;
            }
            plain.assign(raw, raw + outLen);
            MemFree(raw);
        } else {
            DeleteFileW(exeNewPath.c_str());
            outError = "Неподдерживаемый метод сжатия";
            return false;
        }

        if (entry.isExe) {
            if (plain.size() < 65536 || plain[0] != 'M' || plain[1] != 'Z') {
                DeleteFileW(exeNewPath.c_str());
                outError = "Повреждённый исполняемый файл";
                return false;
            }
        }

        std::wstring destPath = entry.isExe
            ? exeNewPath
            : (exeDir + L"\\" + utf8ToWide(entry.name));

        HANDLE hOut = CreateFileW(
            destPath.c_str(),
            GENERIC_WRITE,
            0,
            nullptr,
            CREATE_ALWAYS,
            FILE_ATTRIBUTE_NORMAL,
            nullptr
        );
        if (hOut == INVALID_HANDLE_VALUE) {
            DeleteFileW(exeNewPath.c_str());
            outError = "Нет прав записи в папку игры";
            return false;
        }

        constexpr size_t WRITE_CHUNK = 65536;
        size_t offset = 0;
        while (offset < plain.size()) {
            size_t toWrite = std::min(WRITE_CHUNK, plain.size() - offset);
            DWORD written = 0;
            if (!WriteFile(hOut, plain.data() + offset, static_cast<DWORD>(toWrite), &written, nullptr) ||
                written != toWrite) {
                CloseHandle(hOut);
                DeleteFileW(exeNewPath.c_str());
                outError = "Ошибка записи при установке";
                return false;
            }
            offset += written;
            installedBytes += written;
            sampleBytes += written;

            auto now = std::chrono::steady_clock::now();
            double dtSample = std::chrono::duration<double>(now - lastSampleTime).count();
            double dtTotal = std::chrono::duration<double>(now - startTime).count();
            if (dtSample >= 0.03) {
                double instant = static_cast<double>(sampleBytes) / dtSample;
                smoothedSpeed = (smoothedSpeed <= 0.0)
                    ? instant
                    : (0.35 * instant + 0.65 * smoothedSpeed);
                lastSampleTime = now;
                sampleBytes = 0;
            }
            double reportedSpeed = (smoothedSpeed > 0.0)
                ? smoothedSpeed
                : (static_cast<double>(installedBytes) / std::max(dtTotal, 0.001));

            float prog = (totalUncompressed > 0)
                ? std::clamp(static_cast<float>(static_cast<double>(installedBytes) / static_cast<double>(totalUncompressed)), 0.0f, 1.0f)
                : 1.0f;

            std::lock_guard<std::mutex> lock(statePtr->mtx);
            statePtr->status.installBytes = installedBytes;
            statePtr->status.installTotal = totalUncompressed;
            statePtr->status.installProgress = prog;
            statePtr->status.installSpeedBps = reportedSpeed;
        }
        FlushFileBuffers(hOut);
        CloseHandle(hOut);
    }

    // Атомарная замена запущенного DataflowFactory.exe (Windows разрешает переименование активного .exe)
    DeleteFileW(exeOldPath.c_str());
    if (!MoveFileExW(currentExe.c_str(), exeOldPath.c_str(), MOVEFILE_REPLACE_EXISTING)) {
        DeleteFileW(exeNewPath.c_str());
        outError = "Не удалось подготовить замену exe";
        return false;
    }
    if (!MoveFileExW(exeNewPath.c_str(), currentExe.c_str(), MOVEFILE_REPLACE_EXISTING)) {
        // Откат на прежний бинарник
        MoveFileExW(exeOldPath.c_str(), currentExe.c_str(), MOVEFILE_REPLACE_EXISTING);
        DeleteFileW(exeNewPath.c_str());
        outError = "Не удалось заменить файл игры";
        return false;
    }

    DeleteFileW(zipPath.c_str());

    auto endTime = std::chrono::steady_clock::now();
    double dtTotal = std::chrono::duration<double>(endTime - startTime).count();
    double finalSpeed = (smoothedSpeed > 0.0)
        ? smoothedSpeed
        : (static_cast<double>(totalUncompressed) / std::max(dtTotal, 0.001));

    {
        std::lock_guard<std::mutex> lock(statePtr->mtx);
        statePtr->status.installBytes = totalUncompressed;
        statePtr->status.installTotal = totalUncompressed;
        statePtr->status.installProgress = 1.0f;
        statePtr->status.installSpeedBps = finalSpeed;
        statePtr->status.state = UpdateState::ReadyToRestart;
        statePtr->status.errorText.clear();
    }
    return true;
}

#endif

} // namespace

bool isNewerVersion(const std::string& latest, const std::string& current) {
    auto l = parseSemver(latest);
    auto c = parseSemver(current);
    return l > c;
}

std::string formatBytes(uint64_t bytes) {
    char buf[48];
    if (bytes < 1024ULL) {
        std::snprintf(buf, sizeof(buf), "%llu Б", static_cast<unsigned long long>(bytes));
    } else if (bytes < 1024ULL * 1024ULL) {
        double kb = static_cast<double>(bytes) / 1024.0;
        std::snprintf(buf, sizeof(buf), "%.1f КБ", kb);
    } else {
        double mb = static_cast<double>(bytes) / (1024.0 * 1024.0);
        std::snprintf(buf, sizeof(buf), "%.2f МБ", mb);
    }
    return std::string(buf);
}

std::string formatSpeed(double bytesPerSec) {
    if (bytesPerSec < 0.0) bytesPerSec = 0.0;
    char buf[48];
    if (bytesPerSec < 1024.0) {
        std::snprintf(buf, sizeof(buf), "%.0f Б/с", bytesPerSec);
    } else if (bytesPerSec < 1024.0 * 1024.0) {
        std::snprintf(buf, sizeof(buf), "%.1f КБ/с", bytesPerSec / 1024.0);
    } else {
        std::snprintf(buf, sizeof(buf), "%.2f МБ/с", bytesPerSec / (1024.0 * 1024.0));
    }
    return std::string(buf);
}

bool findPortableZipAsset(const std::string& releaseJson, std::string& outUrl, uint64_t& outSize) {
    outUrl.clear();
    outSize = 0;

    size_t assetsPos = releaseJson.find("\"assets\"");
    if (assetsPos == std::string::npos) return false;
    size_t arrStart = releaseJson.find('[', assetsPos);
    if (arrStart == std::string::npos) return false;

    bool inStr = false;
    bool escaped = false;
    int arrayDepth = 0;
    int objDepth = 0;
    size_t objStart = std::string::npos;

    for (size_t i = arrStart; i < releaseJson.size(); ++i) {
        char c = releaseJson[i];
        if (inStr) {
            if (escaped) {
                escaped = false;
            } else if (c == '\\') {
                escaped = true;
            } else if (c == '"') {
                inStr = false;
            }
            continue;
        }

        if (c == '"') {
            inStr = true;
            continue;
        }
        if (c == '[') {
            ++arrayDepth;
        } else if (c == ']') {
            --arrayDepth;
            if (arrayDepth == 0) break;
        } else if (c == '{' && arrayDepth == 1) {
            if (objDepth == 0) objStart = i;
            ++objDepth;
        } else if (c == '}' && arrayDepth == 1) {
            --objDepth;
            if (objDepth == 0 && objStart != std::string::npos) {
                std::string objSlice = releaseJson.substr(objStart, i - objStart + 1);
                std::string url = extractJsonString(objSlice, "browser_download_url");
                if (endsWithCaseInsensitive(url, "-win64-portable.zip")) {
                    outUrl = std::move(url);
                    outSize = extractJsonUint64(objSlice, "size");
                    return true;
                }
                objStart = std::string::npos;
            }
        }
    }
    return false;
}

void cleanupOldUpdateBinary() {
#ifdef _WIN32
    std::wstring currentExe = getCurrentExePath();
    if (currentExe.empty()) return;
    std::wstring oldPath = currentExe + L".old";
    DeleteFileW(oldPath.c_str());
    std::wstring newPath = currentExe + L".new";
    DeleteFileW(newPath.c_str());
#endif
}

bool launchUpdatedExecutable() {
#ifdef _WIN32
    std::wstring currentExe = getCurrentExePath();
    if (currentExe.empty()) return false;
    std::wstring exeDir = getParentDir(currentExe);

    std::wstring cmdLine = L"\"" + currentExe + L"\"";
    std::vector<wchar_t> cmdBuf(cmdLine.begin(), cmdLine.end());
    cmdBuf.push_back(L'\0');

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    BOOL started = CreateProcessW(
        currentExe.c_str(),
        cmdBuf.data(),
        nullptr,
        nullptr,
        FALSE,
        DETACHED_PROCESS,
        nullptr,
        exeDir.c_str(),
        &si,
        &pi
    );
    if (!started) return false;
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return true;
#else
    return false;
#endif
}

UpdateChecker::UpdateChecker() : shared(std::make_shared<SharedState>()) {}

void UpdateChecker::requestCancel() {
    shared->cancelRequested.store(true);
}

void UpdateChecker::startCheck(const std::string& currentVersion, bool manual) {
    {
        std::lock_guard<std::mutex> lock(shared->mtx);
        if (shared->status.state == UpdateState::Checking ||
            shared->status.state == UpdateState::Downloading ||
            shared->status.state == UpdateState::Installing ||
            shared->status.state == UpdateState::ReadyToRestart) {
            return;
        }
        shared->cancelRequested.store(false);
        shared->status = UpdateStatus{};
        shared->status.state = UpdateState::Checking;
        shared->status.manual = manual;
    }

    auto statePtr = shared;
    std::thread([statePtr, currentVersion]() {
#ifdef _WIN32
        HttpResult http = fetchLatestReleaseJson(currentVersion);
        bool manualFlag = false;
        {
            std::lock_guard<std::mutex> lock(statePtr->mtx);
            manualFlag = statePtr->status.manual;
        }

        if (!http.ok) {
            std::lock_guard<std::mutex> lock(statePtr->mtx);
            statePtr->status.state = UpdateState::Error;
            statePtr->status.errorText = manualFlag ? "Нет связи с GitHub" : "";
            return;
        }
        if (http.statusCode == 404) {
            std::lock_guard<std::mutex> lock(statePtr->mtx);
            statePtr->status.state = UpdateState::UpToDate;
            return;
        }
        if (http.statusCode != 200) {
            std::lock_guard<std::mutex> lock(statePtr->mtx);
            statePtr->status.state = UpdateState::Error;
            statePtr->status.errorText = manualFlag ? ("GitHub HTTP " + std::to_string(http.statusCode)) : "";
            return;
        }

        std::string tag = extractJsonString(http.body, "tag_name");
        std::string url = extractJsonString(http.body, "html_url");
        if (tag.empty()) {
            std::lock_guard<std::mutex> lock(statePtr->mtx);
            statePtr->status.state = UpdateState::Error;
            statePtr->status.errorText = manualFlag ? "Некорректный ответ GitHub" : "";
            return;
        }

        std::string normTag = normalizeTag(tag);
        std::string relUrl = url.empty() ? std::string(DEFAULT_RELEASE_URL) : url;

        if (!isNewerVersion(tag, currentVersion)) {
            std::lock_guard<std::mutex> lock(statePtr->mtx);
            statePtr->status.latestVersion = normTag;
            statePtr->status.releaseUrl = relUrl;
            statePtr->status.state = UpdateState::UpToDate;
            return;
        }

        std::string zipUrl;
        uint64_t zipSize = 0;
        if (!findPortableZipAsset(http.body, zipUrl, zipSize)) {
            std::lock_guard<std::mutex> lock(statePtr->mtx);
            statePtr->status.latestVersion = normTag;
            statePtr->status.releaseUrl = relUrl;
            statePtr->status.state = UpdateState::UpdateAvailable;
            return;
        }

        {
            std::lock_guard<std::mutex> lock(statePtr->mtx);
            statePtr->status.latestVersion = normTag;
            statePtr->status.releaseUrl = relUrl;
            statePtr->status.downloadUrl = zipUrl;
            statePtr->status.downloadTotal = zipSize;
            statePtr->status.state = UpdateState::Downloading;
        }

        std::wstring tempZip = getTempZipPath();
        std::string err;
        if (!downloadFileWithProgress(zipUrl, zipSize, currentVersion, tempZip, statePtr, err)) {
            std::lock_guard<std::mutex> lock(statePtr->mtx);
            statePtr->status.state = UpdateState::Error;
            statePtr->status.errorText = err.empty() ? "Ошибка скачивания" : err;
            return;
        }

        if (!installFromZipWithProgress(tempZip, statePtr, err)) {
            DeleteFileW(tempZip.c_str());
            std::lock_guard<std::mutex> lock(statePtr->mtx);
            statePtr->status.state = UpdateState::Error;
            statePtr->status.errorText = err.empty() ? "Ошибка установки" : err;
            return;
        }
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

bool UpdateChecker::isBusy() const {
    std::lock_guard<std::mutex> lock(shared->mtx);
    UpdateState st = shared->status.state;
    return st == UpdateState::Checking ||
           st == UpdateState::Downloading ||
           st == UpdateState::Installing;
}

}
