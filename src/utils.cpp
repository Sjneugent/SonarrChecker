#include "utils.h"
#include <algorithm>
#include <chrono>
#include <cwctype>
#include <iomanip>
#include <sstream>

namespace tvda {

std::wstring ToLower(std::wstring s) {
  std::transform(s.begin(), s.end(), s.begin(), [](wchar_t c){ return (wchar_t)towlower(c); });
  return s;
}

bool IEquals(const std::wstring& a, const std::wstring& b) {
  return ToLower(a) == ToLower(b);
}

bool HasVideoExtension(const std::filesystem::path& p, const std::vector<std::wstring>& exts) {
  std::wstring ext = ToLower(p.extension().wstring());
  for (const auto& e : exts) {
    if (ext == ToLower(e)) return true;
  }
  return false;
}

bool IsSameDriveLetter(const std::filesystem::path& a, const std::filesystem::path& b) {
  auto sa = a.wstring();
  auto sb = b.wstring();
  return sa.size() >= 2 && sb.size() >= 2 &&
         towlower(sa[0]) == towlower(sb[0]) &&
         sa[1] == L':' && sb[1] == L':';
}

std::wstring EscapeCsv(const std::wstring& s) {
  bool need = s.find(L',') != std::wstring::npos || s.find(L'"') != std::wstring::npos ||
              s.find(L'\n') != std::wstring::npos || s.find(L'\r') != std::wstring::npos;
  if (!need) return s;

  std::wstring out = L"\"";
  for (wchar_t c : s) {
    if (c == L'"') out += L"\"\"";
    else out.push_back(c);
  }
  out += L"\"";
  return out;
}

std::wstring EscapeJson(const std::wstring& s) {
  std::wstring out;
  out.reserve(s.size() + 8);
  for (wchar_t c : s) {
    switch(c) {
      case L'\\': out += L"\\\\"; break;
      case L'"': out += L"\\\""; break;
      case L'\b': out += L"\\b"; break;
      case L'\f': out += L"\\f"; break;
      case L'\n': out += L"\\n"; break;
      case L'\r': out += L"\\r"; break;
      case L'\t': out += L"\\t"; break;
      default: out.push_back(c); break;
    }
  }
  return out;
}

std::wstring TimestampNow() {
  auto now = std::chrono::system_clock::now();
  std::time_t t = std::chrono::system_clock::to_time_t(now);
  std::tm tm{};
  localtime_s(&tm, &t);
  std::wstringstream ss;
  ss << std::put_time(&tm, L"%Y-%m-%d %H:%M:%S");
  return ss.str();
}

std::wstring TimestampForFileName() {
  auto now = std::chrono::system_clock::now();
  std::time_t t = std::chrono::system_clock::to_time_t(now);
  std::tm tm{};
  localtime_s(&tm, &t);
  std::wstringstream ss;
  ss << std::put_time(&tm, L"%Y%m%d_%H%M%S");
  return ss.str();
}

std::wstring HumanBytes(uint64_t bytes) {
  static const wchar_t* units[] = {L"B", L"KiB", L"MiB", L"GiB", L"TiB", L"PiB"};
  double v = static_cast<double>(bytes);
  size_t u = 0;
  while (v >= 1024.0 && u + 1 < std::size(units)) {
    v /= 1024.0;
    ++u;
  }
  std::wstringstream ss;
  ss << std::fixed << std::setprecision(u == 0 ? 0 : 2) << v << L" " << units[u];
  return ss.str();
}

std::wstring FileNameLower(const std::filesystem::path& p) {
  return ToLower(p.filename().wstring());
}

ManualAction RecommendManualAction(bool sameDrive, bool hasLinkedCopy) {
  if (!sameDrive) return ManualAction::ConsiderQbtRelocateForHardlink;
  if (hasLinkedCopy) return ManualAction::PreferKeepLinkedCopy;
  return ManualAction::ManualDeleteCandidate;
}

std::wstring ManualActionToString(ManualAction action) {
  switch(action) {
    case ManualAction::KeepBothReview: return L"KEEP_BOTH_REVIEW";
    case ManualAction::PreferKeepLinkedCopy: return L"PREFER_KEEP_LINKED_COPY";
    case ManualAction::ConsiderQbtRelocateForHardlink: return L"CONSIDER_QBT_RELOCATE_FOR_HARDLINK";
    case ManualAction::ManualDeleteCandidate: return L"MANUAL_DELETE_CANDIDATE";
  }
  return L"KEEP_BOTH_REVIEW";
}

std::wstring MatchModeToString(MatchMode mode) {
  switch(mode) {
    case MatchMode::NameSize: return L"name-size";
    case MatchMode::NameSizePartialHash: return L"name-size-partialhash";
    case MatchMode::FullHash: return L"fullhash";
  }
  return L"name-size-partialhash";
}

} // namespace tvda