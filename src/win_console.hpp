#pragma once

#include <filesystem>

namespace df {

// Подключает консоль родительского процесса для CLI-режимов при WIN32_EXECUTABLE ON
void attachParentConsole();

// Каталог исполняемого файла в Unicode (через GetModuleFileNameW на Windows)
std::filesystem::path getAppDirectory();

}
