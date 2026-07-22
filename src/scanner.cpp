#include "scanner.h"
#include "utils.h"
#include <filesystem>

namespace fs = std::filesystem;

namespace tvda {

std::vector<FileEntry> ScanFiles(const std::vector<std::wstring>& roots, const std::vector<std::wstring>& includeExts) {
  std::vector<FileEntry> out;
  out.reserve(50000);

  for (const auto& root : roots) {
    std::error_code ec;
    fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), end;
    if (ec) continue;

    for (; it != end; it.increment(ec)) {
      if (ec) { ec.clear(); continue; }
      if (!it->is_regular_file(ec)) continue;
      if (ec) { ec.clear(); continue; }

      const fs::path p = it->path();
      if (!HasVideoExtension(p, includeExts)) continue;

      auto sz = it->file_size(ec);
      if (ec) { ec.clear(); continue; }

      FileEntry e;
      e.path = p;
      e.rootPath = root;
      e.fileNameLower = FileNameLower(p);
      e.sizeBytes = static_cast<uint64_t>(sz);
      out.push_back(std::move(e));
    }
  }

  return out;
}

} // namespace tvda