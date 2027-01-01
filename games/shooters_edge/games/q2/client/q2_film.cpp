// WHO CAN BE IN A FILM MADE IN QUAKE II (client/movie/film_cast.hpp): the player and every monster
// of its roster (defs/q2_monster_kinds.hpp), the weapons a player carries and fires, and what the
// game shows at a place.
//
// ge:summary Quake II's figures, weapons and effects for films
// ge:keywords q2 film cast q2_film_cast movie figures monsters rocket railgun explosion
// ge:skill shooter replay
// ge:test tests/shooters_edge_movie_set_test.cpp
#include <array>
#include <cstdint>
#include <numeric>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "assets/pcx.hpp"
#include "core/prng.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/client/movie/film_cast.hpp"
#include "shooters_edge/games/q2/client/q2_adapter.hpp"
#include "shooters_edge/games/q2/client/q2_film.hpp"
#include "shooters_edge/games/q2/defs/q2_gib_rules.hpp"
#include "shooters_edge/games/q2/defs/q2_monster_kinds.hpp"
#include "shooters_edge/games/q2/defs/q2_weapon_table.hpp"

namespace shooters_edge::client {
namespace {

// The missiles' effect bits, as the protocol sends them.
constexpr int kBolt = 0x8, kRocket = 0x10, kGrenade = 0x20, kFastBolt = 0x40, kBfg = 0x80;

DemoEffect effect(DemoEffectKind kind, int code, int count = 1, const char* name = "") {
  DemoEffect e;
  e.kind = kind;
  e.code = code;
  e.count = count;
  e.name = name;
  return e;
}

// "models/monsters/boss3/jorg/tris.md2": jorg.
std::string folder_of(std::string_view model) {
  const size_t end = model.rfind('/');
  if (end == std::string_view::npos) return std::string(model);
  const size_t from = model.rfind('/', end - 1);
  return std::string(model.substr(from + 1, end - from - 1));
}

constexpr int kTrailsBlood = 0x2;  // the protocol's bit of a piece of flesh on its way

// What a figure is blown into, by who it is, thrown as the rules throw them.
std::vector<FilmPiece> pieces(const FilmFigure& f, uint32_t seed) {
  namespace gibs = ge::classic::q2_gibs;
  constexpr int kBlow = 100;  // points: a rocket's
  ge::core::Rng rng = ge::core::make_rng(seed);
  const auto uniform = [&](float lo, float hi) {
    return lo + (hi - lo) * static_cast<float>(ge::core::next(rng));
  };
  gibs::Set set = f.player ? gibs::Set::corpse : gibs::Set::flesh;
  if (!f.player)
    for (const ge::classic::roster::Kind& k : ge::classic::roster::kKinds)
      if (k.model != nullptr && k.classname != nullptr && f.model == k.model) {
        set = gibs::set_of(k.classname);
        break;
      }
  std::vector<FilmPiece> out;
  gibs::apart(set, {.lo = f.lo, .hi = f.hi, .velocity = {}, .damage = kBlow}, uniform,
              [&](gibs::Piece piece, const gibs::Line& line, const gibs::Thrown& t) {
                out.push_back({.model = gibs::kPieceModels[piece],
                               .bits = line.metal ? 0 : kTrailsBlood,
                               .offset = t.origin,
                               .velocity = t.velocity,
                               .spin = t.spin,
                               .bounces = line.metal});
              });
  return out;
}

constexpr FilmFace kFaces[] = {
    {"berserk", 31},  {"bitch", 50},    {"bitch2", 50},   {"blackwidow", 148}, {"boss1", 98},
    {"boss2", 73},    {"jorg", 115},    {"rider", 110},   {"boss5", 98},       {"brain", 31},
    {"carrier", 31},  {"commandr", 10}, {"fixbot", -3},   {"flipper", 3},      {"float", 30},
    {"flyer", -13},   {"gekk", 25},     {"gladiatr", 37}, {"gladb", 37},       {"gunner", 34},
    {"hover", 20},    {"infantry", 26}, {"insane", 23},   {"medic", 26},       {"mutant", 12},
    {"parasite", -4}, {"soldier", 26},  {"soldierh", 26}, {"stalker", 1},      {"tank", 57},
    {"turret", 0}};

}  // namespace

bool q2_open_guest(const SearchPath& files, const GuestLook& look, const std::string& file,
                   OpenedModel& out, std::string& error) {
  namespace gc = ge::classic::content;
  std::string path = file;
  // A player in a skin ("female/athena", "rampage"): that folder's figure and that picture.
  constexpr std::string_view kMale = "players/male/";
  std::string worn = look.skin;
  if (path.starts_with(kMale) && !worn.empty()) {
    if (worn.find('/') == std::string::npos) worn.insert(0, "male/");
    path = "players/" + worn.substr(0, worn.find('/') + 1) + path.substr(kMale.size());
  }
  const GameAdapter& game = q2_adapter();
  if (!game.open_model(game, files, path, out, error)) return false;
  std::vector<uint8_t> bytes, store;
  ge::assets::IndexedImage skin;
  std::string why;
  if (path.ends_with("/tris.md2") && !worn.empty())
    if (const std::span<const uint8_t> read =
            gc::find_file(files, "players/" + worn + ".pcx", bytes);
        !read.empty() && ge::assets::decode_pcx(read, worn, &skin, &why)) {
      out.skins.clear(), out.maps.clear();
      out.morph.skins = {{skin.width, skin.height, std::move(skin.indices), 0.0f, 0}};
    }
  std::array<uint8_t, 256> same{};
  std::iota(same.begin(), same.end(), uint8_t{0});
  paint_guest(out, gc::game_palette(files, store, *gc::find_profile("q2")), same);
  return true;
}

void q2_film_cast(FilmCast& cast) {
  cast.figures.push_back({.name = "player",
                          .model = "players/male/tris.md2",
                          .player = true,
                          .walk = 150,
                          .run = 300,
                          .attack_frame = 46,
                          .eyes = 22,
                          .holds = "blaster",
                          .arms_hang = true,
                          .torn = ge::classic::q2_gibs::kTornApart});
  for (const ge::classic::roster::Kind& k : ge::classic::roster::kKinds) {
    if (k.model == nullptr || !std::string_view(k.model).ends_with(".md2")) continue;
    if (cast.figure(folder_of(k.model)) != nullptr) continue;
    cast.figures.push_back({.name = folder_of(k.model),
                            .model = k.model,
                            .walk = k.walk,
                            .run = k.run,
                            .eyes = film_eyes(kFaces, folder_of(k.model), k.maxs.z * 0.7f),
                            .skin = k.skin,
                            .lo = k.mins,
                            .hi = k.maxs,
                            .torn = ge::classic::q2_gibs::kTornApart});
  }
  cast.pieces = &pieces;
  const DemoEffect blast = effect(DemoEffectKind::explosion, 7);
  const DemoEffect burst = effect(DemoEffectKind::explosion, 5);
  const DemoEffect bolt = effect(DemoEffectKind::named, 2, 1, "te_blaster");
  const auto pellets = [](int n) { return effect(DemoEffectKind::gunshot, n > 1 ? 4 : 0, n); };
  cast.shots = {
      {.name = "blaster",
       .carried = "#w_blaster.md2",
       .missile = "models/objects/laser/tris.md2",
       .bits = kBolt,
       .lands = bolt,
       .sound = "weapons/blastf1a.wav",
       .lands_sound = "misc/lasfly.wav"},
      {.name = "shotgun",
       .carried = "#w_shotgun.md2",
       .lands = pellets(12),
       .sound = "weapons/shotgf1b.wav"},
      {.name = "supershotgun",
       .carried = "#w_sshotgun.md2",
       .lands = pellets(20),
       .sound = "weapons/sshotf1b.wav"},
      {.name = "machinegun",
       .carried = "#w_machinegun.md2",
       .lands = pellets(1),
       .sound = "weapons/machgf1b.wav"},
      {.name = "chaingun",
       .carried = "#w_chaingun.md2",
       .lands = pellets(3),
       .sound = "weapons/machgf2b.wav"},
      {.name = "grenadelauncher",
       .carried = "#w_glauncher.md2",
       .missile = "models/objects/grenade/tris.md2",
       .speed = 600,
       .bits = kGrenade,
       .lands = blast,
       .sound = "weapons/grenlf1a.wav",
       .lands_sound = "weapons/grenlx1a.wav"},
      {.name = "rocketlauncher",
       .carried = "#w_rlauncher.md2",
       .missile = "models/objects/rocket/tris.md2",
       .speed = 650,
       .bits = kRocket,
       .lands = blast,
       .sound = "weapons/rocklf1a.wav",
       .lands_sound = "weapons/rocklx1a.wav"},
      {.name = "hyperblaster",
       .carried = "#w_hyperblaster.md2",
       .missile = "models/objects/laser/tris.md2",
       .bits = kFastBolt,
       .lands = bolt,
       .sound = "weapons/hyprbf1a.wav"},
      {.name = "railgun",
       .carried = "#w_railgun.md2",
       .lands = effect(DemoEffectKind::named_trail, 3, 1, "te_railtrail"),
       .beam = true,
       .sound = "weapons/railgf1a.wav"},
      {.name = "bfg",
       .carried = "#w_bfg.md2",
       .missile = "sprites/s_bfg1.sp2",
       .speed = 400,
       .bits = kBfg,
       .lands = effect(DemoEffectKind::explosion, 21),
       .sound = "weapons/bfg__f1y.wav",
       .lands_sound = "weapons/bfg__x1b.wav"},
  };
  // The game's hand has them in this order too, and its rules play the held model's frames.
  for (size_t i = 0; i < cast.shots.size(); i++) {
    const server::SqWeaponRow& row = server::kSqWeapons[i];
    cast.shots[i].hand_first = row.last_activate + 1;
    cast.shots[i].hand_last = row.last_fire;
    cast.shots[i].hand_idle = row.last_idle;
  }
  cast.effects = {
      {.name = "explosion", .shows = burst, .sound = "weapons/grenlx1a.wav"},
      {.name = "blast", .shows = blast, .sound = "weapons/rocklx1a.wav"},
      {.name = "blood", .shows = effect(DemoEffectKind::blood, 1, 6)},
      {.name = "gunshot", .shows = pellets(8)},
      {.name = "sparks", .shows = bolt},
      {.name = "teleport",
       .shows = effect(DemoEffectKind::named, 48, 1, "sq_teleport"),
       .sound = "misc/tele1.wav"},
      {.name = "smoke", .seconds = 2, .shows = effect(DemoEffectKind::named, 45, 1, "sq_smoke")},
      {.name = "rocket",
       .speed = 650,
       .missile = "models/objects/rocket/tris.md2",
       .bits = kRocket},
      {.name = "grenade",
       .speed = 600,
       .missile = "models/objects/grenade/tris.md2",
       .bits = kGrenade},
      {.name = "bolt", .speed = 1000, .missile = "models/objects/laser/tris.md2", .bits = kBolt},
  };
}

}  // namespace shooters_edge::client
