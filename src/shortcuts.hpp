#pragma once
namespace cloudcli {
struct Shortcut {
  const char *key, *action;
};
inline constexpr Shortcut shortcuts[] = {
    {"F1", "Browse commands and skills"},
    {"F2", "Show sessions and focus search"},
    {"F3", "Focus the terminal"},
    {"F4", "Preview and choose a theme"},
    {"F5", "Refresh sessions"},
    {"F6", "Open account settings"},
    {"F7", "Write a local draft"},
    {"Enter", "Open a selected session or paste a draft"},
    {"Esc", "Close the current dialog"},
    {"Ctrl + Shift + C", "Copy selected terminal text"},
    {"Ctrl + V", "Paste into the terminal"},
    {"Ctrl + Shift + V", "Paste into the terminal"},
    {"Shift + Insert", "Paste into the terminal"},
    {"Ctrl + C", "Interrupt the running command"},
    {"?", "Show Codex shortcuts at an empty prompt"},
    {"/", "Browse Codex slash commands"},
    {"Alt + F4", "Close the window"}};
} // namespace cloudcli
