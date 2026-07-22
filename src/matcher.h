#pragma once
#include "models.h"
#include <vector>
#include <optional>
#include <string>

namespace tvda {
std::vector<DuplicatePair> FindDuplicatePairs(std::vector<FileEntry>& files, MatchMode mode);
}