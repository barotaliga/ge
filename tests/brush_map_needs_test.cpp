// WHAT A MAP NEEDS: the files a map's entities name under the sound keys and under any key by
// their endings, the world's music and sky box, a 38 map's wall textures, the files beside the
// map; players' own voices, inline models, the map itself and values that are no paths left out;
// each need once and in a fixed order.
//
// ge:summary Test: map_needs over entities' sounds and models, sky sides, wal textures, beside
// ge:keywords test brush map-needs map_needs entities sky wal lit map-pack
// ge:skill brush testing
#include <string>
#include <vector>

#include "brush/map_needs.hpp"
#include "check.hpp"

namespace {

namespace brush = ge::brush;

brush::Entity entity(std::vector<std::pair<std::string, std::string>> pairs) {
  brush::Entity e;
  e.pairs = std::move(pairs);
  return e;
}

const brush::MapNeed* named(const std::vector<brush::MapNeed>& needs, const std::string& first) {
  for (const brush::MapNeed& n : needs)
    if (n.any_of.front() == first) return &n;
  return nullptr;
}

}  // namespace

TEST(entities_name_sounds_models_and_pictures) {
  brush::Map map;
  map.entities = {
      entity({{"classname", "worldspawn"}, {"music", "music/intro.wav music/loop.wav"}}),
      entity({{"classname", "ambient"}, {"noise", "Ambience\\Wind.wav"}, {"noise1", "*jump.wav"}}),
      entity({{"classname", "ambient"}, {"noise", "sound/ambience/wind.wav"}}),
      entity({{"classname", "goal"}, {"mdl", "progs/Flag.mdl"}, {"n_b", "speech/taken.wav"}}),
      entity({{"classname", "door"}, {"model", "*3"}, {"message", "You need the key.wav now"}}),
      entity({{"classname", "ammo"}, {"model", "maps/b_box.bsp"}, {"target", "../x.mdl"}}),
      entity({{"classname", "self"}, {"model", "maps/keep.bsp"}, {"icon", "gfx/flag.pcx"}}),
  };
  const std::vector<brush::MapNeed> needs = brush::map_needs(map, "maps/Keep.bsp");
  const brush::MapNeed* wind = named(needs, "sound/ambience/wind.wav");
  CHECK(wind != nullptr && wind->kind == brush::NeedKind::sound && wind->from == "ambient.noise");
  CHECK(named(needs, "music/intro.wav") != nullptr && named(needs, "music/loop.wav") != nullptr);
  const brush::MapNeed* flag = named(needs, "progs/flag.mdl");
  CHECK(flag != nullptr && flag->kind == brush::NeedKind::model && flag->from == "goal.mdl");
  // A sound under a key of the mod's own may be written from either folder.
  const brush::MapNeed* taken = named(needs, "sound/speech/taken.wav");
  CHECK(taken != nullptr && taken->any_of.size() == 2 && taken->any_of[1] == "speech/taken.wav");
  CHECK(named(needs, "maps/b_box.bsp") != nullptr);
  const brush::MapNeed* icon = named(needs, "gfx/flag.pcx");
  CHECK(icon != nullptr && icon->optional);
  // Left out: a player's own voice, an inline model, a sentence, a climbing path, the map.
  size_t files = 0;
  for (const brush::MapNeed& n : needs)
    if (n.kind != brush::NeedKind::beside) ++files;
  CHECK(files == 7);
  // The files beside the map close the list, each optional.
  CHECK(needs.back().any_of.front() == "maps/keep.txt" && needs.back().optional);
  const brush::MapNeed* lit = named(needs, "maps/lits/keep.lit");
  CHECK(lit != nullptr && lit->any_of.size() == 3 && lit->any_of[1] == "maps/keep.lit");
  CHECK(named(needs, "locs/keep.loc") != nullptr);
}

TEST(the_sky_box_is_six_sides_each_in_every_place_it_is_looked_for) {
  brush::Map map;
  map.entities = {entity({{"classname", "worldspawn"}, {"sky", "Dusk"}})};
  const std::vector<brush::MapNeed> needs = brush::map_needs(map, "maps/keep.bsp");
  size_t sides = 0;
  for (const brush::MapNeed& n : needs)
    if (n.kind == brush::NeedKind::sky) {
      ++sides;
      CHECK(n.any_of.size() == 16 && !n.optional);
    }
  CHECK(sides == 6);
  CHECK(named(needs, "env/duskrt.tga") != nullptr && named(needs, "env/duskdn.tga") != nullptr);
  CHECK(named(needs, "env/duskrt.tga")->any_of[9] == "env/dusk_rt.png");
}

TEST(a_38_maps_wall_textures_are_files_and_a_carried_picture_is_not) {
  brush::Map map;
  map.family = brush::Family::v38;
  map.textures.resize(2);
  map.textures[0].name = "e1u1/Metal1_1";
  map.textures[1].name = "e1u1/metal1_1";
  const std::vector<brush::MapNeed> needs = brush::map_needs(map, "maps/keep.bsp");
  const brush::MapNeed* wal = named(needs, "textures/e1u1/metal1_1.wal");
  CHECK(wal != nullptr && wal->kind == brush::NeedKind::texture && !wal->optional);
  size_t textures = 0;
  for (const brush::MapNeed& n : needs) textures += n.kind == brush::NeedKind::texture ? 1 : 0;
  CHECK(textures == 1);

  brush::Map old;
  old.textures.resize(2);
  old.textures[0].name = "wall";
  old.textures[0].indexed = {1, 2, 3, 4};
  old.textures[1].name = "*water";
  const std::vector<brush::MapNeed> stand_ins = brush::map_needs(old, "maps/keep.bsp");
  CHECK(named(stand_ins, "textures/keep/wall.png") == nullptr);
  const brush::MapNeed* water = named(stand_ins, "textures/keep/#water.png");
  CHECK(water != nullptr && water->optional && water->any_of.size() == 4);
  CHECK(std::string(brush::need_name(brush::NeedKind::beside)) == "beside");
}
