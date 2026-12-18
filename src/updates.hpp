#pragma once
#include <array>
#include <charconv>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <string_view>

namespace updates {
// Keep this in sync with the release tag and Windows manifest.
inline constexpr char version[] = "1.0.0";
inline constexpr char api[] =
    "https://api.github.com/repos/NeonLightning/CloudCodex/releases/latest";
inline constexpr char page[] =
    "https://github.com/NeonLightning/CloudCodex/releases/latest";
inline constexpr char preference[] = "check_updates_on_start";
inline bool enabled(const nlohmann::json &config) {
  return config.contains(preference) && config.at(preference) == true;
}

using Version = std::array<unsigned, 3>;
inline std::optional<Version> parse(std::string_view tag) {
  if (tag.starts_with('v') || tag.starts_with('V'))
    tag.remove_prefix(1);
  Version parts{};
  for (unsigned i = 0; i < parts.size(); ++i) {
    auto end = tag.data() + tag.size();
    auto [p, error] = std::from_chars(tag.data(), end, parts[i]);
    if (error != std::errc{} || (tag.front() == '0' && p - tag.data() > 1))
      return {};
    if (p == end)
      return i ? std::optional<Version>(parts) : std::nullopt;
    if (*p != '.')
      return {};
    tag.remove_prefix(p - tag.data() + 1);
  }
  return {};
}

struct Result {
  std::string message = "Could not check for updates. Try again later.";
  bool newer = false;
};

inline Result evaluate(const nlohmann::json &release) {
  if (!release.contains("tag_name") || !release["tag_name"].is_string() ||
      release.value("draft", false) || release.value("prerelease", false))
    return {};
  auto tag = release["tag_name"].get<std::string>();
  auto latest = parse(tag), current = parse(version);
  if (!latest || !current)
    return {};
  if (*latest > *current)
    return {"Update available: " + tag, true};
  return {"Up to date", false};
}

struct State {
  bool checking = false;
  Result result{""};
  std::string label() const {
    std::string text = std::string("CloudCodex ") + version;
    if (checking)
      return text + "   /   Checking...";
    return result.message.empty() ? text : text + "   /   " + result.message;
  }
};
} // namespace updates
