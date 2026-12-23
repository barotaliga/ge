// The picture of a save's moment (games/shooters_edge/client/save_shot.hpp), driven as the window's
// frame copy drives it: a save waiting asks for one frame of its map, the copy that comes back goes
// into that save's file, and a save of a map that is gone keeps none.
//
// ge:summary Tests: which frame a save's picture is taken from, and the save it goes into
// ge:keywords test save-shot save-picture saves_due wants due retry write
// ge:skill shooter save testing
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "check.hpp"
#include "save/file.hpp"
#include "shooters_edge/classic/content/save_picture.hpp"
#include "shooters_edge/client/save_shot.hpp"
#include "temp_dir.hpp"

namespace cl = shooters_edge::client;
namespace cc = ge::classic::content;

namespace {

std::string fresh_folder(const char* name) {
  const std::filesystem::path dir = std::filesystem::temp_directory_path() / name;
  ge::test::clear_dir(dir);
  std::filesystem::create_directories(dir);
  return dir.string();
}

void put_save(const cl::SearchPath& at, const std::string& name) {
  std::vector<uint8_t> bytes;
  std::string error;
  ge::save::FileWriter w(bytes, {});
  CHECK_MSG(w.finish(&error) && cc::write_save(at, name, bytes, error), error);
}

bool pictured(const cl::SearchPath& at, const std::string& name) {
  ge::assets::Image image;
  return cc::read_save_picture(at, name, image);
}

}  // namespace

TEST(a_save_waiting_asks_for_one_frame_and_gets_its_picture) {
  cl::SearchPath at;
  at.own = fresh_folder("se_save_shot");
  put_save(at, "s0");
  put_save(at, "s1");
  put_save(at, "old");
  auto listen = std::make_unique<cl::Listen>();
  cl::SaveShot shot(*listen, at);
  CHECK(!shot.wants(true, true) && !shot.due());  // nothing saved

  listen->map = std::make_unique<cl::LoadedMap>();
  listen->map->name = "e1m1";
  listen->saves_due = {{"old", "start"}, {"s0", "e1m1"}};
  CHECK(!shot.wants(true, false) && !shot.due());  // a film is up: it waits
  CHECK(listen->saves_due.size() == 2);
  CHECK(shot.wants(true, true) && shot.due() && !shot.due());
  CHECK(listen->saves_due.empty());
  shot.retry();  // the copy could not be made: the next frame is asked for
  CHECK(shot.wants(true, true) && shot.due());
  CHECK(!shot.wants(true, true));  // one frame only

  const std::vector<uint8_t> rgba(size_t{32} * 20 * 4, 255);
  listen->saves_due = {{"s1", "e1m1"}};  // saved again before the first copy is back
  CHECK(shot.wants(true, true) && shot.due());
  shot.write(32, 20, rgba);
  CHECK(pictured(at, "s0") && !pictured(at, "s1") && !pictured(at, "old"));
  shot.write(32, 20, rgba);
  CHECK(pictured(at, "s1") && shot.poll().empty());

  put_save(at, "save0");  // an autosave: its picture once the arrival has faded
  listen->saves_due = {{"save0", "e1m1", 0.25}};
  CHECK(!shot.wants(true, true, 5) && !shot.due());  // the frame a level's load ends in
  CHECK(!shot.wants(true, false, 0.1) &&
        !shot.wants(true, true, 0.1));  // only what is played counts
  CHECK(shot.wants(true, true, 0.1) && shot.due() && listen->saves_due.empty());
  shot.write(32, 20, rgba);
  CHECK(pictured(at, "save0"));

  // A game without pictures beside its saves: the save waiting is let go, its file left as it is.
  put_save(at, "s0");
  listen->saves_due = {{"s0", "e1m1"}};
  CHECK(!shot.wants(false, true) && !shot.due() && listen->saves_due.empty());
  CHECK(!shot.wants(true, true) && !pictured(at, "s0"));
}
