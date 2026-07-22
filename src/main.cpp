#include <iostream>
#include "cli.h"
#include "discovery.h"
#include "scanner.h"
#include "matcher.h"
#include "reporting.h"
#include "utils.h"

int wmain(int argc, wchar_t* argv[]) {
  using namespace tvda;

  Config cfg;
  bool helpOnly = false;

  if (!ParseArgs(argc, argv, cfg, helpOnly)) {
    PrintUsage();
    return 1;
  }
  if (helpOnly) {
    PrintUsage();
    return 0;
  }

  auto roots = DiscoverRoots(cfg);
  if (roots.empty()) {
    std::wcerr << L"No matching TV roots found.\n";
    return 2;
  }

  auto files = ScanFiles(roots, cfg.includeExts);
  auto dupes = FindDuplicatePairs(files, cfg.matchMode);

  RunMetadata meta;
  meta.generatedAt = TimestampNow();
  meta.matchMode = MatchModeToString(cfg.matchMode);

  auto summary = BuildSummary(files, dupes);

  if (cfg.consoleOutput) {
    PrintConsoleSummary(meta, roots, summary);
  }

  auto stamp = TimestampForFileName();
  if (cfg.csvOutput) {
    if (!WriteCsvReports(stamp, files, dupes, meta)) {
      std::wcerr << L"Failed writing CSV output.\n";
      return 3;
    }
  }
  if (cfg.jsonOutput) {
    if (!WriteJsonReports(stamp, files, dupes, meta)) {
      std::wcerr << L"Failed writing JSON output.\n";
      return 4;
    }
  }

  return 0;
}