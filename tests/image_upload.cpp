#include "../src/image_upload.hpp"
#include <cassert>

template<typename F> void rejects(F fn) {
  try { fn(); } catch (const std::runtime_error &) { return; }
  assert(false);
}

int main() {
  using namespace cloudcli;
  std::string png = "\x89PNG\r\n\x1a\n----NeuralDeckClipboard";
  png.resize(maxImage / 2);
  ImageUpload small(png);
  assert(small.endpoint == "/api/assets/images");
  assert(small.body.find(png) != std::string::npos);
  assert(!small.contentType.ends_with("----NeuralDeckClipboard"));
  auto response = [](std::string key, std::string path) {
    return nlohmann::json{{key, nlohmann::json::array({{{"path", path}}})}};
  };
  std::string file = "/home/demo/.cloudcli/assets/1-2-clipboard.png";
  assert(small.path(response("images", file)) == file);
  for (auto prefix : {"relative", "/../", "/x\n", "/x;", "/x$"})
    rejects([&] { small.path(response("images", prefix + file)); });
  png.resize(maxImage);
  ImageUpload large(png);
  assert(large.endpoint == "/api/assets/files");
  assert(large.path(response("attachments", file)) == file);
  rejects([&] { ImageUpload invalid(png + "x"); });
  rejects([] { ImageUpload invalid("text"); });
}
