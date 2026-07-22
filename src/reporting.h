#pragma once
#include "models.h"
#include <vector>
#include <string>

namespace tvda {
SummaryStats BuildSummary(const std::vector<FileEntry>& files, const std::vector<DuplicatePair>& dupes);
void PrintConsoleSummary(const RunMetadata& meta, const std::vector<std::wstring>& roots, const SummaryStats& stats);
bool WriteCsvReports(const std::wstring& stamp, const std::vector<FileEntry>& files, const std::vector<DuplicatePair>& dupes, const RunMetadata& meta);
bool WriteJsonReports(const std::wstring& stamp, const std::vector<FileEntry>& files, const std::vector<DuplicatePair>& dupes, const RunMetadata& meta);
}