#include "discovery.h"
#include <windows.h>
#include <filesystem>
#include <set>

namespace fs = std::filesystem;

namespace tvda {

std::vector<std::wstring> DiscoverRoots(const Config& cfg) {
  std::set<std::wstring> roots;

  for (const auto& r : cfg.explicitRoots) {
    std::error_code ec;
    if (fs::exists(r, ec) && fs::is_directory(r, ec)) {
      roots.insert(fs::path(r).lexically_normal().wstring());
    }
  }

  DWORD mask = GetLogicalDrives();
  if (mask == 0) {
    return std::vector<std::wstring>(roots.begin(), roots.end());
  }

  for (int i = 0; i < 26; ++i) {
    if ((mask & (1u << i)) == 0) continue;

    wchar_t letter = static_cast<wchar_t>(L'A' + i);
    std::wstring driveRoot = std::wstring(1, letter) + L":\\";
    UINT type = GetDriveTypeW(driveRoot.c_str());

    if (type == DRIVE_NO_ROOT_DIR || type == DRIVE_UNKNOWN || type == DRIVE_CDROM) continue;

    for (const auto& name : cfg.wantedRootNames) {
      fs::path candidate = fs::path(driveRoot) / name;
      std::error_code ec;
      if (fs::exists(candidate, ec) && fs::is_directory(candidate, ec)) {
        roots.insert(candidate.lexically_normal().wstring());
      }
    }
  }

  return std::vector<std::wstring>(roots.begin(), roots.end());
}

} // namespace tvda