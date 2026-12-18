#pragma once
#include "client.hpp"
#include "update_install.hpp"

namespace updates {
inline std::string download(const Asset &asset) {
  g_autoptr(SoupSession) session = soup_session_new();
  soup_session_set_timeout(session, 60);
  soup_session_set_user_agent(session, "NeuralDeck");
  g_autoptr(SoupMessage) msg = soup_message_new("GET", asset.url.c_str());
  g_autoptr(GInputStream) stream = soup_session_send(session, msg, nullptr, nullptr);
  if (!stream || soup_message_get_status(msg) != SOUP_STATUS_OK)
    throw std::runtime_error("Download failed. Try again.");
  std::string body;
  char buffer[65536];
  for (;;) {
    auto n = g_input_stream_read(stream, buffer, sizeof buffer, nullptr, nullptr);
    if (n < 0 || body.size() + n > asset.size)
      throw std::runtime_error("Download interrupted. Try again.");
    if (!n) return body;
    body.append(buffer, n);
  }
}

inline std::unique_ptr<Stage> prepare(const Result &result) {
#ifdef NEURALDECK_APPIMAGE
  auto image = getenv("APPIMAGE");
  auto stage = std::make_unique<Stage>(image ? image : "");
  auto asset = selectAsset(result, "NeuralDeck-x86_64.AppImage");
#else
  if (!getenv("NEURALDECK_APPDIR"))
    throw std::runtime_error("Source build. Use View release.");
  auto stage = std::make_unique<Stage>(homeDir / "neuraldeck");
  bool compact = fs::exists(fs::canonical("/proc/self/exe").parent_path() / "compact");
  auto asset = selectAsset(result, compact ? "NeuralDeck-linux-x86_64-compact.tar.xz"
                                           : "NeuralDeck-linux-x86_64.tar.gz");
#endif
  auto body = download(asset);
  g_autofree auto hash = g_compute_checksum_for_data(
      G_CHECKSUM_SHA256, reinterpret_cast<const guchar *>(body.data()), body.size());
  stage->write(asset, body, hash);
#ifndef NEURALDECK_APPIMAGE
  g_autoptr(GSubprocessLauncher) launcher = g_subprocess_launcher_new(G_SUBPROCESS_FLAGS_NONE);
  for (auto key : {"TAR_OPTIONS", "LD_LIBRARY_PATH", "XZ_OPT", "XZ_DEFAULTS", "GZIP"})
    g_subprocess_launcher_unsetenv(launcher, key);
  g_subprocess_launcher_setenv(launcher, "PATH", "/usr/bin:/bin", true);
  g_autoptr(GSubprocess) child = g_subprocess_launcher_spawn(
      launcher, nullptr, "/usr/bin/tar", "-xf", stage->next.c_str(), "-C",
      stage->dir.c_str(), "NeuralDeck/neuraldeck", "NeuralDeck/themes", nullptr);
  if (!child || !g_subprocess_wait_check(child, nullptr, nullptr))
    throw std::runtime_error("Cannot extract update. Use View release.");
  stage->unpacked("neuraldeck");
#endif
  return stage;
}
} // namespace updates
