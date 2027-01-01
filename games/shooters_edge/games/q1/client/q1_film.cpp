// WHO CAN BE IN A FILM MADE IN QUAKE (client/movie/film_cast.hpp): the player and every monster of
// its roster (defs/q1_monster_kinds.hpp), the weapons a player fires, and what the game shows at a
// place.
//
// ge:summary Quake's figures, weapons and effects for films
// ge:keywords q1 film cast q1_film_cast movie figures monsters rocket grenade explosion
// ge:skill shooter replay
// ge:test tests/shooters_edge_movie_set_test.cpp
#include <string>

#include "shooters_edge/client/movie/film_cast.hpp"
#include "shooters_edge/games/q1/client/q1_film.hpp"
#include "shooters_edge/games/q1/defs/q1_monster_kinds.hpp"

namespace shooters_edge::client {
namespace {

constexpr int kLightningCode = 6;  // the protocol's bolt of the lightning gun

DemoEffect effect(DemoEffectKind kind, int code, int count = 1) {
  DemoEffect e;
  e.kind = kind;
  e.code = code;
  e.count = count;
  return e;
}

// "progs/ogre.mdl": ogre.
std::string stem(std::string_view model) {
  const size_t slash = model.rfind('/');
  const std::string_view file = slash == std::string_view::npos ? model : model.substr(slash + 1);
  return std::string(file.substr(0, file.rfind('.')));
}

constexpr FilmFace kFaces[] = {
    {"soldier", 20},  {"dog", 1},      {"knight", 19}, {"ogre", 30},     {"zombie", 22},
    {"wizard", 26},   {"fish", -4},    {"demon", -4},  {"shambler", 50}, {"shalrath", 32},
    {"enforcer", 28}, {"tarbaby", -8}, {"hknight", 31}};

}  // namespace

void q1_film_cast(FilmCast& cast) {
  cast.figures.push_back({.name = "player",
                          .model = "progs/player.mdl",
                          .player = true,
                          .walk = 150,
                          .run = 320,
                          .run_frame = 6,       // with a gun
                          .attack_frame = 113,  // a shotgun fired
                          .eyes = 22});
  for (const ge::classic::Q1MonsterKind& k : ge::classic::kQ1Monsters) {
    if (k.model.empty() || cast.figure(stem(k.model)) != nullptr) continue;
    const float attack = k.missile.set() ? k.missile.first : k.melee.first;
    cast.figures.push_back({.name = stem(k.model),
                            .model = std::string(k.model),
                            .walk = k.walk * 10,
                            .run = k.run * 10,
                            .walk_frame = k.walk_frames.first,
                            .run_frame = k.run_frames.first,
                            .attack_frame = attack,
                            .eyes = film_eyes(kFaces, stem(k.model), k.maxs[2] * 0.62f)});
  }
  const DemoEffect blast = effect(DemoEffectKind::explosion, 3);
  const auto pellets = [](int n) { return effect(DemoEffectKind::gunshot, 2, n); };
  cast.shots = {
      {.name = "axe", .clip = "axatt", .lands = pellets(0), .sound = "weapons/ax1.wav"},
      {.name = "shotgun", .clip = "shotatt", .lands = pellets(6), .sound = "weapons/guncock.wav"},
      {.name = "supershotgun",
       .clip = "shotatt",
       .lands = pellets(14),
       .sound = "weapons/shotgn2.wav"},
      {.name = "nailgun",
       .clip = "nailatt",
       .missile = "progs/spike.mdl",
       .lands = effect(DemoEffectKind::spike, 0),
       .sound = "weapons/rocket1i.wav"},
      {.name = "supernailgun",
       .clip = "nailatt",
       .missile = "progs/s_spike.mdl",
       .lands = effect(DemoEffectKind::spike, 1),
       .sound = "weapons/spike2.wav"},
      {.name = "grenadelauncher",
       .clip = "rockatt",
       .missile = "progs/grenade.mdl",
       .speed = 600,
       .lands = blast,
       .sound = "weapons/grenade.wav",
       .lands_sound = "weapons/r_exp3.wav"},
      {.name = "rocketlauncher",
       .clip = "rockatt",
       .missile = "progs/missile.mdl",
       .lands = blast,
       .sound = "weapons/sgun1.wav",
       .lands_sound = "weapons/r_exp3.wav"},
      {.name = "lightning",
       .clip = "light",
       .lands = effect(DemoEffectKind::beam, kLightningCode),
       .beam = true,
       .sound = "weapons/lstart.wav"},
  };
  cast.effects = {
      {.name = "explosion", .shows = blast, .sound = "weapons/r_exp3.wav"},
      {.name = "blood", .shows = effect(DemoEffectKind::blood, 12, 6)},
      {.name = "gunshot", .shows = pellets(6)},
      {.name = "sparks", .shows = effect(DemoEffectKind::spike, 1)},
      {.name = "teleport",
       .shows = effect(DemoEffectKind::teleport, 11),
       .sound = "misc/r_tele1.wav"},
      {.name = "lava", .seconds = 2, .shows = effect(DemoEffectKind::lava, 10)},
      {.name = "rocket", .speed = 1000, .missile = "progs/missile.mdl"},
      {.name = "grenade", .speed = 600, .missile = "progs/grenade.mdl"},
      {.name = "nail", .speed = 1000, .missile = "progs/spike.mdl"},
  };
}

}  // namespace shooters_edge::client
