// Run with c++ -std=c++20 -Ithird_party tests/update.cpp -o /tmp/nd-test && /tmp/nd-test
#include "../src/update_install.hpp"
#include <cassert>

namespace fs = std::filesystem;
using namespace updates;

template <typename F> void rejects(F fn) {
  try {
    fn();
  } catch (const std::runtime_error &) {
    return;
  }
  assert(false && "Expected a rejected update");
}

int main() {
  const std::string name = "NeuralDeck-x86_64.AppImage";
  const std::string hash(64, 'a');
  nlohmann::json release = {
      {"tag_name", "v999.0.0"},
      {"assets", {{{"name", name}, {"digest", "sha256:" + hash}, {"size", 3},
                   {"browser_download_url", "https://example.invalid/other"}}}}};
  auto r = evaluate(release);
  auto asset = selectAsset(r, name);
  assert(asset.url == "https://github.com/NeonLightning/NeuralDeck/releases/download/v999.0.0/" + name);
  assert(asset.digest == hash && asset.size == 3);
  rejects([&] { selectAsset(r, "other"); });
  release["assets"][0].erase("digest");
  rejects([&] { selectAsset(evaluate(release), name); });
  release["prerelease"] = true;
  assert(!evaluate(release).newer);
  assert(!evaluate({{"tag_name", version}}).newer);
  assert(!evaluate({{"tag_name", "v999.0.0/invalid"}}).newer);

  State state;
  state.result = r;
  state.installing = true;
  state.finish("Download failed");
  assert(!state.busy() && state.result.newer);
  state.finish("");
  assert(state.installed && !state.result.newer);

  auto dir = fs::temp_directory_path() / ("nd-test-" + std::to_string(std::random_device{}()));
  if (!fs::create_directory(dir)) return 1;
  auto target = dir / "neuraldeck";
  std::ofstream(target) << "old";
  std::ofstream(dir / "config.json") << "private";
  fs::create_directory(dir / "themes");
  std::ofstream(dir / "themes/custom") << "edited";
  fs::path temp;
  {
    Stage stage(target);
    temp = stage.dir;
    rejects([&] { stage.write(asset, "new", "incorrect"); });
    rejects([&] { stage.write(asset, "truncated", hash); });
    assert(fs::is_empty(temp));
    auto folder = temp / "NeuralDeck";
    fs::create_directories(folder / "themes");
    std::ofstream(folder / "neuraldeck") << "new";
    std::ofstream(folder / "config.json") << "default";
    std::ofstream(folder / "themes/custom") << "default";
    std::ofstream(folder / "themes/extra") << "extra";
    stage.unpacked("neuraldeck");
    stage.install();
  }
  auto read = [](fs::path file) {
    std::string value;
    std::ifstream(file) >> value;
    return value;
  };
  assert(!fs::exists(temp) && read(target) == "new");
  assert(read(dir / "config.json") == "private");
  assert(read(dir / "themes/custom") == "edited");
  assert(read(dir / "themes/extra") == "extra");
  fs::remove_all(dir);
}
