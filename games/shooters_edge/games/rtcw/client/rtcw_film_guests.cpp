// Wolfenstein's people baked for another game's film (rtcw_film_guests.hpp).
//
// ge:summary Picks each lent Wolfenstein figure's runs by its animation script and bakes them
// ge:keywords rtcw film guests runs figure_bones bake held gun wolfanim script cross-game
// ge:skill shooter morph
// ge:test tests/rtcw_film_guests_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_film_guests.hpp"

#include <algorithm>
#include <cstdint>
#include <memory>
#include <utility>

#include "shooters_edge/classic/figure_bones.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_corpse_marks.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_film_people.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_scene.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_anim_play.hpp"

namespace shooters_edge::client {
namespace {
namespace gc = ge::classic;
using gc::RtcwRelease;
using gc::content::SearchPath;

constexpr std::string_view kPlayers = "models/players/";
// A run's frames: its clip's own up to the first number, a long clip's five a second up to the
// second, sampled evenly (the picture glides from one to the next). A film's whole cast shares
// what one buffer of the graphics card holds, 128 MB on the smallest: this is 1.5 to 3 a figure.
constexpr int32_t kOwnFrames = 16, kMostFrames = 48, kFrameMs = 200;

// What a run shows: the move the body makes, and over it an event of its script's (-1: none).
struct Ask {
  const char* name;
  int move;
  int event = -1;
  bool guarded = false;  // on his guard whatever he holds
};
constexpr Ask kAsks[] = {
    {"stand", gc::kRtcwMoveIdle},
    {"run", gc::kRtcwMoveRun, -1, true},
    {"attack", gc::kRtcwMoveIdle, gc::kRtcwEventFireWeapon, true},
    {"jump", gc::kRtcwMoveRun, gc::kRtcwEventJump, true},
    {"walk", gc::kRtcwMoveWalk},
    {"back", gc::kRtcwMoveWalkBack, -1, true},
    {"crouch", gc::kRtcwMoveIdleCrouched, -1, true},
    {"crwalk", gc::kRtcwMoveWalkCrouched, -1, true},
    {"swim", gc::kRtcwMoveSwim, -1, true},
    {"pain", gc::kRtcwMoveIdle, gc::kRtcwEventPain, true},
};
constexpr const char* kDeaths[] = {"deatha", "deathb", "deathc"};
constexpr uint16_t kNoClip = gc::kRtcwAnimToggle - 1;
constexpr uint32_t kDraws = 24;  // the script's deaths looked through for different ones

struct Run {
  std::string_view name;
  int legs, torso;  // the table's clips
  bool dies = false;
};

const gc::RtcwClip* clip_of(const RtcwFilmPerson& p, int n) {
  return n >= 0 && static_cast<size_t>(n) < p.table.clips.size()
             ? &p.table.clips[static_cast<size_t>(n)]
             : nullptr;
}

bool there(const RtcwFilmPerson& p, int n) {
  const gc::RtcwClip* const c = clip_of(p, n);  // a table may name clips its creature never had
  return c != nullptr && c->frames > 0;
}

// What `p` plays in each run with `gun` in his hands (null: nothing); a run he has no clip for is
// left out, all but standing.
std::vector<Run> runs_of(const RtcwFilmPerson& p, const RtcwFilmWeapon* gun) {
  const int32_t weapon = rtcw_weapon_number(gun, p.release);
  const bool easy = p.release == RtcwRelease::kSingle &&
                    (gun == nullptr || (!gun->streams && rtcw_film_pistol(*gun)));
  const int calm = easy                                               ? gc::kRtcwRelaxed
                   : p.release == RtcwRelease::kMulti || gun->streams ? gc::kRtcwCombat
                                                                      : gc::kRtcwAlert;
  const auto number = [](uint16_t part) { return static_cast<int>(part & ~gc::kRtcwAnimToggle); };
  std::vector<Run> out;
  out.reserve(std::size(kAsks) + std::size(kDeaths));
  // The run `a`, the script's `draw`th choice where it has several; no clips: it has none.
  const auto asked = [&](const Ask& a, uint32_t draw) {
    gc::RtcwAnimBody b;
    b.legs = b.torso = kNoClip;
    gc::RtcwAnimNow now = rtcw_film_holding(p.release, weapon, a.move);
    rtcw_play_move(p.script, p.table, 0, a.guarded ? gc::kRtcwCombat : calm, a.move, false, &now,
                   &b);
    if (a.event >= 0 &&
        rtcw_play_event(p.script, p.table, a.event, draw, false, true, now, &b).command == nullptr)
      return Run{a.name, -1, -1};
    const int legs = number(b.legs), torso = number(b.torso);
    if (there(p, legs)) return Run{a.name, legs, there(p, torso) ? torso : legs};
    return Run{a.name, there(p, torso) && !out.empty() ? out.front().legs : -1, torso};
  };
  for (const Ask& a : kAsks) {
    Run r = asked(a, 0);
    if (r.legs < 0 && out.empty()) r.legs = r.torso = std::max(p.idle, 0);
    if (r.legs >= 0) out.push_back(r);
  }
  std::vector<int> died;
  const auto dies = [&](int n) {
    if (died.size() < std::size(kDeaths) && std::ranges::find(died, n) == died.end())
      died.push_back(n);
  };
  for (uint32_t draw = 0; draw < kDraws; ++draw)
    if (const Run r = asked({"", gc::kRtcwMoveIdle, gc::kRtcwEventDeath, true}, draw); r.legs >= 0)
      dies(r.legs);
  for (size_t n = 0; n < p.table.clips.size() && died.empty(); ++n)
    if (p.table.clips[n].name.find("death") != std::string::npos && there(p, static_cast<int>(n)))
      dies(static_cast<int>(n));
  for (size_t i = 0; i < died.size(); ++i) out.push_back({kDeaths[i], died[i], died[i], true});
  return out;
}

// The clip that says how long `r` takes: its arms' where they do something of their own.
const gc::RtcwClip& led(const RtcwFilmPerson& p, const Run& r) {
  const gc::RtcwClip* const torso = clip_of(p, r.torso);
  return *(torso != nullptr ? torso : &p.table.clips.front());
}

// The runs as a film counts them: with the gun he has when nobody says another.
std::vector<FilmClip> counted(const RtcwFilmPerson& p, const std::vector<Run>& runs) {
  std::vector<FilmClip> out;
  out.reserve(runs.size());
  int first = 0;
  for (const Run& r : runs) {
    const gc::RtcwClip& c = led(p, r);
    const int32_t ms = std::max(c.duration_ms, c.frames * c.frame_ms);
    const int32_t n = std::clamp(std::max(std::min(c.frames, kOwnFrames), ms / kFrameMs), 1,
                                 std::min(std::max(c.frames, 1), kMostFrames));
    out.push_back({.name = std::string(r.name),
                   .first = first,
                   .count = n,
                   .seconds = std::max(0.05, ms / 1000.0),
                   .loops = !r.dies && c.loop_frames > 0});
    first += n;
  }
  return out;
}

const RtcwFilmWeapon* own_gun(const RtcwFilmPerson& p) {
  return rtcw_film_weapon(rtcw_film_holds(p));
}

// A figure's file as lent: his folder, and for a match's player his class's skin in it.
std::string file_of(const RtcwFilmPerson& p) {
  return std::string(kPlayers) + p.model + "/body_" + p.skin + ".skin";
}

// Whether a pack holds the model `name` ends in .md3 or packed smaller beside it.
bool in_files(const SearchPath& files, std::string_view name) {
  const size_t dot = name.rfind('.');
  if (dot == std::string_view::npos) return false;
  std::vector<uint8_t> store;
  const std::string smaller = std::string(name.substr(0, dot)) + ".mdc";
  return !gc::content::find_file(files, name, store).empty() ||
         !gc::content::find_file(files, smaller, store).empty();
}

bool is_match(std::string_view file) { return file.substr(kPlayers.size()).starts_with("multi"); }

}  // namespace

void lend_rtcw_people(const SearchPath& files, std::vector<FilmFigure>& figures,
                      std::vector<std::vector<FilmClip>>& clips) {
  const RtcwEachPerson add = [&](const std::string& name,
                                 const std::shared_ptr<RtcwFilmPerson>& p) {
    if (p->table.clips.empty()) return;
    clips.push_back(counted(*p, runs_of(*p, own_gun(*p))));
    const RtcwFilmPace pace = rtcw_film_pace(*p);
    figures.push_back({.name = name,
                       .model = file_of(*p),
                       .player = true,
                       .walk = pace.walk,
                       .run = pace.run,
                       .eyes = kRtcwFilmEyes,
                       .idle = "stand",
                       .holds = rtcw_film_holds(*p),
                       // A match's players hold their arms round a weapon whatever they carry.
                       .arms_hang = p->release == RtcwRelease::kMulti,
                       .torn = rtcw_film_torn(*p)});
  };
  each_rtcw_film_person(files, false, add);
  each_rtcw_film_person(files, true, add);
}

bool rtcw_open_guest(const SearchPath& files, const GuestLook& look, const std::string& file,
                     gc::content::OpenedModel& out, std::string& error) {
  if (!file.starts_with(kPlayers) || !file.ends_with(".skin"))
    return gc::content::open_model(files, file, out, error);
  out = {};
  error.clear();
  std::shared_ptr<const RtcwFilmPerson> who;
  each_rtcw_film_person(files, is_match(file),
                        [&](const std::string&, std::shared_ptr<RtcwFilmPerson> p) {
                          if (file_of(*p) == file) who = std::move(p);
                        });
  if (who == nullptr) {
    error = "no pack holds the clips and the script of " + file;
    return false;
  }
  const std::vector<RtcwSceneHeld> guns = rtcw_scene_held(RtcwRelease::kSingle);
  const auto cut = [&](const RtcwFilmWeapon& w) -> const std::string& {
    return guns[static_cast<size_t>(w.single)].gun;
  };
  const auto held = std::ranges::find_if(rtcw_film_weapons(), [&](const RtcwFilmWeapon& w) {
    return !look.held.empty() && cut(w) == look.held;
  });
  const RtcwFilmWeapon* const gun = held != rtcw_film_weapons().end() ? &*held : nullptr;
  std::string in_hand = look.held;
  if (gun != nullptr && who->release == RtcwRelease::kMulti) {
    const std::string_view own = gc::rtcw_mp_hand_model(gun->multi);
    if (in_files(files, own)) in_hand = own;  // a gun no pack cut for these hands: the campaign's
  }
  const std::vector<FilmClip> as = counted(*who, runs_of(*who, own_gun(*who)));
  const std::vector<Run> plays = runs_of(*who, gun);
  std::vector<gc::FigureRun> runs;
  runs.reserve(as.size());
  for (const FilmClip& c : as) {
    const auto it = std::ranges::find(plays, std::string_view(c.name), &Run::name);
    const Run& r = it != plays.end() ? *it : plays.front();  // not with this gun: he stands
    runs.push_back({.name = c.name,
                    .legs = led(*who, {r.name, r.legs, r.legs}).name,
                    .torso = led(*who, r).name,
                    .frames = c.count,
                    .once = !c.loops,
                    .armed = !r.dies});
  }
  const RtcwFilmDress worn = rtcw_film_dress(*who, look.skin);
  const std::string folder = std::string(kPlayers) + who->model + "/";
  return gc::figure_bones(
      files,
      {.folder = folder, .skin = worn.skin, .head = worn.head, .weapon = in_hand, .runs = runs},
      out, error);
}

std::string_view rtcw_file_marks(std::string_view file) {
  if (!file.starts_with(kPlayers)) return {};
  file.remove_prefix(kPlayers.size());
  const std::string_view marks = rtcw_corpse_marks(file.substr(0, file.find('/')));
  return marks == kHumanMarks ? std::string_view{} : marks;
}

}  // namespace shooters_edge::client
