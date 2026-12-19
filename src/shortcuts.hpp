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
    {"Ctrl + V", "Paste text or an image"},
    {"Ctrl + Shift + V", "Paste text or an image"},
    {"Shift + Insert", "Paste text or an image"},
    {"Ctrl + C", "Copy selection, otherwise interrupt"},
    {"?", "Show Codex shortcuts at an empty prompt"},
    {"/", "Browse Codex slash commands"},
    {"Alt + F4", "Close the window"}};
} // namespace cloudcli
