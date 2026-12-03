// The skin file (genres/morph/skin_file.hpp): pairs of a surface's name and its material read
// word by word (lower-case names, tags passed over, comments left out, quotes kept whole), a
// comma that belongs to the word it touches, and the material a surface is drawn with: the
// skin's first pair naming it, the default when the skin names others only, the surface's own
// list by the skin number when there is no skin.
//
// ge:summary Tests the skin file's words and pairs and the pick of a surface's material
// ge:keywords test morph skin skin-file read_skin_file surface_material tag comment quote
// ge:skill morph testing
#include <string>

#include "check.hpp"
#include "morph/skin_file.hpp"

namespace mo = ge::morph;

TEST(a_skin_file_reads_as_pairs_and_passes_over_tags) {
  const mo::SkinFile skin = mo::read_skin_file(
      "// a figure's default look\n"
      "H_Head,models/players/sample/head.tga\r\n"
      "tag_head,\n"
      "u_torso,models/players/sample/Body.tga /* the body */\n"
      "tag_weapon,\n"
      "\"l legs\",\"models/players/sample/two words\"\n");
  CHECK(skin.pairs.size() == 3);
  CHECK(skin.pairs[0].surface == "h_head" &&
        skin.pairs[0].material == "models/players/sample/head.tga");
  CHECK(skin.pairs[1].surface == "u_torso" &&
        skin.pairs[1].material == "models/players/sample/Body.tga");
  CHECK(skin.pairs[2].surface == "l legs" &&
        skin.pairs[2].material == "models/players/sample/two words");
  CHECK(mo::read_skin_file("").pairs.empty());
  CHECK(mo::read_skin_file("  // nothing\n tag_torso,\n").pairs.empty());
}

TEST(a_comma_belongs_to_the_word_it_touches) {
  // Nothing after the comma: the next line's first word is taken as the material, and the word
  // after it begins at its comma.
  const mo::SkinFile skin = mo::read_skin_file("h_head,\nu_torso,models/body\n");
  CHECK(skin.pairs.size() == 2);
  CHECK(skin.pairs[0].surface == "h_head" && skin.pairs[0].material == "u_torso");
  CHECK(skin.pairs[1].surface == ",models/body" && skin.pairs[1].material.empty());
  // A name of 63 characters at most; a bare word of 1024 or more reads as nothing and ends it.
  const mo::SkinFile cut = mo::read_skin_file(std::string(80, 'A') + ",m\n");
  CHECK(cut.pairs.size() == 1 && cut.pairs[0].surface == std::string(63, 'a'));
  CHECK(mo::read_skin_file("a,b\n" + std::string(1024, 'x') + ",m\nc,d\n").pairs.size() == 1);
}

TEST(a_surface_is_drawn_with_its_skins_pair_or_its_own_list) {
  mo::Surface head;
  head.name = "h_head";
  head.materials = {"models/a", "models/b", "models/c"};
  mo::Surface bare;
  bare.name = "u_torso";
  const mo::SkinFile skin = mo::read_skin_file("h_head,models/red\nh_head,models/blue\n");
  CHECK(mo::surface_material(head, &skin, 2) == "models/red");
  CHECK(mo::surface_material(bare, &skin, 0).empty());  // the skin names others only
  // No skin, or one of no pairs: the surface's own, by the skin number, wrapped.
  const mo::SkinFile none;
  CHECK(mo::surface_material(head, nullptr, 0) == "models/a");
  CHECK(mo::surface_material(head, &none, 4) == "models/b");
  CHECK(mo::surface_material(head, nullptr, -1) == "models/c");
  CHECK(mo::surface_material(bare, nullptr, 3).empty());
}
