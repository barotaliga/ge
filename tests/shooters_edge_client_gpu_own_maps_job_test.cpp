// The job that makes a player's missing maps beside the game (own_maps_job.hpp), ended while it
// works: `own_maps_stop` comes back with no thread left on the texture grower, keeps only whole
// files, and nothing is begun after it. The program then ends here with the grower's statics freed
// under no one, which the sanitizers watch.
//
// ge:summary Tests the own-maps job stopped at work: whole files only, nothing begun after it
// ge:keywords test own-maps own_maps_stop background job program-exit shutdown
// ge:skill classicenhance testing
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <system_error>
#include <thread>
#include <vector>

#include "check.hpp"
#include "shooters_edge/client/own_maps_job.hpp"
#include "temp_dir.hpp"

namespace cl = shooters_edge::client;
namespace fs = std::filesystem;

namespace {

void set_cache(const std::string& at) {
#ifdef _WIN32
  _putenv_s("GE_CLASSIC_CACHE", at.c_str());
#else
  setenv("GE_CLASSIC_CACHE", at.c_str(), 1);  // NOLINT(concurrency-mt-unsafe): no thread runs yet
#endif
}

// `count` of the player's own pictures, no two alike.
std::vector<ge::brush::MapPicture> own_pictures(size_t count, uint8_t first) {
  std::vector<ge::brush::MapPicture> out(count);
  for (size_t n = 0; n < count; ++n) {
    ge::brush::MapPicture& p = out[n];
    p.name = "wall" + std::to_string(first + n);
    p.own = true;
    p.rgba_width = p.rgba_height = 16;
    p.rgba.assign(size_t{16} * 16 * 4, uint8_t(first + n));
  }
  return out;
}

size_t files_in(const fs::path& root) {
  size_t whole = 0;
  std::error_code none_yet;
  for (const auto& e : fs::recursive_directory_iterator(root, none_yet)) {
    if (!e.is_regular_file()) continue;
    CHECK(e.path().extension() == ".png");  // never a part of one
    ++whole;
  }
  return whole;
}

bool kept_one(const fs::path& root) {
  std::error_code none_yet;
  const fs::directory_iterator at(root / "own-textures", none_yet);
  return !none_yet && at != fs::directory_iterator();
}

}  // namespace

TEST(a_job_stopped_at_work_leaves_whole_files_and_begins_no_more) {
  const fs::path root = fs::temp_directory_path() / "ge_se_own_maps_job_test";
  ge::test::clear_dir(root);
  set_cache(root.string());
  std::vector<ge::brush::MapPicture> pictures = own_pictures(64, 10);
  cl::lay_own_maps(pictures);
  // The threads are on the grower once the first picture is being kept.
  for (int i = 0; i < 6000 && !kept_one(root); ++i)
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  cl::own_maps_stop();
  const size_t made = files_in(root);
  CHECK(made > 0 && made < pictures.size());
  std::vector<ge::brush::MapPicture> later = own_pictures(4, 100);
  cl::lay_own_maps(later);
  cl::own_maps_stop();  // and a second time is no harm
  CHECK(files_in(root) == made);
  fs::remove_all(root);
}
