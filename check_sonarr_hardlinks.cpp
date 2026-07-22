#define UNICODE
#define _UNICODE

#include <windows.h>
#include <string>
#include <vector>
#include <iostream>
#include <fstream>
#include <filesystem>
#include <chrono>
#include <iomanip>
#include <sstream>
#include <cstdint>

namespace fs = std::filesystem;

enum class ShowMode {
    All,
    Linked,
    Unlinked
};

struct FileResult {
    std::wstring path;
    uint64_t sizeBytes = 0;
    DWORD linkCount = 0;
    bool isHardLinked = false;
    std::wstring error;
    std::vector<std::wstring> hardlinkPaths; // includes current path + siblings if available
};

struct Options {
    std::wstring root = L"X:\\Sonarr";
    bool consoleOutput = false;
    bool jsonOutput = false;
    ShowMode showMode = ShowMode::All;
};

static void PrintUsage() {
    std::wcout
        << L"Usage:\n"
        << L"  check_sonarr_hardlinks.exe [options]\n\n"
        << L"Options:\n"
        << L"  -r, --root <path>   Root folder to scan (default: X:\\Sonarr)\n"
        << L"  -c, --console       Print per-file results to console\n"
        << L"      --show <mode>   Console filter: all | linked | unlinked (default: all)\n"
        << L"  -j, --json          Also export JSON reports\n"
        << L"  -h, --help          Show this help message\n";
}

static std::wstring EscapeCsv(const std::wstring& s) {
    bool needQuotes = s.find(L',') != std::wstring::npos ||
                      s.find(L'"') != std::wstring::npos ||
                      s.find(L'\n') != std::wstring::npos ||
                      s.find(L'\r') != std::wstring::npos;

    if (!needQuotes) return s;

    std::wstring out = L"\"";
    for (wchar_t c : s) {
        if (c == L'"') out += L"\"\"";
        else out += c;
    }
    out += L"\"";
    return out;
}

static std::wstring EscapeJson(const std::wstring& s) {
    std::wstring out;
    out.reserve(s.size() + 16);

    for (wchar_t c : s) {
        switch (c) {
            case L'\\': out += L"\\\\"; break;
            case L'"':  out += L"\\\""; break;
            case L'\b': out += L"\\b";  break;
            case L'\f': out += L"\\f";  break;
            case L'\n': out += L"\\n";  break;
            case L'\r': out += L"\\r";  break;
            case L'\t': out += L"\\t";  break;
            default:
                if (c < 0x20) {
                    wchar_t buf[7];
                    swprintf_s(buf, L"\\u%04x", static_cast<unsigned>(c));
                    out += buf;
                } else {
                    out += c;
                }
                break;
        }
    }

    return out;
}

static std::wstring GetLastErrorMessage(DWORD err) {
    LPWSTR buf = nullptr;
    DWORD len = FormatMessageW(
        FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
        nullptr,
        err,
        MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
        reinterpret_cast<LPWSTR>(&buf),
        0,
        nullptr
    );

    std::wstring msg = (len && buf) ? buf : L"Unknown error";
    if (buf) LocalFree(buf);

    while (!msg.empty() && (msg.back() == L'\n' || msg.back() == L'\r')) {
        msg.pop_back();
    }

    return msg;
}

static std::wstring HumanBytes(uint64_t bytes) {
    static const wchar_t* units[] = { L"B", L"KiB", L"MiB", L"GiB", L"TiB", L"PiB" };
    double value = static_cast<double>(bytes);
    size_t unit = 0;
    while (value >= 1024.0 && unit < (std::size(units) - 1)) {
        value /= 1024.0;
        ++unit;
    }

    std::wstringstream ss;
    ss << std::fixed << std::setprecision(unit == 0 ? 0 : 2) << value << L" " << units[unit];
    return ss.str();
}

static std::vector<std::wstring> QueryHardlinkPaths(const std::wstring& filePath) {
    DWORD neededChars = 0;
    FindFirstFileNameW(filePath.c_str(), 0, &neededChars, nullptr);
    DWORD firstErr = GetLastError();
    if (firstErr != ERROR_MORE_DATA) {
        return {};
    }

    std::vector<wchar_t> buffer(neededChars + 2, L'\0');

    HANDLE h = FindFirstFileNameW(filePath.c_str(), 0, &neededChars, buffer.data());
    if (h == INVALID_HANDLE_VALUE) {
        return {};
    }

    std::vector<std::wstring> names;
    names.emplace_back(buffer.data());

    for (;;) {
        neededChars = static_cast<DWORD>(buffer.size());
        if (!FindNextFileNameW(h, &neededChars, buffer.data())) {
            if (GetLastError() == ERROR_HANDLE_EOF) {
                break;
            }
            break;
        }
        names.emplace_back(buffer.data());
    }

    FindClose(h);

    std::wstring drivePrefix;
    if (filePath.size() >= 2 && filePath[1] == L':') {
        drivePrefix = filePath.substr(0, 2); // "X:"
    }

    std::vector<std::wstring> fullPaths;
    fullPaths.reserve(names.size());

    for (const auto& n : names) {
        if (!drivePrefix.empty() && !n.empty() && n[0] == L'\\') {
            fullPaths.push_back(drivePrefix + n);
        } else {
            fullPaths.push_back(n);
        }
    }

    return fullPaths;
}

static FileResult CheckFileHardLinks(const fs::path& p) {
    FileResult r;
    r.path = p.wstring();

    std::error_code ec;
    auto fsize = fs::file_size(p, ec);
    if (!ec) {
        r.sizeBytes = static_cast<uint64_t>(fsize);
    }

    HANDLE h = CreateFileW(
        r.path.c_str(),
        FILE_READ_ATTRIBUTES,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        nullptr
    );

    if (h == INVALID_HANDLE_VALUE) {
        DWORD e = GetLastError();
        r.error = L"CreateFileW failed (" + std::to_wstring(e) + L"): " + GetLastErrorMessage(e);
        return r;
    }

    BY_HANDLE_FILE_INFORMATION info{};
    if (!GetFileInformationByHandle(h, &info)) {
        DWORD e = GetLastError();
        r.error = L"GetFileInformationByHandle failed (" + std::to_wstring(e) + L"): " + GetLastErrorMessage(e);
        CloseHandle(h);
        return r;
    }

    CloseHandle(h);

    r.linkCount = info.nNumberOfLinks;
    r.isHardLinked = (r.linkCount > 1);
    r.hardlinkPaths = QueryHardlinkPaths(r.path);

    return r;
}

static std::wstring TimestampNow() {
    auto now = std::chrono::system_clock::now();
    std::time_t t = std::chrono::system_clock::to_time_t(now);

    std::tm tmLocal{};
    localtime_s(&tmLocal, &t);

    std::wstringstream ss;
    ss << std::put_time(&tmLocal, L"%Y%m%d_%H%M%S");
    return ss.str();
}

static bool ParseArgs(int argc, wchar_t* argv[], Options& opt, bool& showHelpOnly) {
    showHelpOnly = false;

    for (int i = 1; i < argc; ++i) {
        std::wstring arg = argv[i];

        if (arg == L"-h" || arg == L"--help") {
            showHelpOnly = true;
            return true;
        } else if (arg == L"-r" || arg == L"--root") {
            if (i + 1 >= argc) {
                std::wcerr << L"Error: missing value for " << arg << L"\n\n";
                return false;
            }
            opt.root = argv[++i];
        } else if (arg == L"-c" || arg == L"--console") {
            opt.consoleOutput = true;
        } else if (arg == L"-j" || arg == L"--json") {
            opt.jsonOutput = true;
        } else if (arg == L"--show") {
            if (i + 1 >= argc) {
                std::wcerr << L"Error: missing value for --show\n\n";
                return false;
            }
            std::wstring mode = argv[++i];
            if (mode == L"all") {
                opt.showMode = ShowMode::All;
            } else if (mode == L"linked") {
                opt.showMode = ShowMode::Linked;
            } else if (mode == L"unlinked") {
                opt.showMode = ShowMode::Unlinked;
            } else {
                std::wcerr << L"Error: invalid --show value: " << mode
                           << L" (expected: all, linked, unlinked)\n\n";
                return false;
            }
        } else {
            std::wcerr << L"Error: unknown option: " << arg << L"\n\n";
            return false;
        }
    }

    return true;
}

static bool MatchesConsoleFilter(const FileResult& r, ShowMode mode) {
    if (!r.error.empty()) return false;
    switch (mode) {
        case ShowMode::All:      return true;
        case ShowMode::Linked:   return r.linkCount > 1;
        case ShowMode::Unlinked: return r.linkCount <= 1;
    }
    return true;
}

static void WriteJsonArray(std::wofstream& out, const std::vector<FileResult>& items, int mode) {
    // mode: 0=all, 1=errors, 2=linked, 3=unlinked
    out << L"[\n";
    bool first = true;

    for (const auto& r : items) {
        bool include = false;
        if (mode == 0) include = true;
        else if (mode == 1) include = !r.error.empty();
        else if (mode == 2) include = (r.error.empty() && r.linkCount > 1);
        else if (mode == 3) include = (r.error.empty() && r.linkCount <= 1);

        if (!include) continue;

        if (!first) out << L",\n";
        first = false;

        out << L"  {\n";
        out << L"    \"filePath\": \"" << EscapeJson(r.path) << L"\",\n";
        out << L"    \"sizeBytes\": " << r.sizeBytes << L",\n";
        out << L"    \"linkCount\": " << r.linkCount << L",\n";
        out << L"    \"isHardLinked\": " << (r.isHardLinked ? L"true" : L"false") << L",\n";

        out << L"    \"hardlinkPaths\": [";
        for (size_t i = 0; i < r.hardlinkPaths.size(); ++i) {
            if (i) out << L", ";
            out << L"\"" << EscapeJson(r.hardlinkPaths[i]) << L"\"";
        }
        out << L"],\n";

        out << L"    \"error\": ";
        if (r.error.empty()) out << L"null\n";
        else out << L"\"" << EscapeJson(r.error) << L"\"\n";

        out << L"  }";
    }

    out << L"\n]\n";
}

int wmain(int argc, wchar_t* argv[]) {
    Options opt;
    bool showHelpOnly = false;

    if (!ParseArgs(argc, argv, opt, showHelpOnly)) {
        PrintUsage();
        return 1;
    }

    if (showHelpOnly) {
        PrintUsage();
        return 0;
    }

    if (!fs::exists(opt.root)) {
        std::wcerr << L"Source path does not exist: " << opt.root << L"\n";
        return 1;
    }

    std::vector<FileResult> results;
    results.reserve(10000);

    std::wcout << L"Scanning: " << opt.root << L"\n";

    try {
        fs::recursive_directory_iterator it(opt.root, fs::directory_options::skip_permission_denied), end;
        for (; it != end; ++it) {
            try {
                if (!it->is_regular_file()) continue;
                results.push_back(CheckFileHardLinks(it->path()));
            } catch (const std::exception& ex) {
                FileResult r;
                r.path = it->path().wstring();
                std::string what = ex.what();
                r.error = L"Exception: " + std::wstring(what.begin(), what.end());
                results.push_back(std::move(r));
            }
        }
    } catch (const std::exception& ex) {
        std::cerr << "Traversal failed: " << ex.what() << "\n";
        return 2;
    }

    size_t linkedCount = 0, unlinkedCount = 0, errorCount = 0;
    uint64_t linkedBytes = 0, unlinkedBytes = 0, errorBytes = 0, totalBytes = 0;

    for (const auto& r : results) {
        totalBytes += r.sizeBytes;
        if (!r.error.empty()) {
            errorCount++;
            errorBytes += r.sizeBytes;
        } else if (r.linkCount > 1) {
            linkedCount++;
            linkedBytes += r.sizeBytes;
        } else {
            unlinkedCount++;
            unlinkedBytes += r.sizeBytes;
        }
    }

    std::wcout << L"Total files : " << results.size() << L"\n";
    std::wcout << L"Hard-linked : " << linkedCount << L"\n";
    std::wcout << L"Not linked  : " << unlinkedCount << L"\n";
    std::wcout << L"Errors      : " << errorCount << L"\n\n";

    std::wcout << L"Total size      : " << totalBytes << L" bytes (" << HumanBytes(totalBytes) << L")\n";
    std::wcout << L"Linked size     : " << linkedBytes << L" bytes (" << HumanBytes(linkedBytes) << L")\n";
    std::wcout << L"Unlinked size   : " << unlinkedBytes << L" bytes (" << HumanBytes(unlinkedBytes) << L")\n";
    std::wcout << L"Errored size    : " << errorBytes << L" bytes (" << HumanBytes(errorBytes) << L")\n";

    if (opt.consoleOutput) {
        std::wcout << L"\n=== Per-file results ===\n";
        for (const auto& r : results) {
            if (!MatchesConsoleFilter(r, opt.showMode)) continue;

            std::wcout << L"\nFile: " << r.path << L"\n";
            std::wcout << L"  Size: " << r.sizeBytes << L" bytes (" << HumanBytes(r.sizeBytes) << L")\n";
            std::wcout << L"  LinkCount: " << r.linkCount
                       << L" (" << (r.isHardLinked ? L"HARD-LINKED" : L"NOT HARD-LINKED") << L")\n";

            if (!r.hardlinkPaths.empty()) {
                std::wcout << L"  Hardlink paths:\n";
                for (const auto& hp : r.hardlinkPaths) {
                    std::wcout << L"    - " << hp << L"\n";
                }
            } else {
                std::wcout << L"  Hardlink paths: <unavailable>\n";
            }
        }
    }

    std::wstring stamp = TimestampNow();

    // CSV outputs
    std::wstring allCsv = L"sonarr_hardlink_report_" + stamp + L"_all.csv";
    std::wstring linkedCsv = L"sonarr_hardlink_report_" + stamp + L"_linked.csv";
    std::wstring unlinkedCsv = L"sonarr_hardlink_report_" + stamp + L"_unlinked.csv";
    std::wstring errCsv = L"sonarr_hardlink_report_" + stamp + L"_errors.csv";

    std::wofstream allOut(allCsv), linkedOut(linkedCsv), unlinkedOut(unlinkedCsv), errOut(errCsv);
    if (!allOut || !linkedOut || !unlinkedOut || !errOut) {
        std::wcerr << L"Failed to create one or more CSV files.\n";
        return 3;
    }

    allOut << L"FilePath,SizeBytes,LinkCount,IsHardLinked,HardlinkPaths,Error\n";
    linkedOut << L"FilePath,SizeBytes,LinkCount,HardlinkPaths\n";
    unlinkedOut << L"FilePath,SizeBytes,LinkCount\n";
    errOut << L"FilePath,SizeBytes,Error\n";

    for (const auto& r : results) {
        std::wstring joinedPaths;
        for (size_t i = 0; i < r.hardlinkPaths.size(); ++i) {
            if (i) joinedPaths += L" | ";
            joinedPaths += r.hardlinkPaths[i];
        }

        allOut << EscapeCsv(r.path) << L","
               << r.sizeBytes << L","
               << r.linkCount << L","
               << (r.isHardLinked ? L"true" : L"false") << L","
               << EscapeCsv(joinedPaths) << L","
               << EscapeCsv(r.error) << L"\n";

        if (!r.error.empty()) {
            errOut << EscapeCsv(r.path) << L"," << r.sizeBytes << L"," << EscapeCsv(r.error) << L"\n";
        } else if (r.linkCount > 1) {
            linkedOut << EscapeCsv(r.path) << L"," << r.sizeBytes << L"," << r.linkCount << L"," << EscapeCsv(joinedPaths) << L"\n";
        } else {
            unlinkedOut << EscapeCsv(r.path) << L"," << r.sizeBytes << L"," << r.linkCount << L"\n";
        }
    }

    std::wcout << L"\nCSV reports written:\n"
               << L" - " << allCsv << L"\n"
               << L" - " << linkedCsv << L"\n"
               << L" - " << unlinkedCsv << L"\n"
               << L" - " << errCsv << L"\n";

    // JSON outputs
    if (opt.jsonOutput) {
        std::wstring allJson = L"sonarr_hardlink_report_" + stamp + L"_all.json";
        std::wstring linkedJson = L"sonarr_hardlink_report_" + stamp + L"_linked.json";
        std::wstring unlinkedJson = L"sonarr_hardlink_report_" + stamp + L"_unlinked.json";
        std::wstring errJson = L"sonarr_hardlink_report_" + stamp + L"_errors.json";

        std::wofstream jAll(allJson), jLinked(linkedJson), jUnlinked(unlinkedJson), jErr(errJson);
        if (!jAll || !jLinked || !jUnlinked || !jErr) {
            std::wcerr << L"Failed to create one or more JSON files.\n";
            return 4;
        }

        WriteJsonArray(jAll, results, 0);
        WriteJsonArray(jErr, results, 1);
        WriteJsonArray(jLinked, results, 2);
        WriteJsonArray(jUnlinked, results, 3);

        std::wcout << L"\nJSON reports written:\n"
                   << L" - " << allJson << L"\n"
                   << L" - " << linkedJson << L"\n"
                   << L" - " << unlinkedJson << L"\n"
                   << L" - " << errJson << L"\n";
    }

    return 0;
}