#include "matcher.h"
#include "utils.h"
#include <windows.h>
#include <wincrypt.h>
#include <fstream>
#include <unordered_map>
#include <sstream>
#pragma comment(lib, "Advapi32.lib")

namespace tvda {

static std::optional<std::string> Sha256Buffer(const std::vector<uint8_t>& data) {
  HCRYPTPROV hProv = 0;
  HCRYPTHASH hHash = 0;
  BYTE hash[32];
  DWORD hashLen = 32;

  if (!CryptAcquireContextW(&hProv, nullptr, nullptr, PROV_RSA_AES, CRYPT_VERIFYCONTEXT)) return std::nullopt;
  if (!CryptCreateHash(hProv, CALG_SHA_256, 0, 0, &hHash)) {
    CryptReleaseContext(hProv, 0);
    return std::nullopt;
  }

  if (!data.empty() && !CryptHashData(hHash, data.data(), static_cast<DWORD>(data.size()), 0)) {
    CryptDestroyHash(hHash);
    CryptReleaseContext(hProv, 0);
    return std::nullopt;
  }

  if (!CryptGetHashParam(hHash, HP_HASHVAL, hash, &hashLen, 0)) {
    CryptDestroyHash(hHash);
    CryptReleaseContext(hProv, 0);
    return std::nullopt;
  }

  CryptDestroyHash(hHash);
  CryptReleaseContext(hProv, 0);

  static const char* hex = "0123456789abcdef";
  std::string out;
  out.reserve(hashLen * 2);
  for (DWORD i = 0; i < hashLen; ++i) {
    out.push_back(hex[(hash[i] >> 4) & 0xF]);
    out.push_back(hex[hash[i] & 0xF]);
  }
  return out;
}

static std::optional<std::string> Sha256FilePartial(const std::filesystem::path& file, uint64_t sizeBytes, size_t chunkBytes = 4 * 1024 * 1024) {
  std::ifstream in(file, std::ios::binary);
  if (!in) return std::nullopt;

  std::vector<uint8_t> combined;
  combined.reserve(chunkBytes * 2 + 8);

  size_t headSize = static_cast<size_t>(std::min<uint64_t>(sizeBytes, chunkBytes));
  std::vector<uint8_t> head(headSize);
  if (headSize > 0) {
    in.read(reinterpret_cast<char*>(head.data()), static_cast<std::streamsize>(headSize));
    if (static_cast<size_t>(in.gcount()) != headSize) return std::nullopt;
    combined.insert(combined.end(), head.begin(), head.end());
  }

  if (sizeBytes > chunkBytes) {
    uint64_t tailStart = sizeBytes - chunkBytes;
    in.clear();
    in.seekg(static_cast<std::streamoff>(tailStart), std::ios::beg);
    if (!in) return std::nullopt;

    size_t tailSize = static_cast<size_t>(std::min<uint64_t>(sizeBytes, chunkBytes));
    std::vector<uint8_t> tail(tailSize);
    in.read(reinterpret_cast<char*>(tail.data()), static_cast<std::streamsize>(tailSize));
    if (static_cast<size_t>(in.gcount()) != tailSize) return std::nullopt;
    combined.insert(combined.end(), tail.begin(), tail.end());
  }

  for (int i = 0; i < 8; ++i) combined.push_back(static_cast<uint8_t>((sizeBytes >> (8 * i)) & 0xFF));
  return Sha256Buffer(combined);
}

static std::optional<std::string> Sha256FileFull(const std::filesystem::path& file) {
  std::ifstream in(file, std::ios::binary);
  if (!in) return std::nullopt;

  HCRYPTPROV hProv = 0;
  HCRYPTHASH hHash = 0;
  BYTE hash[32];
  DWORD hashLen = 32;

  if (!CryptAcquireContextW(&hProv, nullptr, nullptr, PROV_RSA_AES, CRYPT_VERIFYCONTEXT)) return std::nullopt;
  if (!CryptCreateHash(hProv, CALG_SHA_256, 0, 0, &hHash)) {
    CryptReleaseContext(hProv, 0);
    return std::nullopt;
  }

  std::vector<char> buf(1 << 20);
  while (in) {
    in.read(buf.data(), static_cast<std::streamsize>(buf.size()));
    std::streamsize got = in.gcount();
    if (got > 0) {
      if (!CryptHashData(hHash, reinterpret_cast<const BYTE*>(buf.data()), static_cast<DWORD>(got), 0)) {
        CryptDestroyHash(hHash);
        CryptReleaseContext(hProv, 0);
        return std::nullopt;
      }
    }
  }

  if (!CryptGetHashParam(hHash, HP_HASHVAL, hash, &hashLen, 0)) {
    CryptDestroyHash(hHash);
    CryptReleaseContext(hProv, 0);
    return std::nullopt;
  }

  CryptDestroyHash(hHash);
  CryptReleaseContext(hProv, 0);

  static const char* hex = "0123456789abcdef";
  std::string out;
  out.reserve(hashLen * 2);
  for (DWORD i = 0; i < hashLen; ++i) {
    out.push_back(hex[(hash[i] >> 4) & 0xF]);
    out.push_back(hex[hash[i] & 0xF]);
  }
  return out;
}

static void PopulateActions(std::vector<DuplicatePair>& pairs) {
  for (auto& p : pairs) {
    p.linkableIfMoved = !p.sameDrive;
    p.manualAction = RecommendManualAction(p.sameDrive, /*hasLinkedCopy*/false);
  }
}

static std::vector<DuplicatePair> MatchNameSize(std::vector<FileEntry>& files) {
  std::unordered_map<std::wstring, std::vector<size_t>> groups;
  groups.reserve(files.size());

  for (size_t i = 0; i < files.size(); ++i) {
    std::wstringstream key;
    key << files[i].fileNameLower << L"|" << files[i].sizeBytes;
    groups[key.str()].push_back(i);
  }

  std::vector<DuplicatePair> out;
  for (auto& kv : groups) {
    auto& idxs = kv.second;
    if (idxs.size() < 2) continue;
    for (size_t i = 0; i < idxs.size(); ++i) {
      for (size_t j = i + 1; j < idxs.size(); ++j) {
        DuplicatePair d;
        d.idxA = idxs[i];
        d.idxB = idxs[j];
        d.reason = L"name+size";
        d.sameDrive = IsSameDriveLetter(files[d.idxA].path, files[d.idxB].path);
        out.push_back(d);
      }
    }
  }

  PopulateActions(out);
  return out;
}

static std::vector<DuplicatePair> MatchNameSizePartial(std::vector<FileEntry>& files) {
  std::unordered_map<std::wstring, std::vector<size_t>> groups;
  groups.reserve(files.size());

  for (size_t i = 0; i < files.size(); ++i) {
    std::wstringstream key;
    key << files[i].fileNameLower << L"|" << files[i].sizeBytes;
    groups[key.str()].push_back(i);
  }

  std::vector<DuplicatePair> out;
  for (auto& kv : groups) {
    auto& idxs = kv.second;
    if (idxs.size() < 2) continue;

    std::unordered_map<std::string, std::vector<size_t>> hgroups;
    for (size_t idx : idxs) {
      if (!files[idx].partialHash.has_value()) {
        files[idx].partialHash = Sha256FilePartial(files[idx].path, files[idx].sizeBytes);
      }
      if (files[idx].partialHash.has_value()) {
        hgroups[*files[idx].partialHash].push_back(idx);
      }
    }

    for (auto& hk : hgroups) {
      auto& hidxs = hk.second;
      if (hidxs.size() < 2) continue;
      for (size_t i = 0; i < hidxs.size(); ++i) {
        for (size_t j = i + 1; j < hidxs.size(); ++j) {
          DuplicatePair d;
          d.idxA = hidxs[i];
          d.idxB = hidxs[j];
          d.reason = L"name+size+partialhash";
          d.sameDrive = IsSameDriveLetter(files[d.idxA].path, files[d.idxB].path);
          out.push_back(d);
        }
      }
    }
  }

  PopulateActions(out);
  return out;
}

static std::vector<DuplicatePair> MatchFullHash(std::vector<FileEntry>& files) {
  std::unordered_map<uint64_t, std::vector<size_t>> sizeGroups;
  sizeGroups.reserve(files.size());

  for (size_t i = 0; i < files.size(); ++i) sizeGroups[files[i].sizeBytes].push_back(i);

  std::vector<DuplicatePair> out;
  for (auto& kv : sizeGroups) {
    auto& idxs = kv.second;
    if (idxs.size() < 2) continue;

    std::unordered_map<std::string, std::vector<size_t>> hgroups;
    for (size_t idx : idxs) {
      if (!files[idx].fullHash.has_value()) files[idx].fullHash = Sha256FileFull(files[idx].path);
      if (files[idx].fullHash.has_value()) hgroups[*files[idx].fullHash].push_back(idx);
    }

    for (auto& hk : hgroups) {
      auto& hidxs = hk.second;
      if (hidxs.size() < 2) continue;
      for (size_t i = 0; i < hidxs.size(); ++i) {
        for (size_t j = i + 1; j < hidxs.size(); ++j) {
          DuplicatePair d;
          d.idxA = hidxs[i];
          d.idxB = hidxs[j];
          d.reason = L"size+fullhash";
          d.sameDrive = IsSameDriveLetter(files[d.idxA].path, files[d.idxB].path);
          out.push_back(d);
        }
      }
    }
  }

  PopulateActions(out);
  return out;
}

std::vector<DuplicatePair> FindDuplicatePairs(std::vector<FileEntry>& files, MatchMode mode) {
  switch(mode) {
    case MatchMode::NameSize: return MatchNameSize(files);
    case MatchMode::NameSizePartialHash: return MatchNameSizePartial(files);
    case MatchMode::FullHash: return MatchFullHash(files);
  }
  return MatchNameSizePartial(files);
}

} // namespace tvda