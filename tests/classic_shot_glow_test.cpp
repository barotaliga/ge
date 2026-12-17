// A missile named by a glow material (games/shooters_edge/classic/shot_glow.hpp): a name with no
// kind is a material; one whose first stage adds is drawn as that stage's picture, turned as the
// stage turns it; one that does not add, or that no script names, is no glow.
//
// ge:summary Tests a missile named by a glow material read as its picture and turn
// ge:keywords test shot_glow names_material plasma-ball glow material additive
// ge:skill classic testing
#include <cstdint>
#include <string>
#include <vector>

#include "assets/image.hpp"
#include "assets/tga.hpp"
#include "check.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/materials.hpp"
#include "shooters_edge/classic/shot_glow.hpp"
#include "vfs/zip.hpp"

namespace ct = ge::classic::content;

namespace {

std::vector<uint8_t> text(const std::string& s) { return {s.begin(), s.end()}; }

ct::SearchPath files() {
  const ge::assets::Image glow{4, 2, std::vector<uint8_t>(size_t{32}, 120)};
  const std::string script =
      "sprites/ball\n{\n\tcull disable\n\t{\n\t\tclampmap sprites/balla.tga\n"
      "\t\tblendfunc GL_ONE GL_ONE\n\t\ttcMod rotate 931\n\t}\n}\n"
      "sprites/solid\n{\n\t{\n\t\tmap sprites/balla.tga\n\t}\n}\n";
  const std::vector<std::pair<std::string, std::vector<uint8_t>>> in = {
      {"scripts/sprites.shader", text(script)},
      {"sprites/balla.tga", ge::assets::encode_tga(glow)}};
  ct::SearchPath f;
  std::string error;
  CHECK_MSG(ct::add_archive(f, "pak0.pk3", ge::vfs::write_stored_zip(in), error), error);
  return f;
}

}  // namespace

TEST(a_name_with_no_kind_is_a_material) {
  CHECK(ge::classic::names_material("sprites/plasma1"));
  CHECK(!ge::classic::names_material("models/ammo/rocket/rocket.md3"));
  CHECK(!ge::classic::names_material("progs/s_spike.mdl"));
  CHECK(!ge::classic::names_material("sprites/"));
}

TEST(an_adding_material_is_its_picture_turned_as_it_turns) {
  const ct::SearchPath f = files();
  const ct::MaterialSet set = ct::open_materials(f);
  const auto glow = ge::classic::shot_glow(f, set.book, "sprites/ball");
  CHECK(glow.has_value());
  if (!glow) return;
  CHECK(glow->picture.width == 4 && glow->picture.height == 2);
  CHECK(glow->spin == 931);
}

TEST(a_material_that_hides_what_is_behind_or_none_is_no_glow) {
  const ct::SearchPath f = files();
  const ct::MaterialSet set = ct::open_materials(f);
  CHECK(!ge::classic::shot_glow(f, set.book, "sprites/solid"));
  CHECK(!ge::classic::shot_glow(f, set.book, "sprites/unknown"));
}
