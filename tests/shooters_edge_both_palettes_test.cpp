// The palettes of both paletted games (shooters_edge/client/remix/both_palettes.hpp).
//
// ge:summary A remix's files give each game's sprites and specks their own palette
// ge:summary one game's files give its own alone
// ge:keywords both-palettes palette remix sprite test
// ge:skill render classic
#include "shooters_edge/client/remix/both_palettes.hpp"

#include <string>
#include <utility>
#include <vector>

#include "check.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "vfs/pak.hpp"

namespace cl = shooters_edge::client;

namespace {

// Files holding Quake's palette (all 1s) and, asked for, Quake II's (all 2s, at a picture's end).
cl::SearchPath files_of(bool second) {
  std::vector<uint8_t> picture(128 + 769, 2);
  picture[0] = 10;
  picture[128] = 0x0C;
  std::vector<std::pair<std::string, std::vector<uint8_t>>> list = {
      {"gfx/palette.lmp", std::vector<uint8_t>(768, 1)}};
  if (second) list.push_back({"pics/colormap.pcx", picture});
  std::vector<uint8_t> pak;
  std::string error;
  CHECK(ge::vfs::write_pak(list, &pak, &error));
  cl::SearchPath files;
  CHECK_MSG(cl::add_archive(files, "pak0.pak", std::move(pak), error), error);
  return files;
}

}  // namespace

TEST(each_games_sprites_are_painted_by_its_own_palette) {
  const std::vector<uint8_t> played(768, 9);
  const cl::BothPalettes both = cl::read_both_palettes(files_of(true));
  CHECK(both.of_sprite("progs/s_explod.spr", played)[0] == 1);
  CHECK(both.of_sprite("sprites/s_explod.sp2", played)[0] == 2);
  CHECK(both.of_sprite("textures/glow", played)[0] == 9);
  // One game's files: its own by its palette, the rest the played game's (which may have none).
  const cl::BothPalettes one = cl::read_both_palettes(files_of(false));
  CHECK(!one.first.empty() && one.second.empty());
  CHECK(one.of_sprite("progs/s_explod.spr", played)[0] == 1);
  CHECK(one.of_sprite("sprites/s_explod.sp2", played)[0] == 9);
}
