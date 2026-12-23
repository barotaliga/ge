// The picture in a save (games/shooters_edge/classic/content/save_picture.hpp): put in after the
// save was written, every chunk of the save kept; put in again it takes the first one's place; a
// save that is not there, or not the engine's file, is left alone.
//
// ge:summary Tests: a save's own picture put in, replaced and read back, the save's chunks kept
// ge:keywords test save-picture add_save_picture read_save_picture save_stamp
// ge:skill classic save testing
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "check.hpp"
#include "save/file.hpp"
#include "shooters_edge/classic/content/save_picture.hpp"
#include "temp_dir.hpp"

namespace cc = ge::classic::content;

namespace {

std::string fresh_folder(const char* name) {
  const std::filesystem::path dir = std::filesystem::temp_directory_path() / name;
  ge::test::clear_dir(dir);
  std::filesystem::create_directories(dir);
  return dir.string();
}

std::vector<uint8_t> frame(int width, int height, uint8_t shade) {
  std::vector<uint8_t> rgba(static_cast<size_t>(width * height * 4), 255);
  for (size_t i = 0; i < rgba.size(); i += 4) rgba[i] = rgba[i + 1] = rgba[i + 2] = shade;
  return rgba;
}

constexpr uint32_t kLevel = ge::save::tag("LEVL");

}  // namespace

TEST(a_save_takes_the_picture_of_its_moment_and_keeps_what_it_held) {
  const std::string root = fresh_folder("se_save_picture");
  cc::SearchPath at;
  at.own = root;
  std::string error;
  std::vector<uint8_t> bytes;
  ge::save::Meta meta;
  meta.title = "the outer base";
  ge::save::FileWriter w(bytes, meta);
  const std::vector<uint8_t> held = {1, 2, 3, 4, 5};
  w.chunk(kLevel, 2, 7).raw(held.data(), held.size());
  CHECK_MSG(w.finish(&error), error);
  CHECK_MSG(cc::write_save(at, "s1", bytes, error), error);

  ge::assets::Image got;
  CHECK(!cc::read_save_picture(at, "s1", got));  // none yet
  const std::string first = cc::save_stamp(at, "s1");
  CHECK(!first.empty() && cc::save_stamp(at, "s2").empty());
  for (const uint8_t shade : {uint8_t{40}, uint8_t{200}}) {  // the second takes the first's place
    CHECK_MSG(cc::add_save_picture(at, "s1", 640, 400, frame(640, 400, shade), error), error);
    CHECK(cc::read_save_picture(at, "s1", got));
    CHECK(got.width > 0 && got.width < 640 && got.width * 400 == got.height * 640);
    CHECK(got.rgba.size() == static_cast<size_t>(got.width * got.height * 4) &&
          got.rgba[0] == shade && got.rgba[3] == 255);
  }
  CHECK(cc::save_stamp(at, "s1") != first);

  std::vector<uint8_t> back, chunk(held.size());
  CHECK_MSG(cc::read_save(at, "s1", back, error), error);
  ge::save::FileReader r;
  CHECK(r.open(back, "s1") && r.meta().title == "the outer base");
  const ge::save::ChunkInfo* level = r.find(kLevel, 2);
  CHECK(level != nullptr && level->version == 7);
  if (level != nullptr) r.reader(*level).raw(chunk.data(), chunk.size());
  CHECK(chunk == held);
}

TEST(a_save_that_is_gone_or_not_ours_is_left_alone) {
  const std::string root = fresh_folder("se_save_picture_none");
  cc::SearchPath at;
  at.own = root;
  std::string error;
  CHECK(cc::add_save_picture(at, "gone", 8, 8, frame(8, 8, 9), error) && error.empty());
  CHECK(cc::save_stamp(at, "gone").empty());
  const std::vector<uint8_t> text = {'5', '\n', 'x'};
  CHECK_MSG(cc::write_save(at, "text", text, error), error);
  CHECK(cc::add_save_picture(at, "text", 8, 8, frame(8, 8, 9), error));
  std::vector<uint8_t> back;
  CHECK(cc::read_save(at, "text", back, error) && back == text);
}
