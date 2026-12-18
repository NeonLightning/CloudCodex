#pragma once
#include <nlohmann/json.hpp>
#include <string>
namespace providers {
enum Id { Cloud, Hermes, Copilot, Count };
inline bool deviceCode = false;
inline Id current = Cloud;
inline bool local() { return current != Cloud; }
inline bool copilot() { return current == Copilot; }
inline const char *name() {
  return copilot() ? "Copilot" : local() ? "Hermes" : "Codex";
}
inline const char *key() {
  return copilot() ? "copilot" : local() ? "hermes" : "codex";
}
inline Id next(bool hermes, bool github) {
  for (int i = 1; i <= Count; ++i) {
    auto p = Id((current + i) % Count);
    if (p == Cloud || (p == Hermes && hermes) || (p == Copilot && github))
      return p;
  }
  return current;
}
inline constexpr char copilotSql[] = R"(
 SELECT id, COALESCE(NULLIF(summary,''),id), COALESCE(cwd,''), 0
 FROM sessions WHERE id IS NOT NULL AND id <> ''
 ORDER BY updated_at DESC, id DESC LIMIT 1000)";
inline nlohmann::json commands(bool skills) {
  if (skills)
    return nlohmann::json::array({{"/skills", "Manage Copilot skills"},
                                  {"/agent", "Choose an agent"},
                                  {"/mcp", "Manage MCP servers"}});
  return nlohmann::json::array({{"/help", "Show Copilot commands"},
                                {"/login", "Sign in to GitHub"},
                                {"/logout", "Sign out of GitHub"},
                                {"/user", "Manage GitHub accounts"},
                                {"/resume", "Resume a session"},
                                {"/model", "Select a model"},
                                {"/new", "Start a session"},
                                {"/usage", "Show usage"},
                                {"/compact", "Summarize context"},
                                {"/diff", "Review changes"}});
}
} // namespace providers
