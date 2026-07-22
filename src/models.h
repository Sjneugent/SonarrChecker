#pragma once
#include <filesystem>
#include <optional>
#include <string>
#include <vector>
#include <cstdint>

namespace tvda {

enum class MatchMode {
  NameSize,
  NameSizePartialHash,
  FullHash
};

enum class ManualAction {
  KeepBothReview,
  PreferKeepLinkedCopy,
  ConsiderQbtRelocateForHardlink,
  ManualDeleteCandidate
};

struct Config {
  std::vector<std::wstring> wantedRootNames{L"TV", L"TV Shows", L"TV Show"};
  std::vector<std::wstring> explicitRoots;
  std::vector<std::wstring> includeExts{L".mkv", L".mp4", L".avi", L".mov", L".wmv", L".m4v", L".ts"};
  MatchMode matchMode = MatchMode::NameSizePartialHash;
  bool jsonOutput = true;
  bool csvOutput = true;
  bool consoleOutput = true;
};

struct FileEntry {
  std::filesystem::path path;
  std::wstring rootPath;
  std::wstring fileNameLower;
  uint64_t sizeBytes = 0;
  std::optional<std::string> partialHash;
  std::optional<std::string> fullHash;
};

struct DuplicatePair {
  size_t idxA = 0;
  size_t idxB = 0;
  std::wstring reason;
  bool sameDrive = false;
  bool linkableIfMoved = false;
  ManualAction manualAction = ManualAction::KeepBothReview;
};

struct RunMetadata {
  std::wstring generatedAt;
  std::wstring reportMode = L"REPORT_ONLY";
  std::wstring toolVersion = L"1.0.0";
  std::wstring matchMode;
};

struct SummaryStats {
  size_t rootCount = 0;
  size_t fileCount = 0;
  size_t duplicatePairCount = 0;
  uint64_t duplicateBytesUpperBound = 0;
};

} // namespace tvda