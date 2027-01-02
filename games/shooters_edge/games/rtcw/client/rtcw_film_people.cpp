// Wolfenstein's people and weapons for films (rtcw_film_people.hpp).
//
// ge:summary Reads Wolfenstein's characters and a match's classes for films, and names the weapons
// ge:keywords rtcw film people skins wolfanim scripts read_rtcw_film_people movie cast weapons
// ge:skill shooter replay
// ge:test tests/rtcw_film_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_film_people.hpp"

#include <algorithm>
#include <iterator>
#include <map>
#include <mutex>
#include <utility>

#include "shooters_edge/games/rtcw/client/rtcw_front_faces.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_program_files.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_cast_table.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_numbers.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"

namespace shooters_edge::client {
namespace {
namespace gc = ge::classic;
using gc::RtcwRelease;
using gc::content::SearchPath;

constexpr float kWalkSpeed = 90, kRunSpeed = 220;

constexpr const char* kBlast = "weapons/rocket/rocklx1a.wav";
constexpr RtcwFilmWeapon kWeapons[] = {
    {"knife", gc::kRtcwWeaponKnife, gc::kRtcwMpWeaponKnife, "weapons/knife/knife_slash1.wav"},
    {"luger", gc::kRtcwWeaponLuger, gc::kRtcwMpWeaponLuger, "weapons/luger/lugerf1.wav"},
    {"silencer", gc::kRtcwWeaponSilencer, gc::kRtcwMpWeaponSilencer,
     "weapons/luger/silencerf1.wav"},
    {"colt", gc::kRtcwWeaponColt, gc::kRtcwMpWeaponColt, "weapons/colt/coltf1.wav"},
    {"mp40", gc::kRtcwWeaponMp40, gc::kRtcwMpWeaponMp40, "weapons/mp40/mp40f1.wav"},
    {"thompson", gc::kRtcwWeaponThompson, gc::kRtcwMpWeaponThompson,
     "weapons/thompson/thompson.wav"},
    {"sten", gc::kRtcwWeaponSten, gc::kRtcwMpWeaponSten, "weapons/sten/stenf1.wav"},
    {"mauser", gc::kRtcwWeaponMauser, gc::kRtcwMpWeaponMauser, "weapons/mauser/mauserf1.wav"},
    {"sniperrifle", gc::kRtcwWeaponSniperrifle, gc::kRtcwMpWeaponSniperrifle,
     "weapons/mauser/sniperf1.wav"},
    {"garand", gc::kRtcwWeaponGarand, 0, "weapons/garand/garandf1.wav"},
    {"fg42", gc::kRtcwWeaponFg42, gc::kRtcwMpWeaponFg42, "weapons/fg42/fg42f1.wav"},
    {"venom", gc::kRtcwWeaponVenom, gc::kRtcwMpWeaponVenom, "weapons/venom/venomf1.wav", nullptr, 0,
     true},
    {"flamethrower", gc::kRtcwWeaponFlamethrower, gc::kRtcwMpWeaponFlamethrower,
     "weapons/flamethrower/fl_fire.wav", nullptr, 0, true},
    {"tesla", gc::kRtcwWeaponTesla, 0, "weapons/tesla/teslaf1.wav", nullptr, 0, true},
    {"panzerfaust", gc::kRtcwWeaponPanzerfaust, gc::kRtcwMpWeaponPanzerfaust,
     "weapons/rocket/rocklf1a.wav", kBlast, 1500, false, "models/ammo/rocket/rocket.md3"},
    {"grenade", gc::kRtcwWeaponGrenadeLauncher, gc::kRtcwMpWeaponGrenadeLauncher,
     "weapons/grenade/grenlf1a.wav", kBlast, 700, false, "models/ammo/grenade1.md3"},
    {"pineapple", gc::kRtcwWeaponGrenadePineapple, gc::kRtcwMpWeaponGrenadePineapple,
     "weapons/grenade/grenlf1a.wav", kBlast, 700, false, "models/ammo/grenade1.md3"},
    {"dynamite", gc::kRtcwWeaponDynamite, gc::kRtcwMpWeaponDynamite, "weapons/grenade/grenlf1a.wav",
     "weapons/dynamite/dynamite_exp.wav", 400, false, "models/ammo/dynamite.md3"},
};

// By the figure's name. A film's cast is read from the packs once, and its scenes are put into
// frames later without them.
struct People {
  std::mutex lock;
  std::map<std::string, std::shared_ptr<const RtcwFilmPerson>, std::less<>> all;
};
People& people() {
  static People p;
  return p;
}
// The legs' clip as `p` moves by `movetype` with `weapon`; -1: its script has none.
int clip_moving(const RtcwFilmPerson& p, int state, int movetype, int32_t weapon) {
  const gc::RtcwAnimNow now = rtcw_film_holding(p.release, weapon, movetype);
  const int item = rtcw_move_item(p.script, state, movetype, now);
  if (item < 0) return -1;
  for (const gc::RtcwAnimCommand& c : p.script.items[static_cast<size_t>(item)].commands)
    for (size_t i = 0; i < c.part.size(); ++i)
      if (c.part[i] == gc::kRtcwPartLegs || c.part[i] == gc::kRtcwPartBoth) return c.clip[i];
  return -1;
}

bool text_of(const SearchPath& files, const std::string& path, std::string& text) {
  std::vector<uint8_t> store;
  const std::span<const uint8_t> bytes = gc::content::find_file(files, path, store);
  text.assign(bytes.begin(), bytes.end());
  return !bytes.empty();
}

// The skins of `kind` ("body_", "head_") in the folder `model`, by their names, "default" first.
std::vector<std::string> skins_of(const SearchPath& files, const std::string& model,
                                  std::string_view kind) {
  std::vector<std::string> names;
  for (const std::string& path : files_in(files, "models/players/" + model + "/", ".skin")) {
    std::string_view name = path;
    name.remove_prefix(name.rfind('/') + 1);
    if (!name.starts_with(kind)) continue;
    name.remove_prefix(kind.size());
    names.emplace_back(name.substr(0, name.size() - std::string_view(".skin").size()));
  }
  std::ranges::stable_partition(names, [](const std::string& n) { return n == "default"; });
  return names;
}

std::string head_for(const std::vector<std::string>& heads, const std::string& skin) {
  if (heads.empty() || std::ranges::find(heads, skin) != heads.end()) return skin;
  return heads.front();
}

// The campaign's row of the character that wears `model`; its first, as the plainest.
gc::RtcwCastCharacter character_in(std::string_view model) {
  constexpr int kCount = static_cast<int>(gc::RtcwCastCharacter::kCount);
  for (int n = 1; n < kCount; ++n) {
    const auto c = static_cast<gc::RtcwCastCharacter>(n);
    const std::string_view skin = gc::rtcw_cast_row(c).skin;
    if (skin.substr(0, skin.find('/')) == model) return c;
  }
  return gc::RtcwCastCharacter::kNone;
}

struct Read {
  std::vector<FilmFigure>& figures;
  std::vector<std::vector<FilmClip>>& clips;
};

void add_person(const std::string& name, std::shared_ptr<RtcwFilmPerson> p, Read& out) {
  const bool match = p->release == RtcwRelease::kMulti;
  const int calm = match ? gc::kRtcwCombat : gc::kRtcwRelaxed;
  const int32_t gun = match ? int32_t{gc::kRtcwMpWeaponMp40} : int32_t{gc::kRtcwWeaponMp40};
  p->idle = clip_moving(*p, calm, gc::kRtcwMoveIdle, 0);
  p->walk = clip_moving(*p, calm, gc::kRtcwMoveWalk, 0);
  p->run = clip_moving(*p, match ? gc::kRtcwCombat : gc::kRtcwAlert, gc::kRtcwMoveRun, gun);
  if (p->idle < 0) p->idle = 0;
  if (p->run < 0) p->run = p->walk;
  if (p->walk < 0) p->walk = p->run;
  // The film knows clips by name, and a table may name two alike: the first is meant.
  for (int* clip : {&p->idle, &p->walk, &p->run})
    if (*clip >= 0 && static_cast<size_t>(*clip) < p->table.clips.size())
      *clip = gc::rtcw_clip_index(p->table, p->table.clips[static_cast<size_t>(*clip)].name);

  FilmFigure f;
  f.name = name;
  f.player = true;
  const RtcwFilmPace pace = rtcw_film_pace(*p);
  f.walk = pace.walk, f.run = pace.run;
  f.eyes = kRtcwFilmEyes;
  f.holds = rtcw_film_holds(*p);
  // His box, as tall as he stands: a page is sized by it, and his pieces start in it.
  f.lo = {-18, -18, -24}, f.hi = {18, 18, 48};
  if (const auto c = static_cast<gc::RtcwCastCharacter>(p->character);
      c != gc::RtcwCastCharacter::kNone) {
    float lo[3], hi[3];
    gc::rtcw_cast_box(c, lo, hi);
    f.lo = {lo[0], lo[1], lo[2]}, f.hi = {hi[0], hi[1], hi[2]};
  }
  f.upper_free = true;
  // Clips of a table share frames, so each is told by its place in it.
  f.walk_frame = static_cast<float>(p->walk), f.run_frame = static_cast<float>(p->run);
  std::vector<FilmClip> clips;
  for (const gc::RtcwClip& c : p->table.clips) {
    const int32_t ms = std::max(c.duration_ms, c.frames * c.frame_ms);
    clips.push_back({.name = c.name,
                     .first = static_cast<int>(clips.size()),
                     .count = 1,
                     .seconds = std::max(0.05, ms / 1000.0),
                     .loops = c.loop_frames > 0});
  }
  if (clips.empty()) return;
  f.idle = clips[static_cast<size_t>(p->idle)].name;
  // Its bones are found from its clips, and one that never dies has none to lie by.
  f.limp = std::ranges::any_of(
      clips, [](const FilmClip& c) { return c.name.find("death") != std::string::npos; });
  f.gibs = true;
  f.face = rtcw_has_front_face(p->model);
  f.torn = rtcw_film_torn(*p);
  {
    People& all = people();
    const std::lock_guard hold(all.lock);
    all.all[name] = std::move(p);
  }
  out.figures.push_back(std::move(f));
  out.clips.push_back(std::move(clips));
}

// The animations of `p`'s folder; false when it has none that read.
bool animate(const SearchPath& files, RtcwFilmPerson& p) {
  const std::string stem = "models/players/" + p.model + "/wolfanim";
  std::string table, script, why;
  return text_of(files, stem + ".cfg", table) && text_of(files, stem + ".script", script) &&
         read_rtcw_anim_table(table, p.release, &p.table, &why) &&
         read_rtcw_anim_script(script, p.release, p.table, &p.script, &why);
}

void each_campaign(const SearchPath& files, const RtcwEachPerson& each) {
  for (const std::string& name : gc::content::folders_in(files, "models/players/")) {
    if (name.starts_with("multi")) continue;  // a match's players
    auto p = std::make_shared<RtcwFilmPerson>();
    p->model = name;
    if (!animate(files, *p)) continue;
    const std::vector<std::string> bodies = skins_of(files, name, "body_");
    if (bodies.empty()) continue;
    p->skin = bodies.front();
    p->head = head_for(skins_of(files, name, "head_"), p->skin);
    p->character = static_cast<int32_t>(character_in(name));
    each(name, std::move(p));
  }
}

void each_match(const SearchPath& files, const RtcwEachPerson& each) {
  constexpr std::string_view kClasses[] = {"soldier", "medic", "engineer", "lieutenant"};
  struct Side {
    const char *name, *model, *colour;
  };
  for (const Side& side : {Side{"axis_", "multi_axis", "red"}, Side{"allied_", "multi", "blue"}}) {
    RtcwFilmPerson dressed;
    dressed.release = RtcwRelease::kMulti;
    dressed.model = side.model;
    if (!animate(files, dressed)) continue;
    for (const std::string_view as : kClasses) {
      auto p = std::make_shared<RtcwFilmPerson>(dressed);
      p->skin = p->head = side.colour + std::string(as) + "1";
      each(side.name + std::string(as), std::move(p));
    }
  }
}

}  // namespace

std::span<const RtcwFilmWeapon> rtcw_film_weapons() { return kWeapons; }

const RtcwFilmWeapon* rtcw_film_weapon(std::string_view name) {
  const auto it = std::ranges::find(
      kWeapons, name, [](const RtcwFilmWeapon& w) { return std::string_view(w.name); });
  return it != std::end(kWeapons) ? it : nullptr;
}

int32_t rtcw_weapon_number(const RtcwFilmWeapon* w, RtcwRelease release) {
  if (w == nullptr) return 0;
  return release == RtcwRelease::kSingle ? w->single : w->multi;
}

bool rtcw_film_pistol(const RtcwFilmWeapon& w) {
  constexpr std::string_view kPistols[] = {"luger", "silencer", "colt"};
  return std::ranges::find(kPistols, w.name) != std::end(kPistols);
}

std::shared_ptr<const RtcwFilmPerson> rtcw_film_person(std::string_view name) {
  People& p = people();
  const std::lock_guard hold(p.lock);
  const auto it = p.all.find(name);
  return it != p.all.end() ? it->second : nullptr;
}

gc::RtcwAnimNow rtcw_film_holding(RtcwRelease release, int32_t weapon, int movetype) {
  gc::RtcwAnimNow now;
  const int32_t kept = release == RtcwRelease::kSingle ? int32_t{gc::kRtcwWeaponCount}
                                                       : int32_t{gc::kRtcwMpWeaponCount};
  if (weapon >= 0 && weapon < kept)
    now.value[gc::kRtcwCondWeapons][static_cast<size_t>(weapon / 32)] = 1u << (weapon % 32);
  now.value[gc::kRtcwCondMovetype][0] = 1u << movetype;
  return now;
}

std::string rtcw_film_holds(const RtcwFilmPerson& p) {
  struct Carries {
    std::string_view model, weapon;
  };
  constexpr Carries kOthers[] = {{"multi", "thompson"}, {"multi_axis", "mp40"},
                                 {"bj2", "thompson"},   {"officerss", "luger"},
                                 {"mechanic", "luger"}, {"trench", "mp40"}};
  const auto other = std::ranges::find(kOthers, p.model, &Carries::model);
  if (other != std::end(kOthers)) return std::string(other->weapon);
  if (p.character == 0) return "";
  const auto as = static_cast<gc::RtcwCastCharacter>(p.character);
  const int32_t first = gc::rtcw_cast_row(as).weapons[0];
  const auto it = std::ranges::find(kWeapons, first, &RtcwFilmWeapon::single);
  return first != 0 && it != std::end(kWeapons) ? it->name : "";
}

RtcwFilmPace rtcw_film_pace(const RtcwFilmPerson& p) {
  RtcwFilmPace out{kWalkSpeed, kRunSpeed};
  if (p.character == 0) return out;
  using enum gc::RtcwCastAttribute;
  const auto& pace = gc::rtcw_cast_row(static_cast<gc::RtcwCastCharacter>(p.character)).attributes;
  if (const float s = pace[static_cast<size_t>(kWalkingSpeed)]; s > 0) out.walk = s;
  if (const float s = pace[static_cast<size_t>(kRunningSpeed)]; s > 0) out.run = s;
  return out;
}

const char* rtcw_film_torn(const RtcwFilmPerson& p) {
  const auto wears = static_cast<gc::RtcwCastCharacter>(p.character);
  return wears == gc::RtcwCastCharacter::kZombie ? "world/ceramicbreak.wav" : "player/gibsplt1.wav";
}

RtcwFilmDress rtcw_film_dress(const RtcwFilmPerson& p, const std::string& asked) {
  if (asked.empty()) return {p.skin, p.head};
  const size_t cut = asked.find('/');
  const std::string skin = asked.substr(0, cut);
  return {skin, cut != std::string::npos ? asked.substr(cut + 1) : skin};
}

void each_rtcw_film_person(const SearchPath& files, bool match, const RtcwEachPerson& each) {
  if (match)
    each_match(files, each);
  else
    each_campaign(files, each);
}

void read_rtcw_film_people(const SearchPath& files, std::vector<FilmFigure>& figures,
                           std::vector<std::vector<FilmClip>>& clips) {
  Read out{figures, clips};
  const RtcwEachPerson add = [&](const std::string& name, std::shared_ptr<RtcwFilmPerson> p) {
    add_person(name, std::move(p), out);
  };
  SearchPath other;
  const bool more = open_rtcw_program(files, !files.multiplayer, other);
  const SearchPath* const campaign = !files.multiplayer ? &files : more ? &other : nullptr;
  const SearchPath* const match = files.multiplayer ? &files : more ? &other : nullptr;
  if (campaign != nullptr) each_rtcw_film_person(*campaign, false, add);
  if (match != nullptr) each_rtcw_film_person(*match, true, add);
}

}  // namespace shooters_edge::client
