#include "reporting.h"
#include "utils.h"
#include <fstream>
#include <iostream>
#include <set>

namespace tvda {

SummaryStats BuildSummary(const std::vector<FileEntry>& files, const std::vector<DuplicatePair>& dupes) {
  SummaryStats s{};
  s.fileCount = files.size();
  s.duplicatePairCount = dupes.size();

  // Upper bound: sum unique "second side" files in pairs (still conservative-ish, not exact set-cover).
  std::set<size_t> uniqueB;
  for (const auto& d : dupes) uniqueB.insert(d.idxB);
  for (size_t idx : uniqueB) s.duplicateBytesUpperBound += files[idx].sizeBytes;
  return s;
}

void PrintConsoleSummary(const RunMetadata& meta, const std::vector<std::wstring>& roots, const SummaryStats& stats) {
  std::wcout << L"=== TV Duplicate Audit ===\n";
  std::wcout << L"Generated: " << meta.generatedAt << L"\n";
  std::wcout << L"Mode     : " << meta.reportMode << L"\n";
  std::wcout << L"Version  : " << meta.toolVersion << L"\n";
  std::wcout << L"Matcher  : " << meta.matchMode << L"\n\n";

  std::wcout << L"Discovered roots (" << roots.size() << L"):\n";
  for (const auto& r : roots) std::wcout << L" - " << r << L"\n";

  std::wcout << L"\nFiles scanned          : " << stats.fileCount << L"\n";
  std::wcout << L"Duplicate pairs found  : " << stats.duplicatePairCount << L"\n";
  std::wcout << L"Potential duplicate sz : " << stats.duplicateBytesUpperBound
             << L" bytes (" << HumanBytes(stats.duplicateBytesUpperBound) << L")\n";
  std::wcout << L"\nREPORT_ONLY: No file operations were performed.\n\n";
}

bool WriteCsvReports(const std::wstring& stamp, const std::vector<FileEntry>& files, const std::vector<DuplicatePair>& dupes, const RunMetadata& meta) {
  std::wstring pairsFile = L"tv_dupe_report_" + stamp + L"_pairs.csv";
  std::wstring metaFile  = L"tv_dupe_report_" + stamp + L"_meta.csv";

  std::wofstream pOut(pairsFile);
  std::wofstream mOut(metaFile);
  if (!pOut || !mOut) return false;

  mOut << L"Key,Value\n";
  mOut << L"generated_at," << EscapeCsv(meta.generatedAt) << L"\n";
  mOut << L"report_mode," << EscapeCsv(meta.reportMode) << L"\n";
  mOut << L"tool_version," << EscapeCsv(meta.toolVersion) << L"\n";
  mOut << L"match_mode," << EscapeCsv(meta.matchMode) << L"\n";

  pOut << L"PathA,SizeBytesA,PathB,SizeBytesB,Reason,SameDrive,LinkableIfMoved,ManualAction\n";
  for (const auto& d : dupes) {
    const auto& a = files[d.idxA];
    const auto& b = files[d.idxB];
    pOut << EscapeCsv(a.path.wstring()) << L"," << a.sizeBytes << L","
         << EscapeCsv(b.path.wstring()) << L"," << b.sizeBytes << L","
         << EscapeCsv(d.reason) << L","
         << (d.sameDrive ? L"true" : L"false") << L","
         << (d.linkableIfMoved ? L"true" : L"false") << L","
         << EscapeCsv(ManualActionToString(d.manualAction)) << L"\n";
  }

  std::wcout << L"CSV written:\n - " << pairsFile << L"\n - " << metaFile << L"\n";
  return true;
}

bool WriteJsonReports(const std::wstring& stamp, const std::vector<FileEntry>& files, const std::vector<DuplicatePair>& dupes, const RunMetadata& meta) {
  std::wstring reportFile = L"tv_dupe_report_" + stamp + L".json";
  std::wofstream out(reportFile);
  if (!out) return false;

  out << L"{\n";
  out << L"  \"metadata\": {\n";
  out << L"    \"generated_at\": \"" << EscapeJson(meta.generatedAt) << L"\",\n";
  out << L"    \"report_mode\": \"" << EscapeJson(meta.reportMode) << L"\",\n";
  out << L"    \"tool_version\": \"" << EscapeJson(meta.toolVersion) << L"\",\n";
  out << L"    \"match_mode\": \"" << EscapeJson(meta.matchMode) << L"\"\n";
  out << L"  },\n";
  out << L"  \"duplicates\": [\n";

  for (size_t i = 0; i < dupes.size(); ++i) {
    const auto& d = dupes[i];
    const auto& a = files[d.idxA];
    const auto& b = files[d.idxB];

    out << L"    {\n";
    out << L"      \"path_a\": \"" << EscapeJson(a.path.wstring()) << L"\",\n";
    out << L"      \"size_bytes_a\": " << a.sizeBytes << L",\n";
    out << L"      \"path_b\": \"" << EscapeJson(b.path.wstring()) << L"\",\n";
    out << L"      \"size_bytes_b\": " << b.sizeBytes << L",\n";
    out << L"      \"reason\": \"" << EscapeJson(d.reason) << L"\",\n";
    out << L"      \"same_drive\": " << (d.sameDrive ? L"true" : L"false") << L",\n";
    out << L"      \"linkable_if_moved\": " << (d.linkableIfMoved ? L"true" : L"false") << L",\n";
    out << L"      \"manual_action\": \"" << EscapeJson(ManualActionToString(d.manualAction)) << L"\"\n";
    out << L"    }" << (i + 1 < dupes.size() ? L"," : L"") << L"\n";
  }

  out << L"  ]\n";
  out << L"}\n";

  std::wcout << L"JSON written:\n - " << reportFile << L"\n";
  return true;
}

} // namespace tvda