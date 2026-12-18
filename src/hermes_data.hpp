#pragma once
#include <nlohmann/json.hpp>
namespace hermes {
// Only local interactive conversations. Leave gateway and ACP history alone.
inline constexpr char sql[] = R"(
    SELECT id, COALESCE(NULLIF(title,''),id), COALESCE(cwd,''), pinned
    FROM sessions WHERE source IN ('local','cli') AND NOT hidden AND NOT archived
      AND message_count > 0
    ORDER BY pinned DESC, COALESCE(last_activity_at, started_at) DESC, id DESC
    LIMIT 1000)";
inline nlohmann::json commands(bool skills) {
  if (skills)
    return nlohmann::json::array(
        {{"/skills", "Find and manage installed Hermes skills"},
         {"/help skills", "List available skill commands"},
         {"/tools", "Manage enabled tools"},
         {"/toolsets", "Show tool groups"}});
  return nlohmann::json::array({{"/help", "Show Hermes commands"},
                                {"/login", "Sign in to Nous"},
                                {"/profile", "Show the current Hermes profile"},
                                {"/sessions", "Browse local history"},
                                {"/new", "Start a conversation"},
                                {"/title", "Name this session"},
                                {"/model", "Choose a model"},
                                {"/status", "Inspect the active session"},
                                {"/usage", "Check token usage"},
                                {"/compact", "Summarize context"},
                                {"/retry", "Retry the last message"},
                                {"/undo", "Undo a turn"}});
}
} // namespace hermes
