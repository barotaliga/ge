// A small Quake III set as files (q3_set_fixture.hpp).
//
// ge:summary The fixture set's map, pictures and script written
// ge:keywords q3 fixture q3_set_fixture halls checks script
// ge:skill classic brush
#include "shooters_edge/classic/content/q3_set_fixture.hpp"

#include <string_view>

#include "assets/image.hpp"
#include "assets/tga.hpp"
#include "brush/map.hpp"
#include "brush/write.hpp"
#include "shooters_edge/classic/content/q3_figure_fixture.hpp"

namespace ge::classic::content {

namespace {

// A 32 by 32 board of 8 pixel checks in a colour and its half, as a TGA file.
std::vector<uint8_t> checks(uint8_t r, uint8_t g, uint8_t b) {
  assets::Image img;
  img.width = img.height = 32;
  img.rgba.resize(size_t{32} * 32 * 4);
  for (size_t y = 0; y < 32; ++y) {
    for (size_t x = 0; x < 32; ++x) {
      const bool light = ((x / 8) + (y / 8)) % 2 == 0;
      uint8_t* t = &img.rgba[(y * 32 + x) * 4];
      t[0] = light ? r : uint8_t(r / 2);
      t[1] = light ? g : uint8_t(g / 2);
      t[2] = light ? b : uint8_t(b / 2);
      t[3] = 255;
    }
  }
  return assets::encode_tga(img);
}

}  // namespace

std::vector<std::pair<std::string, std::vector<uint8_t>>> q3_set_fixture(std::string& error) {
  brush::Fixture fixture = brush::sample_fixture();
  for (auto& room : fixture.rooms) {
    room.floor = "floor";
    room.wall = "wall";
    room.ceiling = "glow";
  }
  // The hall's floor is a mirror, so a view through a portal is drawn too.
  fixture.rooms[0].floor = "mirror";
  brush::Entity glass;
  glass.pairs = {{"classname", "misc_portal_surface"}, {"origin", "256 192 0"}};
  fixture.entities.push_back(glass);
  std::vector<uint8_t> map;
  if (!brush::write_bsp(fixture, brush::Family::v46, &map, &error)) return {};
  const std::string_view script =
      "textures/fixture/glow\n{\n\t{\n\t\tmap $lightmap\n\t\trgbGen identity\n\t}\n\t{\n"
      "\t\tmap textures/fixture/wall.tga\n\t\tblendFunc GL_DST_COLOR GL_ZERO\n"
      "\t\trgbGen identity\n\t}\n\t{\n\t\tmap textures/fixture/glow.tga\n"
      "\t\tblendFunc GL_ONE GL_ONE\n\t\trgbGen wave sin 0.5 0.5 0 1\n\t}\n}\n"
      "textures/fixture/mirror\n{\n\tportal\n\t{\n\t\tmap textures/fixture/floor.tga\n"
      "\t\tblendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA\n\t\talphaGen const "
      "0.5\n\t\tdepthWrite\n\t}\n}\n";
  std::vector<std::pair<std::string, std::vector<uint8_t>>> set = {
      {"scripts/own.shader", {script.begin(), script.end()}},
      {std::string("maps/") + kFixtureMap + ".bsp", map},
      {"textures/fixture/floor.tga", checks(150, 150, 160)},
      {"textures/fixture/wall.tga", checks(190, 130, 90)},
      {"textures/fixture/glow.tga", checks(90, 160, 220)}};
  for (auto& file : q3_figure_fixture("sarge", true)) set.push_back(std::move(file));
  for (auto& file : q3_things_fixture()) set.push_back(std::move(file));
  return set;
}

}  // namespace ge::classic::content
