#pragma once
#include "updates.hpp"
#include <filesystem>
#include <fstream>
#include <random>

namespace updates {
namespace fs = std::filesystem;
struct Asset {
  std::string url, digest;
  size_t size;
};

inline Asset selectAsset(const Result &result, const std::string &name) {
  if (result.newer && parse(result.tag) > parse(version)) {
    for (const auto &item : result.assets) {
      if (!item.is_object() || item.value("name", "") != name)
        continue;
      auto hash = item.value("digest", "");
      auto size = item.value("size", 0ULL);
      if (hash.starts_with("sha256:") && hash.size() == 71 &&
          size && size <= 128 * 1024 * 1024)
        return {"https://github.com/NeonLightning/NeuralDeck/releases/download/" +
                result.tag + "/" + name, hash.substr(7), size_t(size)};
    }
  }
  throw std::runtime_error("No verified package. Use View release.");
}

// Stage beside the executable so the final rename stays on the same filesystem.
struct Stage {
  fs::path target, dir, next;
  Stage(const Stage &) = delete;
  explicit Stage(fs::path path) : target(std::move(path)) {
    if (target.empty() || !fs::is_regular_file(fs::symlink_status(target)))
      throw std::runtime_error("Unsupported install. Use View release.");
    dir = target.parent_path() / (".neuraldeck-update-" + std::to_string(std::random_device{}()));
    if (!fs::create_directory(dir))
      throw std::runtime_error("Cannot create update folder.");
  }
  ~Stage() {
    std::error_code ec;
    if (!dir.empty()) fs::remove_all(dir, ec);
  }
  void write(const Asset &asset, const std::string &data, const std::string &hash) {
    if (data.size() != asset.size || hash != asset.digest)
      throw std::runtime_error("Update checksum mismatch.");
    next = dir / "package";
    std::ofstream out(next, std::ios::binary);
    out.write(data.data(), data.size());
    out.close();
    if (!out) throw std::runtime_error("Cannot save update.");
  }
  void unpacked(const char *exe) {
    auto folder = dir / "NeuralDeck";
    next = folder / exe;
    if (!fs::is_regular_file(fs::symlink_status(next)) || !fs::file_size(next))
      throw std::runtime_error("Incomplete update package.");
    // Keep edited themes and user files. Never copy the packaged config.
    if (fs::is_symlink(target.parent_path() / "themes"))
      throw std::runtime_error("Linked themes require a manual update.");
    fs::create_directory(target.parent_path() / "themes");
    for (const auto &entry : fs::recursive_directory_iterator(folder / "themes")) {
      auto dest = target.parent_path() / entry.path().lexically_relative(folder);
      if (fs::is_symlink(entry) || fs::is_symlink(dest))
        throw std::runtime_error("Linked theme files require a manual update.");
      if (entry.is_directory()) fs::create_directory(dest);
      else if (entry.is_regular_file())
        fs::copy_file(entry, dest, fs::copy_options::skip_existing);
    }
  }
  void install() {
#ifdef _WIN32
    // A running Windows executable can be renamed but not overwritten.
    auto previous = target.parent_path() / L".neuraldeck-previous.exe";
    if (fs::exists(previous))
      throw std::runtime_error("Close other copies and restart NeuralDeck.");
    fs::rename(target, previous);
    try {
      fs::rename(next, target);
    } catch (...) {
      fs::rename(previous, target);
      throw;
    }
#else
    fs::permissions(next, fs::status(target).permissions() & fs::perms::all);
    fs::rename(next, target);
#endif
  }
};
} // namespace updates
