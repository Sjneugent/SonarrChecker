#pragma once
#include "models.h"
#include <filesystem>
#include <string>
#include <vector>

namespace tvda {
std::wstring ToLower(std::wstring s);
bool IEquals(const std::wstring& a, const std::wstring& b);
bool HasVideoExtension(const std::filesystem::path& p, const std::vector<std::wstring>& exts);
bool IsSameDriveLetter(const std::filesystem::path& a, const std::filesystem::path& b);
std::wstring EscapeCsv(const std::wstring& s);
std::wstring EscapeJson(const std::wstring& s);
std::wstring TimestampNow();
std::wstring TimestampForFileName();
std::wstring HumanBytes(uint64_t bytes);
std::wstring FileNameLower(const std::filesystem::path& p);

ManualAction RecommendManualAction(bool sameDrive, bool hasLinkedCopy);
std::wstring ManualActionToString(ManualAction action);
std::wstring MatchModeToString(MatchMode mode);
}