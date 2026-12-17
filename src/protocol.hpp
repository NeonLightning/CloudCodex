#pragma once
#include <nlohmann/json.hpp>
#include <string>
namespace cloudcli {
inline nlohmann::json initialize(const std::string &project,
                                 const std::string &sid, bool plain,
                                 bool restart, int cols, int rows, bool light) {
  return {
      {"type", "init"},
      {"projectPath", project},
      {"sessionId", sid.empty() ? (plain ? "plain-shell" : "new-codex") : sid},
      {"hasSession", !sid.empty() && !plain},
      {"provider", plain ? "plain-shell" : "codex"},
      {"isPlainShell", plain},
      {"initialCommand", plain ? "exec bash -l" : ""},
      {"cols", cols},
      {"rows", rows},
      {"colorScheme", light ? "light" : "dark"},
      {"forceRestart", restart}};
}
} // namespace cloudcli
