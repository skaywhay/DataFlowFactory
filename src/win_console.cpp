#include "win_console.hpp"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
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

}
