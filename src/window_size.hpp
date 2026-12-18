#pragma once
#include <algorithm>
#include <nlohmann/json.hpp>

struct WindowSize {
  int width, height;
  bool maximized = false;

  void restore(const nlohmann::json &config, int availableWidth, int availableHeight) {
    auto saved = config.find("window");
    if (saved != config.end() && saved->is_object()) {
      auto read = [&](const char *key, int fallback) {
        auto i = saved->find(key);
        return i != saved->end() && i->is_number_integer() && *i >= 100 && *i <= 65535
            ? i->get<int>() : fallback;
      };
      width = read("width", width);
      height = read("height", height);
      maximized = saved->contains("maximized") && (*saved)["maximized"] == true;
    }
    if (availableWidth > 0) width = std::min(width, availableWidth);
    if (availableHeight > 0) height = std::min(height, availableHeight);
  }
  void store(nlohmann::json &config) const {
    config["window"] = {{"width", width}, {"height", height}, {"maximized", maximized}};
  }
};
