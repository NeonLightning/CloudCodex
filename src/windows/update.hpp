#pragma once
#include "../update_install.hpp"
#include "transport.hpp"

namespace updates {
inline string sha256(const string &data) {
  BYTE hash[32];
  DWORD size = sizeof hash;
  check(CryptHashCertificate2(L"SHA256", 0, nullptr,
        reinterpret_cast<const BYTE *>(data.data()), DWORD(data.size()), hash, &size)
        && size == sizeof hash, "Cannot verify update.");
  constexpr char hex[] = "0123456789abcdef";
  string digest;
  for (auto byte : hash) {
    digest += hex[byte >> 4];
    digest += hex[byte & 15];
  }
  return digest;
}

inline void extract(const fs::path &dir) {
  wchar_t system[MAX_PATH];
  auto n = GetSystemDirectoryW(system, MAX_PATH);
  check(n && n < MAX_PATH, "Cannot find Windows tools.");
  auto exe = fs::path(system) / L"tar.exe";
  wstring args = L"tar.exe -xf package NeuralDeck/neuraldeck.exe NeuralDeck/themes";
  STARTUPINFOW startup{sizeof(STARTUPINFOW)};
  PROCESS_INFORMATION proc{};
  check(CreateProcessW(exe.c_str(), args.data(), nullptr, nullptr, FALSE,
                       CREATE_NO_WINDOW, nullptr, dir.c_str(), &startup, &proc),
        "Windows tar unavailable. Use View release.");
  CloseHandle(proc.hThread);
  WaitForSingleObject(proc.hProcess, INFINITE);
  DWORD code = 1;
  GetExitCodeProcess(proc.hProcess, &code);
  CloseHandle(proc.hProcess);
  check(code == 0, "Cannot extract update. Use View release.");
}

inline shared_ptr<Stage> prepare(const Result &result) {
#ifndef _WIN64
  throw runtime_error("No 32-bit release. Use View release.");
#endif
  auto asset = selectAsset(result, "NeuralDeck-windows-x64.7z");
  wchar_t path[32768];
  auto n = GetModuleFileNameW(nullptr, path, 32768);
  check(n && n < 32768, "Cannot locate NeuralDeck.");
  auto stage = make_shared<Stage>(path);
  string data;
  try {
    data = Request(asset.url, "", "GET", "", false, true).bytes(asset.size);
  } catch (...) {
    throw runtime_error("Download failed. Try again.");
  }
  stage->write(asset, data, sha256(data));
  extract(stage->dir);
  stage->unpacked("neuraldeck.exe");
  return stage;
}
} // namespace updates
