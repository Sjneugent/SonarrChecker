#pragma once
#include "models.h"
#include <vector>
#include <string>

namespace tvda {
std::vector<FileEntry> ScanFiles(const std::vector<std::wstring>& roots, const std::vector<std::wstring>& includeExts);
}