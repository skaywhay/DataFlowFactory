#include "win_console.hpp"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <string>
#endif

namespace df {

void attachParentConsole() {
#ifdef _WIN32
    if (!AttachConsole(ATTACH_PARENT_PROCESS)) return;
    // Не переоткрываем перенаправленные в файл/пайп потоки
    if (GetFileType(GetStdHandle(STD_OUTPUT_HANDLE)) == FILE_TYPE_UNKNOWN) {
#ifdef _MSC_VER
        FILE* f = nullptr;
        freopen_s(&f, "CONOUT$", "w", stdout);
#else
        (void)std::freopen("CONOUT$", "w", stdout);
#endif
    }
    if (GetFileType(GetStdHandle(STD_ERROR_HANDLE)) == FILE_TYPE_UNKNOWN) {
#ifdef _MSC_VER
        FILE* f = nullptr;
        freopen_s(&f, "CONOUT$", "w", stderr);
#else
        (void)std::freopen("CONOUT$", "w", stderr);
#endif
    }
#endif
}

std::filesystem::path getAppDirectory() {
#ifdef _WIN32
    std::wstring buf(MAX_PATH, L'\0');
    for (;;) {
        DWORD len = GetModuleFileNameW(nullptr, buf.data(), static_cast<DWORD>(buf.size()));
        if (len == 0) break;
        if (len < buf.size()) {
            buf.resize(len);
            return std::filesystem::path(buf).parent_path();
        }
        buf.resize(buf.size() * 2);
    }
#endif
    std::error_code ec;
    auto cur = std::filesystem::current_path(ec);
    return ec ? std::filesystem::path{} : cur;
}

}
