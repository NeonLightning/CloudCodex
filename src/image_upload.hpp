#pragma once
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <string>
#include <string_view>
#include <random>

namespace cloudcli {
inline constexpr size_t maxImage = 10 * 1024 * 1024;
struct ImageUpload {
  std::string endpoint, contentType, body, records;

  explicit ImageUpload(const std::string &png) {
    if (png.size() > maxImage)
      throw std::runtime_error("Clipboard PNG exceeds 10 MiB.");
    if (!png.starts_with("\x89PNG\r\n\x1a\n"))
      throw std::runtime_error("Invalid clipboard image.");
    // CloudCLI's image route accepts 5 MiB, its attachment route 10 MiB.
    bool large = png.size() > maxImage / 2;
    std::string field = large ? "files" : "images";
    records = large ? "attachments" : "images";
    endpoint = "/api/assets/" + field;
    std::string boundary = "----NeuralDeckClipboard";
    if (png.find(boundary) != png.npos) {
      std::random_device random;
      do {
        boundary = "----NeuralDeck" + std::to_string(random()) + std::to_string(random());
      } while (png.find(boundary) != png.npos);
    }
    contentType = "multipart/form-data; boundary=" + boundary;
    body = "--" + boundary + "\r\nContent-Disposition: form-data; name=\"" +
           field + "\"; filename=\"clipboard.png\"\r\nContent-Type: image/png\r\n\r\n";
    body += png;
    body += "\r\n--" + boundary + "--\r\n";
  }

  std::string path(const nlohmann::json &response) const {
    auto value = response.at(records).at(0).at("path").get<std::string>();
    // Only a CloudCLI asset path may cross into the interactive terminal.
    if (value.size() > 4096 || !value.ends_with("-clipboard.png") ||
        value.find("/.cloudcli/assets/") == value.npos ||
        value.find("/../") != value.npos ||
        !(value.starts_with('/') || (value.size() > 2 && value.substr(1, 2) == ":/")))
      throw std::runtime_error("Unexpected upload path.");
    for (unsigned char c : value)
      if (c < 32 || c == 127 || std::string_view(";&|\x60$<>\"'\\").find(c) != value.npos)
        throw std::runtime_error("Invalid upload path.");
    return value;
  }
};
} // namespace cloudcli
