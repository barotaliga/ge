// WHO CAN BE IN A FILM MADE IN RETURN TO CASTLE WOLFENSTEIN (client/movie/film_cast.hpp): the
// campaign's characters by their folder's name ("infantryss", "zombie", "bj2"), a match's players
// by side and class ("axis_soldier", "allied_medic"), the weapons, and what the game shows at a
// place. The film's scene is put into the frame as a server would tell it, and the game's own
// reading of a frame (rtcw_scene.hpp) makes the picture.
//
// - **Two programs.** A map of the campaign shows the campaign's characters, a match's map its
//   players: the packs of each are open only on its own maps. A figure of the other is left out.
// - **What a body plays** is worked out by the character's own animation script, from how it moves,
//   what it holds and whether it fired: at ease with empty hands or a pistol, alert with a longer
//   gun, fighting for a while after a shot. A clip the film names is played over that; one whose
//   name begins with `death` lays the whole body down.
// - **A skin** is a body's by its name in the folder ("default"), or a body's and a head's
//   ("default/hood1"). A figure nobody dresses wears the first its folder has.
//
// ge:summary Wolfenstein's characters, players, weapons and effects for films, put in its scene
// ge:keywords rtcw film cast rtcw_film_cast movie figures characters legs torso clips put-scene
// ge:skill shooter replay
// ge:test tests/rtcw_film_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_film.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "shooters_edge/classic/protocol/directions.hpp"
#include "shooters_edge/client/demos/demo_highlights.hpp"
#include "shooters_edge/client/movie/film_cast.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_demo_play.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_film_guests.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_film_people.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_scene.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_anim_play.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_cast_table.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_figure_load.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_figure_motion.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_fire.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_numbers.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"

namespace shooters_edge::client {
namespace {
namespace gc = ge::classic;
using gc::RtcwRelease;
using gc::content::SearchPath;
using ge::shooter::Vec3f;

constexpr int32_t kFirstMissile = 512;  // the entity numbers the film's own things take
constexpr int32_t kFirstStruck = 1 << 16;
constexpr int32_t kOwnEvent = 40;  // an entity's type past which it is an event alone
constexpr int32_t kMissileType = 3;
constexpr int32_t kNobody = gc::kRtcwEntityNone;
constexpr int32_t kIntoFlesh = 70, kIntoWall = 71, kBursts = 73, kInPieces = 90, kSmokes = 95;
constexpr double kToldS = 0.5;     // how long what struck is told
constexpr double kFightsS = 3;     // a body stays on its guard after a shot
constexpr double kStreamS = 0.25;  // a flame's or a bolt's share of one shot
constexpr double kPuffS = 0.12;    // between two puffs of smoke

constexpr const char* kBlast = "weapons/rocket/rocklx1a.wav";
using Weapon = RtcwFilmWeapon;
using Person = RtcwFilmPerson;

// Null for a body that is a model of the level's and nobody.
std::shared_ptr<const Person> person_of(const FilmBody& b) {
  return b.figure != nullptr ? rtcw_film_person(b.figure->name) : nullptr;
}

// ---- the scene --------------------------------------------------------------------------------

// "model/skin/head", as the level's book lists a look.
std::string look_of(const Person& p, const std::string& asked) {
  const RtcwFilmDress worn = rtcw_film_dress(p, asked);
  return p.model + "/" + worn.skin + "/" + worn.head;
}

// Whether the film leaves the body to itself, so that it stands and goes as its game has it.
bool left_alone(const FilmBody& b, const Person& p) {
  return b.upper < 0 || b.upper == p.idle || b.upper == p.walk || b.upper == p.run ||
         static_cast<size_t>(b.upper) >= p.table.clips.size();
}

// What the body plays now, its two parts as the game numbers them.
struct Plays {
  int32_t legs = 0, torso = 0;
  int32_t state = 0, moves = 0;
  bool dead = false;
};
Plays plays(const FilmBody& b, const Person& p, int32_t weapon) {
  Plays out;
  const bool goes = b.moving && b.legs >= 0;
  out.moves = goes && b.legs == p.run    ? gc::kRtcwMoveRun
              : goes && b.legs == p.walk ? gc::kRtcwMoveWalk
                                         : gc::kRtcwMoveIdle;
  const bool fought = b.fired_s >= 0 && b.fired_s < kFightsS;
  // A gun that streams is heavy: it is carried level at the hip, as in a fight, from the start.
  const Weapon* const holds = b.held != nullptr ? rtcw_film_weapon(b.held->name) : nullptr;
  const bool heavy = holds != nullptr && holds->streams;
  const bool pistol = holds != nullptr && rtcw_film_pistol(*holds);
  out.state = p.release == RtcwRelease::kMulti || fought || heavy         ? gc::kRtcwCombat
              : (weapon != 0 && !pistol) || out.moves == gc::kRtcwMoveRun ? gc::kRtcwAlert
                                                                          : gc::kRtcwRelaxed;
  gc::RtcwAnimBody body;
  gc::RtcwAnimNow now = rtcw_film_holding(p.release, weapon, out.moves);
  rtcw_play_move(p.script, p.table, b.slot, out.state, out.moves, false, &now, &body);
  if (b.fired_s >= 0) {
    gc::RtcwAnimBody shoots = body;
    const gc::RtcwAnimPlayed shot =
        rtcw_play_event(p.script, p.table, gc::kRtcwEventFireWeapon, static_cast<uint32_t>(b.fires),
                        false, true, now, &shoots);
    if (shot.command != nullptr && b.fired_s * 1000 < shot.command->duration[0]) {
      body = shoots;
      if (b.fires % 2 != 0) body.torso ^= gc::kRtcwAnimToggle;
    }
  }
  out.legs = body.legs, out.torso = body.torso;
  // A clip the film asks for goes over what the body does by itself.
  if (left_alone(b, p)) return out;
  out.torso = b.upper;
  out.dead = p.table.clips[static_cast<size_t>(b.upper)].name.starts_with("death");
  if (out.dead || !goes) out.legs = b.upper;
  return out;
}

// What the film moves of `b`, its arms let down where it has nothing in its hands: a match's
// players hold them round a weapon whatever they carry, the campaign's people stand at ease.
std::shared_ptr<const MovedBody> moves(const FilmBody& b, const Person& p) {
  if (p.release != RtcwRelease::kMulti || b.held != nullptr || b.death.told() || !left_alone(b, p))
    return b.moved;
  MovedBody hangs = b.moved != nullptr ? *b.moved : MovedBody{};
  hangs.arms_hang = true;
  return std::make_shared<const MovedBody>(std::move(hangs));
}

gc::RtcwTrajectory resting(float x, float y, float z) {
  gc::RtcwTrajectory t;
  t.base[0] = x, t.base[1] = y, t.base[2] = z;
  return t;
}
gc::RtcwTrajectory resting(const Vec3f& at) { return resting(at.x, at.y, at.z); }

int32_t numbered(int32_t event, RtcwRelease release) {
  return release == RtcwRelease::kSingle ? event : gc::rtcw_mp_event(event);
}

gc::RtcwEntityState body_told(const FilmBody& b, const Person& p) {
  const Weapon* const holds = b.held != nullptr ? rtcw_film_weapon(b.held->name) : nullptr;
  const int32_t weapon = rtcw_weapon_number(holds, p.release);
  const Plays now = plays(b, p, weapon);
  gc::RtcwEntityState s;
  s.number = s.client = b.slot;
  s.type = gc::kRtcwTypePlayer;
  s.pos = resting(b.origin);
  s.apos = resting(-b.look_pitch, b.look_yaw, 0);
  s.angles2[1] = std::remainder(b.yaw - b.look_yaw, 360.0f);
  s.ground_entity = gc::kRtcwEntityWorld;
  s.legs_anim = now.legs, s.torso_anim = now.torso;
  s.ai_state = now.state, s.anim_move = now.moves;
  s.ai_character = p.character;
  if (now.dead) {
    s.flags |= gc::kRtcwFlagDead;
    return s;
  }
  s.solid = 18 | 24 << 8 | (48 + 32) << 16;  // half as wide, below and above its middle
  s.weapon = b.death.told() ? 0 : weapon;    // the dead let go of it
  if (holds == nullptr || s.weapon == 0) return s;
  if (holds->streams && b.fired_s >= 0 && b.fired_s < kStreamS) s.flags |= gc::kRtcwFlagBurns;
  const int32_t fires = p.release == RtcwRelease::kSingle ? int32_t{gc::kRtcwSpEventFire}
                                                          : int32_t{gc::kRtcwMpEventFire};
  s.event_sequence = b.fires;
  for (int32_t n = std::max(0, b.fires - gc::kRtcwMaxEvents); n < b.fires; ++n)
    s.events[n % gc::kRtcwMaxEvents] = fires;
  return s;
}

// The byte the direction `way` is told by.
int32_t facing(const Vec3f& way) {
  const float d[3] = {way.x, way.y, way.z};
  return gc::protocol::direction_index(d);
}

gc::RtcwEntityState struck(int32_t number, int32_t event, const Vec3f& at, RtcwRelease release) {
  gc::RtcwEntityState s;
  s.number = number;
  s.type = kOwnEvent + numbered(event, release);
  s.pos = resting(at);
  s.other_entity = s.other_entity2 = kNobody;
  return s;
}

// The body a shot that ends at `at` ends in, never the one that fired it; null: none.
const FilmBody* struck_body(const FilmScene& film, const Vec3f& at, int by) {
  constexpr float kWide = 26, kDeep = 30, kHigh = 60;
  for (const FilmBody& b : film.bodies)
    if (b.id != by && std::hypot(at.x - b.origin.x, at.y - b.origin.y) < kWide &&
        at.z > b.origin.z - kDeep && at.z < b.origin.z + kHigh)
      return &b;
  return nullptr;
}

using Told = std::vector<gc::RtcwEntityState>;

// Whoever was blown apart, told once as the game tells it.
void death_told(const FilmBody& b, RtcwRelease release, Told& out) {
  if (!b.death.told() || !b.death.gibbed || b.death.since_s > kToldS) return;
  gc::RtcwEntityState s = struck(b.slot, kInPieces, b.origin, release);
  s.event_parm = facing({0, 0, 1});
  out.push_back(s);
}

void shot_told(const FilmShown& w, const FilmScene& film, int32_t now, RtcwRelease release,
               Told& out) {
  const Weapon* const gun = rtcw_film_weapon(w.shot->name);
  const int32_t weapon = rtcw_weapon_number(gun, release);
  if (weapon == 0) return;
  const Vec3f way = w.to - w.from;
  if (w.age_s < w.flight_s) {
    gc::RtcwEntityState& s = out.emplace_back();
    s.number = kFirstMissile + w.id;
    s.type = kMissileType;
    s.weapon = weapon;
    s.pos = resting(w.at);
    s.pos.kind = gc::kRtcwTrLinear;
    s.pos.time = now;
    s.pos.delta[0] = w.vel.x, s.pos.delta[1] = w.vel.y, s.pos.delta[2] = w.vel.z;
    s.ground_entity = s.other_entity = s.other_entity2 = kNobody;
    return;
  }
  if (w.age_s - w.flight_s > kToldS || (gun->streams && gun->single != gc::kRtcwWeaponVenom))
    return;
  const int32_t number = kFirstStruck + (w.id << 6);
  if (gun->speed > 0) {
    gc::RtcwEntityState s = struck(number, kBursts, w.to, release);
    s.weapon = weapon;
    s.event_parm = facing({0, 0, 1});
    out.push_back(s);
    return;
  }
  const float far = std::sqrt(way.x * way.x + way.y * way.y + way.z * way.z);
  constexpr float kArm = 90;
  if (far <= 0 || (gun->single == gc::kRtcwWeaponKnife && far > kArm)) return;
  const FilmBody* const into = struck_body(film, w.to, w.by);
  gc::RtcwEntityState s = struck(number, into != nullptr ? kIntoFlesh : kIntoWall, w.to, release);
  s.event_parm = into != nullptr ? into->slot : facing(way * (-1 / far));
  for (const FilmBody& b : film.bodies)
    if (b.id == w.by) s.other_entity = b.slot;
  out.push_back(s);
}

void effect_told(const FilmShown& w, RtcwRelease release, Told& out) {
  const DemoEffect& shows = w.effect->shows;
  const int32_t number = kFirstStruck + (w.id << 6);
  if (shows.code != kSmokes) {
    if (w.age_s > kToldS) return;
    gc::RtcwEntityState s = struck(number, shows.code, w.from, release);
    if (shows.count >= 0)
      s.weapon =
          rtcw_weapon_number(&rtcw_film_weapons()[static_cast<size_t>(shows.count)], release);
    s.event_parm = shows.code == kIntoFlesh ? kNobody : facing({0, 0, 1});
    out.push_back(s);
    return;
  }
  // Smoke is a puff after another, each told once.
  constexpr int32_t kWhite = 4;
  const double until = std::min(w.age_s, w.effect->seconds);
  const int first = std::max(0, static_cast<int>(std::ceil((w.age_s - kToldS) / kPuffS)));
  for (int n = first; n * kPuffS <= until; ++n) {
    gc::RtcwEntityState s = struck(number * 64 + n, kSmokes, w.from, release);
    s.origin[0] = w.from.x, s.origin[1] = w.from.y, s.origin[2] = w.from.z;
    s.origin2[2] = 1;
    s.density = kWhite;
    s.angles2[0] = 16, s.angles2[1] = 90, s.angles2[2] = 60;  // its size, then grown; its rise
    s.time = 2500;
    out.push_back(s);
  }
}

// The weapon at the eyes of `b`, whose picture this is.
RtcwHeldTold hand_told(const FilmBody& b, const gc::RtcwEntityState& told, RtcwRelease release,
                       int32_t now) {
  constexpr double kHandS = 1.2;
  RtcwHeldTold h;
  h.weapon = rtcw_play_held(release, told.weapon);
  h.shown = h.weapon != 0;
  h.firing = (told.flags & gc::kRtcwFlagBurns) != 0;
  if (b.fired_s >= 0) {
    h.shot_at_ms = now - static_cast<int32_t>(b.fired_s * 1000);
    if (b.fired_s < kHandS) {
      h.anim = gc::kRtcwHandsAttack1 | (b.fires % 2 != 0 ? gc::kRtcwAnimToggle : 0);
      h.shooting = true;
    }
  }
  h.lit_at[0] = b.origin.x, h.lit_at[1] = b.origin.y, h.lit_at[2] = b.origin.z;
  h.velocity[0] = b.velocity.x, h.velocity[1] = b.velocity.y, h.velocity[2] = b.velocity.z;
  if (b.moving) {
    h.sway.speed = std::hypot(b.velocity.x, b.velocity.y);
    constexpr float kStepMs = 330;  // from one footfall to the next
    const float steps = static_cast<float>(now) / kStepMs;
    h.sway.odd_step = static_cast<int>(steps) % 2 != 0;
    h.sway.bob = std::sin((steps - std::floor(steps)) * 3.14159265f);
  }
  return h;
}

// The level's book with the film's people in it. The looks the level itself lists go when somebody
// new comes: they are nobody's.
void list_people(const FilmScene& film, RtcwDemoView& v, DemoState& s) {
  std::vector<std::string> looks(static_cast<size_t>(s.figure_keys.size()));
  bool all = true;
  const auto row_of = [](const RtcwSceneBook& book, const std::string& look) {
    const auto it = std::find(book.figures.begin(), book.figures.end(), look);
    return it != book.figures.end() ? static_cast<int32_t>(it - book.figures.begin()) : 0;
  };
  const auto slot_of = [&](const FilmBody& b) { return static_cast<size_t>(b.slot); };
  for (const FilmBody& b : film.bodies) {
    const std::shared_ptr<const Person> p = person_of(b);
    if (p == nullptr || p->release != v.release || slot_of(b) >= looks.size()) continue;
    looks[slot_of(b)] = look_of(*p, b.skin);
    const int32_t row = row_of(*v.book, looks[slot_of(b)]);
    all =
        all && row > 0 && slot_of(b) < v.book->look_of.size() && v.book->look_of[slot_of(b)] == row;
    s.names[slot_of(b)] = b.name;
  }
  if (all) return;
  auto book = std::make_shared<RtcwSceneBook>(*v.book);
  book->figures.resize(1);
  book->look_of.assign(std::max(book->look_of.size(), looks.size()), 0);
  for (size_t k = 0; k < looks.size(); ++k) {
    if (looks[k].empty()) continue;
    if (row_of(*book, looks[k]) == 0) book->figures.push_back(looks[k]);
    book->look_of[k] = row_of(*book, looks[k]);
  }
  for (std::string& key : s.figure_keys) key.clear();
  for (size_t k = 0; k < std::min(s.figure_keys.size(), book->figures.size()); ++k)
    s.figure_keys[k] = book->figures[k];
  v.book = std::move(book);
}

void put(const FilmScene& film, DemoState& s) {
  const RtcwDemoView* const was = rtcw_demo_view(s);
  if (was == nullptr || was->book == nullptr) return;
  auto view = std::make_shared<RtcwDemoView>(*was);
  list_people(film, *view, s);
  const int32_t now = view->time_ms += static_cast<int32_t>(film.t * 1000);
  std::erase_if(view->entities,
                [](const gc::RtcwEntityState& e) { return e.type == gc::kRtcwTypePlayer; });
  if (film.bare) view->entities.clear();  // nothing of the level's stands on a page
  RtcwHeldTold hand;
  int32_t eyes = -1;
  for (const FilmBody& b : film.bodies) {
    const std::shared_ptr<const Person> p = person_of(b);
    if (p == nullptr || p->release != view->release) continue;
    const gc::RtcwEntityState& told = view->entities.emplace_back(body_told(b, *p));
    if (b.id != film.eyes) continue;
    eyes = b.slot;
    hand = hand_told(b, told, view->release, now);
  }
  for (const FilmShown& w : film.shown)
    if (w.shot != nullptr)
      shot_told(w, film, now, view->release, view->entities);
    else if (w.effect != nullptr)
      effect_told(w, view->release, view->entities);
  for (const FilmBody& b : film.bodies) death_told(b, view->release, view->entities);
  view->scene.hand = hand;
  rtcw_scene(*view->book,
             {.entities = view->entities,
              .time_ms = now,
              .own_client = eyes,
              .wire = view->release == RtcwRelease::kMulti,
              .worn = view->worn,
              .tags = view->tags.get()},
             &view->scene);
  if (film.bare) view->scene.columns.clear();
  view->scene.people = view->book->figures;
  for (RtcwSceneFigure& f : view->scene.figures)
    for (const FilmBody& b : film.bodies)
      if (b.slot == f.entity)
        if (const std::shared_ptr<const Person> p = person_of(b); p != nullptr)
          f.death = b.death, f.moved = moves(b, *p);
  s.module_view = std::move(view);
}

void outside(DemoState& s) {
  const RtcwDemoView* const was = rtcw_demo_view(s);
  if (was == nullptr) return;
  auto view = std::make_shared<RtcwDemoView>(*was);
  for (RtcwSceneFigure& f : view->scene.figures) f.own = false;
  view->scene.hand = {};
  s.module_view = std::move(view);
}

// The body, its weapon and its head go by one direction; its legs stay turned off it as they were.
void face(DemoState& s, int slot, const ge::shooter::Vec3f& look) {
  const RtcwDemoView* const was = rtcw_demo_view(s);
  if (was == nullptr) return;
  auto view = std::make_shared<RtcwDemoView>(*was);
  for (RtcwSceneFigure& f : view->scene.figures)
    if (f.entity == slot && !f.dead) f.angles[0] = look.x, f.angles[1] = look.y;
  s.module_view = std::move(view);
}

// A player of the recording whose face or limbs the film moves.
void move(DemoState& s, int slot, const std::shared_ptr<const MovedBody>& moved) {
  const RtcwDemoView* const was = rtcw_demo_view(s);
  if (was == nullptr) return;
  auto view = std::make_shared<RtcwDemoView>(*was);
  for (RtcwSceneFigure& f : view->scene.figures)
    if (f.entity == slot && !f.dead) f.moved = moved;
  s.module_view = std::move(view);
}

// ---- the trace --------------------------------------------------------------------------------

// Each figure's parts moved as the drawer moves them, by a memory of the trace's own.
struct Traced {
  std::map<int32_t, gc::RtcwFigureMotion> motions;
  std::map<std::string, std::unique_ptr<gc::RtcwFigure>> looks;  // null: its files do not read
};

const gc::RtcwFigure* look_read(Traced& t, const std::string& look, RtcwRelease release,
                                const SearchPath& files) {
  const auto [it, fresh] = t.looks.try_emplace(look);
  const size_t one = look.find('/'), two = look.rfind('/');
  if (!fresh || one == std::string::npos || two == one) return it->second.get();
  auto figure = std::make_unique<gc::RtcwFigure>();
  std::string why;
  const auto find = [&](const std::string& name, std::vector<uint8_t>& store) {
    return gc::content::find_file(files, name, store);
  };
  if (gc::load_rtcw_figure(find, look.substr(0, one), look.substr(one + 1, two - one - 1),
                           look.substr(two + 1),
                           release == RtcwRelease::kSingle ? gc::RtcwFigureFallback::kSinglePlayer
                                                           : gc::RtcwFigureFallback::kTeam,
                           release, figure.get(), &why))
    it->second = std::move(figure);
  return it->second.get();
}

// The clip `frame` is out of: the one played, or the one before while its last frame is held.
std::string clip_shown(const gc::RtcwAnimTable& table, int32_t anim, int32_t frame) {
  const auto holds = [frame](const auto& c) {
    return frame >= c.first && frame < c.first + std::max(c.frames, 1);
  };
  const auto played = static_cast<size_t>(anim & ~int32_t{gc::kRtcwAnimToggle});
  if (played < table.clips.size() && holds(table.clips[played])) return table.clips[played].name;
  const auto held = std::ranges::find_if(table.clips, holds);
  return held != table.clips.end() ? std::string(held->name) : std::string();
}

void tell(const DemoState& s, const SearchPath& files, std::shared_ptr<void>& memory,
          std::vector<FilmPart>& out) {
  const RtcwDemoView* const view = rtcw_demo_view(s);
  if (view == nullptr || view->book == nullptr) return;
  if (memory == nullptr) memory = std::make_shared<Traced>();
  Traced& traced = *static_cast<Traced*>(memory.get());
  for (const RtcwSceneFigure& f : view->scene.figures) {
    const auto row = static_cast<size_t>(f.look);
    if (row >= view->book->figures.size()) continue;
    const std::string& look = view->book->figures[row];
    const gc::RtcwFigure* const figure = look_read(traced, look, view->release, files);
    if (figure == nullptr) continue;
    const auto entry = traced.motions.try_emplace(f.entity);
    const bool fresh = entry.second;
    gc::RtcwFigurePose pose;
    step_rtcw_motion(entry.first->second, f, *figure, view->scene.time_ms, [] { return 0; }, &pose);
    const std::string who =
        "figure " + std::to_string(f.entity) + " " + player_name(s.names, f.entity);
    const auto part = [&, fresh](const char* piece, int32_t anim,
                                 const ge::morph::FramePair& frames,
                                 const ge::gen3::FigureAxes& axes, float over) {
      constexpr float kDegrees = 57.29577951f;
      FilmPart p;
      p.name = who + " " + piece;
      p.model = "models/players/" + look;
      p.animation = clip_shown(figure->table, anim, frames.to);
      p.origin = {f.origin[0], f.origin[1], f.origin[2]};
      p.angles = {-std::asin(std::clamp(axes[0][2], -1.0f, 1.0f)) * kDegrees,
                  std::remainder(std::atan2(axes[0][1], axes[0][0]) * kDegrees + over, 360.0f), 0};
      p.frame = frames.to, p.last_frame = frames.from;
      p.mix = static_cast<double>(1 - frames.part);
      p.moved = fresh;
      p.carried = f.death.told();  // thrown: no feet on the ground
      out.push_back(std::move(p));
      return out.back().angles.y;
    };
    const float legs = part("legs", f.legs_anim, pose.legs_frames, pose.legs_axes, 0);
    part("torso", f.torso_anim, pose.torso_frames, pose.torso_axes, legs);  // it turns on the legs
  }
  for (const RtcwSceneModel& m : view->scene.models)
    if (m.flies)
      out.push_back({.name = "#" + std::to_string(m.entity) + " shot",
                     .origin = {m.origin[0], m.origin[1], m.origin[2]}});
}

// `weapon`: the one whose burst it is.
FilmEffect effect(const char* name, double seconds, int32_t event, const char* weapon,
                  const char* sound) {
  FilmEffect e;
  e.name = name, e.seconds = seconds, e.sound = sound;
  const Weapon* const bursts = rtcw_film_weapon(weapon);
  e.shows.code = event;
  e.shows.count = bursts != nullptr ? static_cast<int>(bursts - rtcw_film_weapons().data()) : -1;
  return e;
}

}  // namespace

void rtcw_film_cast(FilmCast& cast) {
  cast.read = &read_rtcw_film_people;
  cast.lend = &lend_rtcw_people;
  cast.put = &put;
  cast.outside = &outside;
  cast.face = &face;
  cast.moved = &move;
  cast.tell = &tell;
  const std::vector<RtcwSceneHeld> guns = rtcw_scene_held(RtcwRelease::kSingle);
  for (const Weapon& w : rtcw_film_weapons()) {
    FilmShot& s = cast.shots.emplace_back();
    s.name = w.name, s.speed = w.speed, s.sound = w.sound, s.lands_sound = w.lands;
    s.missile = w.flies;
    s.carried = guns[static_cast<size_t>(w.single)].gun;
    s.lands.kind = *w.flies != 0 ? DemoEffectKind::explosion : DemoEffectKind::gunshot;
    s.lands.count = 1;
  }
  cast.effects = {
      effect("explosion", 1, kBursts, "panzerfaust", kBlast),
      effect("grenade", 1, kBursts, "grenade", kBlast),
      effect("dynamite", 1.5, kBursts, "dynamite", "weapons/dynamite/dynamite_exp.wav"),
      effect("blood", 0.5, kIntoFlesh, "", nullptr),
      effect("smoke", 3, kSmokes, "", nullptr),
  };
}

}  // namespace shooters_edge::client
