#include "cli.h"
#include "utils.h"
#include <iostream>

namespace tvda {

void PrintUsage() {
  std::wcout
    << L"Usage:\n"
    << L"  tv_dupe_audit.exe [options]\n\n"
    << L"Options:\n"
    << L"  --root-name <name>        Root folder name to discover at each drive root (repeatable)\n"
    << L"                            default: TV, TV Shows, TV Show\n"
    << L"  --tv-root <path>          Explicit root path to include (repeatable)\n"
    << L"  --match-mode <mode>       name-size | name-size-partialhash | fullhash\n"
    << L"                            default: name-size-partialhash\n"
    << L"  --no-json                 Disable JSON output\n"
    << L"  --no-csv                  Disable CSV output\n"
    << L"  --no-console              Disable console summary\n"
    << L"  -h, --help                Show this help\n\n"
    << L"Safety:\n"
    << L"  REPORT_ONLY mode is always enforced. No delete/move/rename actions occur.\n";
}

bool ParseArgs(int argc, wchar_t* argv[], Config& cfg, bool& helpOnly) {
  helpOnly = false;
  bool rootNameOverridden = false;

  for (int i = 1; i < argc; ++i) {
    std::wstring arg = argv[i];

    if (arg == L"-h" || arg == L"--help") {
      helpOnly = true;
      return true;
    } else if (arg == L"--root-name") {
      if (i + 1 >= argc) return false;
      if (!rootNameOverridden) {
        cfg.wantedRootNames.clear();
        rootNameOverridden = true;
      }
      cfg.wantedRootNames.push_back(argv[++i]);
    } else if (arg == L"--tv-root") {
      if (i + 1 >= argc) return false;
      cfg.explicitRoots.push_back(argv[++i]);
    } else if (arg == L"--match-mode") {
      if (i + 1 >= argc) return false;
      std::wstring mode = ToLower(argv[++i]);
      if (mode == L"name-size") cfg.matchMode = MatchMode::NameSize;
      else if (mode == L"name-size-partialhash") cfg.matchMode = MatchMode::NameSizePartialHash;
      else if (mode == L"fullhash") cfg.matchMode = MatchMode::FullHash;
      else return false;
    } else if (arg == L"--no-json") {
      cfg.jsonOutput = false;
    } else if (arg == L"--no-csv") {
      cfg.csvOutput = false;
    } else if (arg == L"--no-console") {
      cfg.consoleOutput = false;
    } else {
      return false;
    }
  }

  return true;
}

} // namespace tvda