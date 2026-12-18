#pragma once
#include <chrono>
#include <cstdio>
#include <ctime>
#include <nlohmann/json.hpp>
#include <string>

namespace unread {
using Json = nlohmann::json;
inline constexpr auto key = "session_reads";
inline std::string active;

// Recent sessions use SQLite UTC, pinned sessions use ISO UTC.
inline std::string timestamp(std::string s) {
  if (s.size() < 19 || (s[10] != ' ' && s[10] != 'T'))
    return {};
  s[10] = 'T';
  if (s.back() == 'Z')
    s.pop_back();
  if (s.size() == 19)
    s += '.';
  s.resize(23, '0');
  return s;
}
inline std::string now() {
  using namespace std::chrono;
  auto time = floor<milliseconds>(system_clock::now());
  auto secondsPart = floor<seconds>(time);
  auto t = system_clock::to_time_t(secondsPart);
  std::tm utc{};
#ifdef _WIN32
  gmtime_s(&utc, &t);
#else
  gmtime_r(&t, &utc);
#endif
  char buf[32];
  std::strftime(buf, sizeof buf, "%Y-%m-%dT%H:%M:%S", &utc);
  std::snprintf(buf + 19, sizeof buf - 19, ".%03d",
                int((time - secondsPart).count()));
  return buf;
}
inline bool initialize(Json &config) {
  if (config.contains(key))
    return false;
  config[key] = {{"since", now()}, {"seen", Json::object()}};
  return true;
}
inline bool marked(const Json &config, const std::string &id,
                   const std::string &activity) {
  if (id.empty() || id == active || !config.contains(key))
    return false;
  const auto &state = config.at(key);
  return timestamp(activity) >
         state.at("seen").value(id, state.at("since").get<std::string>());
}
// Record the end of viewing as well as the start, so replies displayed
// while connected stay read when the user switches terminals.
inline bool viewing(Json &config, const std::string &id) {
  if (active == id)
    return false;
  bool changed = config.contains(key);
  if (changed) {
    auto &seen = config[key]["seen"];
    auto at = now();
    if (!active.empty())
      seen[active] = at;
    if (!id.empty())
      seen[id] = at;
  }
  active = id;
  return changed;
}
} // namespace unread
