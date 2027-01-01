// WHO CAN BE IN A FILM MADE IN QUAKE (client/movie/film_cast.hpp): the player and every monster of
// its roster (defs/q1_monster_kinds.hpp), the weapons a player fires, and what the game shows at a
// place.
//
// ge:summary Quake's figures, weapons and effects for films
// ge:keywords q1 film cast q1_film_cast movie figures monsters rocket grenade explosion
// ge:skill shooter replay
// ge:test tests/shooters_edge_movie_set_test.cpp
#include <algorithm>
#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "core/prng.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/classic/figure_art.hpp"
#include "shooters_edge/classic/vweps.hpp"
#include "shooters_edge/client/movie/film_cast.hpp"
#include "shooters_edge/games/q1/client/q1_film.hpp"
#include "shooters_edge/games/q1/defs/q1_monster_deaths.hpp"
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

constexpr std::string_view kChthon = "progs/boss.mdl";

// What lies about for a player to take: the boxes, the runes, and what is worn or held.
bool taken(std::string_view model) {
  constexpr std::string_view kBegins[] = {"maps/b_",        "progs/end",      "progs/g_",
                                          "progs/armor",    "progs/quaddama", "progs/invulner",
                                          "progs/invisibl", "progs/suit.mdl", "progs/backpack",
                                          "progs/w_",       "progs/b_",       "progs/m_"};
  return std::any_of(std::begin(kBegins), std::end(kBegins),
                     [&](std::string_view b) { return model.starts_with(b); });
}

// What a figure is blown into: its head and three pieces, thrown as the rules throw those of one
// killed by a blast.
std::vector<FilmPiece> pieces(const FilmFigure& f, uint32_t seed) {
  namespace gibs = ge::classic::q1_gibs;
  constexpr float kBlownTo = -60;  // the health the throw is by: one well past its death
  ge::core::Rng rng = ge::core::make_rng(seed);
  const auto roll = [&] { return static_cast<float>(ge::core::next(rng)); };
  std::string head = "progs/h_player.mdl";
  const ge::classic::Q1MonsterKind* kind = nullptr;
  for (const ge::classic::Q1MonsterKind& k : ge::classic::kQ1Monsters)
    if (!f.player && k.model == f.model && kind == nullptr) kind = &k;
  std::vector<FilmPiece> out;
  // Chthon is four men high: his own flesh flies, no head of his among it.
  if (f.model == kChthon)
    for (int n = 0; n < 9; n++)
      out.push_back({.model = std::string(gibs::kPieces[n % 3]),
                     .offset = {0, 0, static_cast<float>(40 + 20 * n)},
                     .velocity = gibs::speed_of(2 * kBlownTo, roll),
                     .spin = gibs::spin_of(roll),
                     .bounces = true});
  if (!out.empty()) return out;
  if (!f.player && (kind == nullptr || kind->gib <= ge::classic::kQ1NeverGibbed)) return {};
  if (kind != nullptr) head = kind->head;
  if (!head.empty())
    out.push_back({.model = head,
                   .offset = {0, 0, -gibs::kHeadDrop + 8},
                   .velocity = gibs::speed_of(kBlownTo, roll),
                   .spin = gibs::head_spin(roll),
                   .bounces = true});
  for (int n = 0; n < 3; n++)
    out.push_back(
        {.model = std::string(kind != nullptr ? gibs::piece_of(*kind, n) : gibs::kPieces[n]),
         .velocity = gibs::speed_of(kBlownTo, roll),
         .spin = gibs::spin_of(roll),
         .bounces = true});
  return out;
}

constexpr FilmFace kFaces[] = {
    {"soldier", 20},  {"dog", 1},      {"knight", 19}, {"ogre", 30},     {"zombie", 22},
    {"wizard", 26},   {"fish", -4},    {"demon", -4},  {"shambler", 50}, {"shalrath", 32},
    {"enforcer", 28}, {"tarbaby", -8}, {"hknight", 31}};

}  // namespace

bool q1_open_guest(const ge::classic::content::SearchPath& files, const GuestLook& look,
                   const std::string& file, ge::classic::content::OpenedModel& out,
                   std::string& error) {
  namespace gc = ge::classic::content;
  // A player's body has no gun of its own here: what he holds is a model beside it (`w_...`), made
  // from the pack where it has none.
  const bool carried = file.starts_with("progs/w_");
  if (carried || file == "progs/player.mdl") {
    gc::OpenedModel figure;
    ge::classic::FigureParts parts;
    const auto open = [&](std::string_view at, ge::morph::Model& model) {
      gc::OpenedModel o;
      std::string why;
      if (!gc::open_model(files, std::string(at), o, why) || o.form != gc::ModelForm::morph)
        return false;
      model = std::move(o.morph);
      return true;
    };
    if (!gc::open_model(files, "progs/player.mdl", figure, error)) return false;
    out = {};
    out.form = gc::ModelForm::morph;
    if (figure.form != gc::ModelForm::morph || !ge::classic::figure_parts(figure.morph, parts) ||
        !ge::classic::vwep_stand_in(carried ? std::string_view(file) : "progs/vwplayer.mdl",
                                    figure.morph, parts, open, out.morph)) {
      if (carried) return false;
      out = std::move(figure);
    }
  } else if (!gc::open_model(files, file, out, error)) {
    return false;
  }
  std::vector<uint8_t> store;
  const gc::Profile* const quake = gc::find_profile("q1");
  int top = -1, bottom = -1;
  guest_colours(look, top, bottom);
  std::array<uint8_t, 256> worn{};
  for (int i = 0; i < 256; i++)
    worn[static_cast<size_t>(i)] = static_cast<uint8_t>(ge::classic::translate(i, top, bottom));
  paint_guest(out, gc::game_palette(files, store, *quake), worn);
  return true;
}

void q1_film_cast(FilmCast& cast) {
  cast.figures.push_back({.name = "player",
                          .model = "progs/player.mdl",
                          .player = true,
                          .walk = 150,
                          .run = 320,
                          .run_frame = 6,       // with a gun
                          .attack_frame = 113,  // a shotgun fired
                          .eyes = 22,
                          .holds = "shotgun",
                          .empty_stands = "axstnd",
                          .empty_runs = "axrun",
                          .torn = "player/udeath.wav"});
  for (const ge::classic::Q1MonsterKind& k : ge::classic::kQ1Monsters) {
    if (k.model.empty() || cast.figure(stem(k.model)) != nullptr) continue;
    const float attack = k.missile.set() ? k.missile.first : k.melee.first;
    cast.figures.push_back(
        {.name = stem(k.model),
         .model = std::string(k.model),
         .walk = k.walk * 10,
         .run = k.run * 10,
         .walk_frame = k.walk_frames.first,
         .run_frame = k.run_frames.first,
         .attack_frame = attack,
         .eyes = film_eyes(kFaces, stem(k.model), k.maxs[2] * 0.62f),
         .lo = {k.mins[0], k.mins[1], k.mins[2]},
         .hi = {k.maxs[0], k.maxs[1], k.maxs[2]},
         .torn = k.gib_noise.empty() ? "player/udeath.wav" : k.gib_noise.data()});
  }
  // Chthon, who is no kind of the roster: he stands where he rose, in the lava to his waist.
  cast.figures.push_back({.name = "chthon",
                          .model = std::string(kChthon),
                          .walk = 40,
                          .run = 40,
                          .attack_frame = 57,
                          .eyes = 212,
                          .idle = "walk",
                          .lo = {-128, -128, -24},
                          .hi = {128, 128, 256},
                          .torn = "boss1/death.wav"});
  cast.pieces = &pieces;
  cast.taken = &taken;
  const DemoEffect blast = effect(DemoEffectKind::explosion, 3);
  const auto pellets = [](int n) { return effect(DemoEffectKind::gunshot, 2, n); };
  cast.shots = {
      {.name = "axe",
       .carried = "#w_axe.mdl",
       .vwep = 1,
       .clip = "axatt",
       .stands = "axstnd",
       .runs = "axrun",
       .lands = pellets(0),
       .sound = "weapons/ax1.wav"},
      {.name = "shotgun",
       .carried = "#w_shot.mdl",
       .vwep = 2,
       .clip = "shotatt",
       .lands = pellets(6),
       .sound = "weapons/guncock.wav"},
      {.name = "supershotgun",
       .carried = "#w_shot2.mdl",
       .vwep = 3,
       .clip = "shotatt",
       .lands = pellets(14),
       .sound = "weapons/shotgn2.wav"},
      {.name = "nailgun",
       .carried = "#w_nail.mdl",
       .vwep = 4,
       .clip = "nailatt",
       .missile = "progs/spike.mdl",
       .lands = effect(DemoEffectKind::spike, 0),
       .sound = "weapons/rocket1i.wav"},
      {.name = "supernailgun",
       .carried = "#w_nail2.mdl",
       .vwep = 5,
       .clip = "nailatt",
       .missile = "progs/s_spike.mdl",
       .lands = effect(DemoEffectKind::spike, 1),
       .sound = "weapons/spike2.wav"},
      {.name = "grenadelauncher",
       .carried = "#w_rock.mdl",
       .vwep = 6,
       .clip = "rockatt",
       .missile = "progs/grenade.mdl",
       .speed = 600,
       .lands = blast,
       .sound = "weapons/grenade.wav",
       .lands_sound = "weapons/r_exp3.wav"},
      {.name = "rocketlauncher",
       .carried = "#w_rock2.mdl",
       .vwep = 7,
       .clip = "rockatt",
       .missile = "progs/missile.mdl",
       .lands = blast,
       .sound = "weapons/sgun1.wav",
       .lands_sound = "weapons/r_exp3.wav"},
      {.name = "lightning",
       .carried = "#w_light.mdl",
       .vwep = 8,
       .clip = "light",
       .lands = effect(DemoEffectKind::beam, kLightningCode),
       .beam = true,
       .sound = "weapons/lstart.wav"},
  };
  // Two balls, one from each hand, as the lava in it is at its most (q1_creature_moves.hpp).
  cast.shots.push_back({.name = "lavaball",
                        .clip = "attack",
                        .missile = "progs/lavaball.mdl",
                        .speed = 600,
                        .lands = blast,
                        .sound = "boss1/throw.wav",
                        .lands_sound = "weapons/r_exp3.wav",
                        .thrown = {{.at_s = 0.75, .from = {60, -130, 360}},
                                   {.at_s = 1.85, .from = {50, 165, 325}}}});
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
      {.name = "lavaball", .speed = 600, .missile = "progs/lavaball.mdl"},
      {.name = "grenade", .speed = 600, .missile = "progs/grenade.mdl"},
      {.name = "nail", .speed = 1000, .missile = "progs/spike.mdl"},
  };
}

}  // namespace shooters_edge::client
