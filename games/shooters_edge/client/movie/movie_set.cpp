// A film's own scenes (movie_set.hpp).
//
// ge:summary MovieSet: a film's figures, shots and effects written into an empty level's frame
// ge:keywords movie-set movie_set record_set read_cast stage_cast actors missile film-effects
// ge:skill shooter replay render
// ge:test tests/shooters_edge_movie_set_test.cpp
#include "shooters_edge/client/movie/movie_set.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <system_error>

#include "server/hosted.hpp"
#include "shooters_edge/classic/content/game_homes.hpp"
#include "shooters_edge/classic/vweps.hpp"
#include "shooters_edge/client/demos/demo_players.hpp"
#include "shooters_edge/client/figures/front_face.hpp"
#include "shooters_edge/client/figures/guest_model.hpp"
#include "shooters_edge/client/figures/moved_body.hpp"
#include "shooters_edge/client/figures/told_death.hpp"
#include "shooters_edge/client/listen/host_dedicated.hpp"
#include "shooters_edge/client/movie/film_guests.hpp"
#include "shooters_edge/net/net_module.hpp"

namespace shooters_edge::client {

namespace gm = ge::movie;
using ge::core::Vec3;

namespace {

constexpr int kSetPort = 27990;  // the first tried, away from the games' own
constexpr double kDegrees = 180 / 3.14159265358979323846;
constexpr int kQ2Look = 255;       // a Quake II player's model and weapon: "his own"
constexpr double kReach = 2048;    // a shot aimed at nobody lands no further than this
constexpr double kChest = 0.35;    // a shot leaves this share of the eyes' height over the middle
constexpr double kHand = 18;       // and this far ahead of him, units
constexpr double kFlashS = 0.1;    // a gun's flash
constexpr int kFlashBit = 2;       // the protocol's
constexpr int kMostActors = 1024;  // entity numbers kept for the figures, the pieces after them
constexpr int kGuestHeld = 512;    // a guest's weapon: its bearer's number and this
constexpr int kMostGibs = 512;     // and for those, the missiles after them

sh::Vec3f map_place(const Vec3& p) {
  return {static_cast<float>(p.x), static_cast<float>(p.z), static_cast<float>(p.y)};
}

Vec3 along(const Vec3& a, const Vec3& b, double share) {
  return {a.x + (b.x - a.x) * share, a.y + (b.y - a.y) * share, a.z + (b.z - a.z) * share};
}

double apart(const Vec3& a, const Vec3& b) {
  return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) +
                   (a.z - b.z) * (a.z - b.z));
}

// Which death of the film's this is: the chances of it are drawn from it.
uint32_t seed_of(const gm::ActorTrack& who, const gm::Death& d) {
  const auto ms = static_cast<uint32_t>(std::lround(d.from_s * 1000));
  return static_cast<uint32_t>(who.line) * 7919u + ms * 2u + 1u;
}

// How `a` died, for a body or pieces; not told when it lives or an animation shows it.
// `bodies`: one blown apart tears as a body.
ToldDeath told(const gm::Plan& plan, const gm::ActorMoment& a, bool bodies) {
  ToldDeath d;
  if (a.dead == nullptr || a.dead->how == gm::Death::How::clip) return d;
  d.since_s = std::max(0.0, a.dead_s);
  d.gibbed = a.dead->how == gm::Death::How::gibbed;
  d.body = !d.gibbed || bodies;
  d.pose_s = a.legs.at_s;
  d.push = map_place(a.dead->push), d.velocity = map_place(a.dead->vel);
  d.seed = seed_of(plan.actors[static_cast<size_t>(a.actor)], *a.dead);
  return d;
}

// Its mouth, and its head turned from the way its body goes to whoever it looks at; a small nod
// goes with the words, never the same twice.
ToldFace face(const gm::Plan& plan, const gm::ActorMoment& a, double t) {
  constexpr double kNod = 3.2, kEase = 0.35;  // degrees; s into the words and out of them
  ToldFace f;
  const double turn = std::remainder((a.yaw - a.look_yaw) * kDegrees, 360.0);
  const double up = a.look_pitch * kDegrees;
  f.mouth = static_cast<float>(a.mouth);
  f.looks = std::abs(turn) > 0.05 || std::abs(up) > 0.05;
  f.yaw = static_cast<float>(turn), f.pitch = static_cast<float>(up);
  for (const gm::Speech& s : plan.actors[static_cast<size_t>(a.actor)].speech) {
    const double from = plan.clock.at(s.from_s), to = plan.clock.at(s.to_s);
    if (t <= from || t >= to) continue;
    const double in = std::min({1.0, (t - from) / kEase, (to - t) / kEase});
    const double wave = 0.6 * std::sin((t - from) * 5.1) + 0.4 * std::sin((t - from) * 8.3 + 1);
    f.nod = static_cast<float>(kNod * in * in * (3 - 2 * in) * wave);
  }
  f.moved = moved_body(a.face, a.limbs);
  f.told = f.looks || f.mouth > 0 || f.nod != 0 || f.moved != nullptr;
  return f;
}

double clip_length(const FilmClip& c) { return c.seconds > 0 ? c.seconds : c.count * kFilmFrameS; }

// Whether `a`'s arms are only carried along by what its legs do: a wave or a taunt is the arms'
// own.
bool idle_arms(std::span<const FilmClip> clips, const gm::ActorMoment& a) {
  const int is = a.upper.clip >= 0 ? a.upper.clip : a.legs.clip;
  if (is < 0 || static_cast<size_t>(is) >= clips.size()) return true;
  constexpr std::string_view kLegs[] = {"stand", "idle", "walk", "run",  "back",
                                        "swim",  "jump", "land", "turn", "crouch"};
  return std::ranges::any_of(kLegs, [&](std::string_view w) {
    return clips[static_cast<size_t>(is)].name.starts_with(w);
  });
}

// The name a guest's figure is on the model list by: dressed for a player, else its plain file.
// A weapon that is no file of its figure's own folder is made into the figure.
std::string guest_body(const FilmFigure& f, const gm::ActorLine& who, const FilmShot* held) {
  if (!f.player) return f.model;
  GuestLook look{.skin = who.skin, .colours = who.colours};
  if (held != nullptr && held->home == f.home && !held->carried.starts_with('#'))
    look.held = held->carried;
  return guest_model(f.home, look, f.model);
}

// And the weapon in its hand, where its game draws that as a model of its own ("#w_...": a file of
// the player's folder); "": none.
std::string guest_weapon(const FilmFigure& f, const gm::ActorLine& who, const FilmShot* held) {
  if (held == nullptr || held->home != f.home || !f.player || !held->carried.starts_with('#'))
    return {};
  const std::string folder = f.model.substr(0, f.model.rfind('/') + 1);
  return guest_model(f.home, {.skin = who.skin}, folder + held->carried.substr(1));
}

// One of the film's fires, the `nth` of what it throws: where from, where to and how long it flies.
struct Fired {
  const FilmShot* shot = nullptr;
  Vec3 from{0, 0, 0}, to{0, 0, 0};
  double leaves_s = 0, flight_s = 0;  // after the fire; from then until it lands
};

// The film's figure of `a`; null: none.
const FilmFigure* figure_of(const FilmCast& cast, const gm::ActorTrack& a) {
  return a.who != nullptr ? cast.figure(a.who->figure) : nullptr;
}

Fired fired(const FilmCast& cast, const gm::Plan& plan, const gm::Happening& h, size_t nth,
            const MovieSet::Trace& clear) {
  Fired f;
  const FilmFigure* const by = figure_of(cast, plan.actors[static_cast<size_t>(h.actor)]);
  const std::string_view home = by != nullptr ? std::string_view(by->home) : std::string_view();
  f.shot = cast.shot(h.name, home);
  for (const FilmShot& s : cast.shots)
    if (f.shot == nullptr && !home.empty() && s.home == home && !s.missile.empty()) f.shot = &s;
  if (f.shot == nullptr && !cast.shots.empty())
    f.shot = &cast.shots[std::min<size_t>(1, cast.shots.size() - 1)];
  const gm::Moment then = gm::moment_at(plan, h.from_s);
  const auto who = std::find_if(then.actors.begin(), then.actors.end(),
                                [&](const gm::ActorMoment& a) { return a.actor == h.actor; });
  if (who == then.actors.end()) {
    f.shot = nullptr;
    return f;
  }
  const gm::Figure* fig = plan.actors[static_cast<size_t>(h.actor)].figure;
  const double eyes = fig != nullptr ? fig->eyes : 22;
  Vec3 way{std::sin(who->yaw), 0, std::cos(who->yaw)};
  f.from = {who->pos.x + way.x * kHand, who->pos.y + eyes * kChest, who->pos.z + way.z * kHand};
  if (nth < f.shot->thrown.size()) {
    const sh::Vec3f& at = f.shot->thrown[nth].from;
    f.leaves_s = f.shot->thrown[nth].at_s;
    const Vec3 left{-way.z, 0, way.x};
    f.from = {who->pos.x + way.x * double(at.x) + left.x * double(at.y), who->pos.y + double(at.z),
              who->pos.z + way.z * double(at.x) + left.z * double(at.y)};
  }
  if (h.aimed) {
    const double d = std::max(1.0, apart(f.from, h.to));
    way = {(h.to.x - f.from.x) / d, (h.to.y - f.from.y) / d, (h.to.z - f.from.z) / d};
    f.to = h.to;
  }
  if (!h.aimed) f.to = {f.from.x + way.x * kReach, f.from.y, f.from.z + way.z * kReach};
  if (clear) f.to = along(f.from, f.to, clear(f.from, f.to));
  if (!f.shot->missile.empty() ||
      (cast.put != nullptr && f.shot->home.empty() && f.shot->speed > 0))
    f.flight_s = std::min(kShotMostS, apart(f.from, f.to) / static_cast<double>(f.shot->speed));
  return f;
}

}  // namespace

bool record_set(const std::string& game, const std::string& basedir, const std::string& folder,
                const std::string& map, const std::string& file, std::string& error) {
  const net::NetModule* module = net::net_module(game);
  if (module == nullptr) module = net::home_net_module();
  if (module == nullptr || module->server_game == nullptr) {
    error = "this game has no server of its own to set a level up with";
    return false;
  }
  char seconds[16];
  std::snprintf(seconds, sizeof seconds, "%.2f", kSetS);
  // A socket no one is told of, on this computer alone: a match with none has no recording.
  const std::string here = "127.0.0.1";
  const int port = free_port(kSetPort, here);
  if (port == 0) {
    error = "no port is free on this computer to set the level up on";
    return false;
  }
  std::vector<std::string> args = {"--root=" + basedir, "--port=" + std::to_string(port),
                                   "--map=" + map,      "--for=" + std::string(seconds),
                                   "--record=" + file,  "--status=0"};
  for (const auto& [name, value] : {std::pair<std::string, std::string>{"fs_basegame", game},
                                    {"net_ip", here},
                                    {"sv_master", ""},
                                    {"sv_visibility", "lan"}})
    args.insert(args.end(), {"+set", name, value});
  if (const std::string keep = ge::classic::content::kept_root(basedir); !keep.empty())
    args.push_back("--keep=" + keep);
  if (!folder.empty()) args.insert(args.begin() + 1, "--mod=" + folder);
  std::string said;
  ge::server::HostedRun run;
  const auto lines = [&](std::string_view line, bool bad) {
    if (bad && said.empty()) said = line;
  };
  if (!run.open(args, module->server_game(), lines, error)) return false;
  // Its clock is run ahead of the wall's: the level is ready in a moment.
  auto now = std::chrono::steady_clock::now();
  for (int i = 0; i < 4000 && run.step(now); i++) now += std::chrono::milliseconds(10);
  const int code = run.close();
  std::error_code ec;
  if (code != 0 || std::filesystem::file_size(file, ec) == 0 || ec) {
    error = said.empty() ? "the level " + map + " could not be set up" : said;
    return false;
  }
  return true;
}

bool read_cast(const ClientModule* module, const GameAdapter& adapter, const SearchPath& files,
               ReadCast& out) {
  out = {};
  if (module == nullptr || module->film_cast == nullptr) return false;
  FilmCast all;
  module->film_cast(all);
  out.cast.shots = std::move(all.shots);
  out.cast.effects = std::move(all.effects);
  out.cast.read = all.read;
  out.cast.put = all.put;
  out.cast.outside = all.outside;
  out.cast.face = all.face;
  out.cast.moved = all.moved;
  out.cast.tell = all.tell;
  out.cast.pieces = all.pieces;
  out.cast.taken = all.taken;
  if (all.read != nullptr) {
    all.read(files, out.cast.figures, out.clips);
    return !out.cast.figures.empty();
  }
  for (FilmFigure& f : all.figures) {
    OpenedModel model;
    std::string why;
    if (!adapter.open_model(adapter, files, f.model, model, why) ||
        model.form != ge::classic::content::ModelForm::morph)
      continue;
    out.clips.push_back(film_clips(model.morph));
    f.limp =
        (f.player || (module->corpse_marks != nullptr && !module->corpse_marks(f.model).empty())) &&
        std::ranges::any_of(out.clips.back(), [](const FilmClip& c) { return death_clip(c.name); });
    f.face = module->front_face != nullptr && module->front_face(f.model) != nullptr;
    f.gibs = all.pieces != nullptr && !all.pieces(f, 1).empty();
    out.cast.figures.push_back(std::move(f));
  }
  return !out.cast.figures.empty();
}

void stage_cast(const ReadCast& cast, gm::Stage& stage) {
  // A guest is known by its bare name too, where nobody before it has that.
  const auto bare = [](const std::string& name) { return name.substr(name.find(':') + 1); };
  for (size_t i = 0; i < cast.cast.figures.size(); i++) {
    const FilmFigure& f = cast.cast.figures[i];
    stage.figures.push_back(film_figure(f, cast.clips[i]));
    if (f.home.empty() || cast.cast.figure(bare(f.name)) != &f) continue;
    stage.figures.push_back(stage.figures.back());
    stage.figures.back().name = bare(f.name);
  }
  for (const FilmEffect& e : cast.cast.effects) {
    stage.effects.push_back({e.name, e.seconds, static_cast<double>(e.speed)});
    if (!e.home.empty() && cast.cast.effect(bare(e.name)) == &e)
      stage.effects.push_back({bare(e.name), e.seconds, static_cast<double>(e.speed)});
  }
  for (const FilmShot& s : cast.cast.shots) {
    stage.things.push_back(s.name);
    if (!s.home.empty() && cast.cast.shot(bare(s.name)) == &s) stage.things.push_back(bare(s.name));
  }
}

MovieSet::MovieSet(const ReadCast& cast, const DemoState& level, bool pitch_down)
    : cast_(cast), level_(level), pitch_down_(pitch_down) {
  if (level_.models.empty()) level_.models.emplace_back();
  if (level_.players.size() < 32 && level_.format != DemoFormat::single) level_.players.resize(32);
  for (DemoEntity& p : level_.players) p = {};
  for (std::string& n : level_.names) n.clear();
  level_.player = 0;
  level_.eye_unset = level_.intermission = false;
  level_.effects.clear();
  level_.started.clear();
  base_ = std::max<int>(static_cast<int>(level_.entities.size()),
                        static_cast<int>(level_.players.size()) + 1);
  level_.entities.resize(static_cast<size_t>(base_));
  if (cast_.cast.put == nullptr && level_.format != DemoFormat::q2) {  // what its players carry
    level_.vweps.assign(ge::classic::kFixedVweps.begin(), ge::classic::kFixedVweps.end());
    level_.vweps.emplace_back("-");  // nothing: the body alone
  }
}

void MovieSet::bare(Lift lift) {
  lift_ = std::move(lift);
  scene_.bare = true;
  for (DemoEntity& e : level_.entities) e = {};
  level_.statics.clear();
  level_.light_styles = {};
  level_.light_styles[0] = "m";  // the studio's own light, steady
  level_.areas.clear();
  level_.sky.clear();
  // The world's own and what the film asks for: nothing else is read.
  if (level_.models.size() > 2) level_.models.resize(2);
}

int MovieSet::model(const std::string& name) {
  const auto it = std::find(level_.models.begin() + 1, level_.models.end(), name);
  if (it != level_.models.end()) return static_cast<int>(it - level_.models.begin());
  level_.models.push_back(name);
  if (now_.models.size() + 1 == level_.models.size()) now_.models.push_back(name);
  return static_cast<int>(level_.models.size()) - 1;
}

const FilmShot* held_by(const FilmCast& cast, const FilmFigure* f, const gm::ActorTrack& who,
                        const std::string* said) {
  if (said == nullptr) return nullptr;
  // Told "nothing" later on it is empty too; only his own line leaves it to his game.
  const bool left_to_game = said->empty() && f != nullptr && said == &who.held.front().thing;
  return cast.shot(left_to_game ? f->holds : *said, f != nullptr ? std::string_view(f->home) : "");
}

void MovieSet::prepare(const gm::Plan& plan) {
  const auto shot = [&](const FilmShot& s) {
    if (s.home.empty() && cast_.cast.put != nullptr) return;  // it draws its own
    if (!s.missile.empty()) model(s.missile);
    if (level_.format == DemoFormat::q2 && !s.carried.empty() && s.home.empty()) model(s.carried);
  };
  for (const gm::ActorTrack& a : plan.actors) {
    if (a.player || a.who == nullptr) continue;
    const FilmFigure* const f = figure_of(cast_.cast, a);
    if (f != nullptr && !f->home.empty()) {
      model(guest_body(*f, *a.who, nullptr));
      for (const gm::Held& h : a.held) {
        const FilmShot* const s = held_by(cast_.cast, f, a, &h.thing);
        model(guest_body(*f, *a.who, s));
        if (const std::string w = guest_weapon(*f, *a.who, s); !w.empty()) model(w);
      }
    } else if (f != nullptr) {
      model(f->model);
    } else if (!a.who->model.empty()) {
      model(a.who->model);
    }
    for (const gm::Held& h : a.held)
      if (const FilmShot* const s = held_by(cast_.cast, f, a, &h.thing); s != nullptr) shot(*s);
    if (f != nullptr && (cast_.cast.put == nullptr || !f->home.empty()))
      for (const gm::Death& d : a.deaths)
        if (d.how == gm::Death::How::gibbed)
          for (const FilmPiece& p : cast_.cast.blown(*f, seed_of(a, d))) model(p.model);
  }
  for (const gm::Happening& h : plan.happenings) {
    if (h.kind == gm::Happening::Kind::fire) {
      const FilmFigure* const by = figure_of(cast_.cast, plan.actors[static_cast<size_t>(h.actor)]);
      const FilmShot* const s =
          cast_.cast.shot(h.name, by != nullptr ? std::string_view(by->home) : "");
      if (s != nullptr) shot(*s);
    }
    if (const FilmEffect* e = cast_.cast.effect(h.name);
        h.kind == gm::Happening::Kind::effect && e != nullptr && !e->missile.empty())
      model(e->missile);
  }
  find_taken(plan);
  if (cast_.cast.put == nullptr) return;
  // Its figures' files are read with the world, so the level names everyone the film shows.
  FilmScene all;
  all.bare = lift_ != nullptr;
  for (size_t i = 0; i < plan.actors.size(); i++) {
    const gm::ActorTrack& a = plan.actors[i];
    if (a.player || a.who == nullptr) continue;
    FilmBody b;
    b.id = b.slot = static_cast<int>(i);
    b.figure = cast_.cast.figure(a.who->figure);
    b.name = a.name, b.skin = a.who->skin;
    if (b.figure != nullptr && b.figure->home.empty()) all.bodies.push_back(std::move(b));
  }
  cast_.cast.put(all, level_);
}

// The things of the map the film's players walk over, and when: read off their ways, so a picture
// of any moment knows what is gone by then.
void MovieSet::find_taken(const gm::Plan& plan) {
  constexpr double kStepS = 0.05;            // 16 units of somebody running
  constexpr double kTouch = 32, kOver = 40;  // from the thing's middle to theirs
  taken_.clear();
  if (cast_.cast.taken == nullptr || lift_ != nullptr) return;
  const auto standing = [](const gm::ActorTrack& a, double t) {
    bool is = true;
    for (const gm::Seen& s : a.seen)
      if (s.from_s <= t) is = s.there;
    return is && a.dead(t) == nullptr;
  };
  // When somebody making `m` comes to `e`; below 0: never.
  const auto met = [&](const gm::ActorTrack& a, const gm::Move& m, const Vec3& e) -> double {
    bool near = false;
    for (size_t i = 0; i < m.way.size() && !near; i++) {
      const Vec3& p = m.way[i];
      const Vec3& q = m.way[std::min(i + 1, m.way.size() - 1)];
      const double x = q.x - p.x, z = q.z - p.z, long2 = x * x + z * z;
      const double k =
          long2 > 0 ? std::clamp(((e.x - p.x) * x + (e.z - p.z) * z) / long2, 0.0, 1.0) : 0;
      near = std::hypot(p.x + k * x - e.x, p.z + k * z - e.z) <= kTouch;
    }
    if (!near) return -1;
    const int actor = static_cast<int>(&a - plan.actors.data());
    for (double t = m.from_s;; t += kStepS) {
      const double at = std::min(t, m.to_s);
      const Vec3 who = gm::actor_place(plan, actor, at);
      if (std::hypot(who.x - e.x, who.z - e.z) <= kTouch && std::fabs(who.y - e.y) <= kOver &&
          standing(a, at) && plan.page(at) == nullptr && plan.stretch(at) == nullptr)
        return at;
      if (t >= m.to_s) return -1;
    }
  };
  for (size_t n = 0; n < level_.entities.size(); n++) {
    const DemoEntity& e = level_.entities[n];
    if (!e.present || e.model <= 0 || static_cast<size_t>(e.model) >= level_.models.size() ||
        !cast_.cast.taken(level_.models[static_cast<size_t>(e.model)]))
      continue;
    const Vec3 lies{static_cast<double>(e.origin.x), static_cast<double>(e.origin.z),
                    static_cast<double>(e.origin.y)};
    double first = -1;
    for (const gm::ActorTrack& a : plan.actors) {
      const FilmFigure* const f =
          a.who != nullptr && !a.player ? cast_.cast.figure(a.who->figure) : nullptr;
      if (f == nullptr || !f->player) continue;
      for (const gm::Move& m : a.moves)
        if (const double at = met(a, m, lies); at >= 0 && (first < 0 || at < first)) first = at;
    }
    if (first >= 0) taken_.push_back({n, first});
  }
}

DemoEntity& MovieSet::entity(int id) {
  const size_t n = static_cast<size_t>(base_) + static_cast<size_t>(id);
  if (now_.entities.size() <= n) now_.entities.resize(n + 1);
  DemoEntity& e = now_.entities[n];
  e = {};
  e.present = true;
  return e;
}

void MovieSet::figure(const gm::Plan& plan, const gm::ActorMoment& now, double t, int& slot,
                      const Trace& clear) {
  // In the very picture it is blown apart it is whole yet, what it holds too: its pieces start as
  // its body, which would stand there with empty hands.
  constexpr double kWholeS = 1.0 / 240;
  gm::ActorMoment whole{};
  const bool still =
      now.dead != nullptr && now.dead->how == gm::Death::How::gibbed && now.dead_s < kWholeS;
  if (still) whole = now, whole.dead = nullptr;
  const gm::ActorMoment& a = still ? whole : now;
  const gm::ActorTrack& track = plan.actors[static_cast<size_t>(a.actor)];
  const gm::ActorLine* const who = track.who;
  // The dead fire no more: what it did is as it was when it died.
  const double lived_s = a.dead != nullptr ? t - a.dead_s : t;
  const float lift = lift_ != nullptr && who != nullptr ? lift_(*who) : 0;
  const FilmFigure* const f = who != nullptr ? cast_.cast.figure(who->figure) : nullptr;
  const bool guest_of = f != nullptr && !f->home.empty();
  const FilmShot* const held = held_by(cast_.cast, f, track, a.holds);
  const bool arms_hang =
      f != nullptr && f->player && f->arms_hang && held == nullptr && a.dead == nullptr &&
      idle_arms(cast_.clips[static_cast<size_t>(f - cast_.cast.figures.data())], a);
  if (cast_.cast.put != nullptr && !guest_of) {
    if (who == nullptr) return;
    FilmBody b;
    b.id = b.slot = a.actor;
    if (f == nullptr) {
      if (who->model.empty()) return;
      b.model = model(who->model);
    }
    b.figure = f;
    b.name = track.name, b.skin = who->skin, b.colours = who->colours;
    b.origin = map_place(a.pos);
    b.origin.z += lift;
    b.velocity = map_place(a.vel);
    b.yaw = static_cast<float>(90 - a.yaw * kDegrees);
    b.look_yaw = static_cast<float>(90 - a.look_yaw * kDegrees);
    b.look_pitch = static_cast<float>(a.look_pitch * kDegrees);
    b.legs = a.legs.clip, b.upper = a.upper.clip, b.upper_s = a.upper.at_s;
    b.moving = a.moving;
    b.death = told(plan, a, bodies_);
    if (a.dead == nullptr) b.moved = moved_body(a.face, a.limbs, arms_hang);
    if (a.dead != nullptr && b.death.told()) {
      b.origin = map_place(a.dead->pos);
      b.origin.z += lift;
      b.moving = false;
    }
    b.held = held != nullptr && held->home.empty() ? held : nullptr;
    for (const gm::Happening& h : plan.happenings) {
      if (h.kind != gm::Happening::Kind::fire || h.actor != a.actor) continue;
      const double at = plan.clock.at(h.from_s);
      if (at > lived_s) continue;
      b.fires++;
      b.fired_s = lived_s - at;
    }
    scene_.bodies.push_back(std::move(b));
    return;
  }
  const std::vector<FilmClip>* const clips =
      f != nullptr ? &cast_.clips[static_cast<size_t>(f - cast_.cast.figures.data())] : nullptr;
  const bool in_slot = f != nullptr && f->player && !guest_of &&
                       level_.format != DemoFormat::single &&
                       static_cast<size_t>(slot) < now_.players.size();
  DemoEntity body;
  body.present = true;
  body.origin = map_place(a.pos);
  body.origin.z += lift;
  body.angles = {0, static_cast<float>(90 - a.yaw * kDegrees), 0};
  body.scale = who != nullptr ? static_cast<float>(who->scale) : 1.0f;
  if (guest_of && f->player)
    body.angles.x = static_cast<float>(a.look_pitch * kDegrees) * (pitch_down_ ? 1.0f : -1.0f) / 3;
  else if (f != nullptr && f->player)  // his body leans with his look, as in a match
    body.angles =
        player_sent(level_, {static_cast<float>(-a.look_pitch * kDegrees), body.angles.y, 0});
  if (f != nullptr) {
    if (!guest_of) body.model = model(f->model);
    body.skin = f->skin;
  } else if (who != nullptr && !who->model.empty()) {
    body.model = model(who->model);
  } else {
    return;
  }
  if (who != nullptr && !who->skin.empty() &&
      who->skin.find_first_not_of("0123456789") == std::string::npos)
    body.skin = std::atoi(who->skin.c_str());

  // The pose: the film's clip, or the shot's own while the body does nothing else.
  int clip = a.legs.clip;
  double clip_s = a.legs.at_s;
  bool flash = false;
  if (clips != nullptr) {
    const int idle = track.figure != nullptr ? track.figure->clip(track.figure->idle) : -1;
    for (const gm::Happening& h : plan.happenings) {
      if (h.kind != gm::Happening::Kind::fire || h.actor != a.actor) continue;
      const double age = lived_s - plan.clock.at(h.from_s);
      if (age < 0) continue;
      flash = flash || (a.dead == nullptr && age < kFlashS);
      const int fires = film_clip(
          *clips, f->player && held != nullptr && !held->clip.empty() ? -1.0f : f->attack_frame,
          held != nullptr && !held->clip.empty() ? held->clip : "attack");
      if (clip == idle && fires >= 0 && age < clip_length((*clips)[static_cast<size_t>(fires)])) {
        clip = fires;
        clip_s = age;
      }
    }
    // The step this weapon, or none, is carried in.
    if (f->player && a.dead == nullptr && clip >= 0) {
      const int runs = track.figure != nullptr ? track.figure->clip(track.figure->run.clip) : -1;
      const std::string& stands = held != nullptr ? held->stands : f->empty_stands;
      const std::string& running = held != nullptr ? held->runs : f->empty_runs;
      const std::string& as = clip == idle ? stands : clip == runs ? running : "";
      const int other = as.empty() ? -1 : film_clip(*clips, -1, as);
      if (other >= 0)
        clip = other, clip_s = std::fmod(clip_s, clip_length((*clips)[static_cast<size_t>(other)]));
    }
    // Nothing in his hands: the same step with them hanging, where his model has it.
    if (guest_of && f->player && held == nullptr && a.dead == nullptr && clip >= 0) {
      const std::string empty = "empty" + (*clips)[static_cast<size_t>(clip)].name;
      const auto it = std::ranges::find(*clips, empty, &FilmClip::name);
      if (it != clips->end()) clip = static_cast<int>(it - clips->begin());
    }
    if (clip >= 0 && static_cast<size_t>(clip) < clips->size()) {
      const FilmClip& c = (*clips)[static_cast<size_t>(clip)];
      body.frame = c.first + std::clamp(static_cast<int>(clip_s * c.count / clip_length(c) + 1e-6),
                                        0, c.count - 1);
    }
  }
  if (a.dead != nullptr && a.dead->how != gm::Death::How::clip) {
    body.origin = map_place(a.dead->pos);
    body.origin.z += lift;
    const ToldDeath death = told(plan, a, bodies_ && f != nullptr && f->limp);
    if (!death.body) {
      if (in_slot) slot++;  // the others keep theirs
      if (f != nullptr) gibs(*f, a, death, body.origin, clear);
      return;
    }
    const int lies = clips == nullptr ? -1 : film_clip(*clips, -1, "death");
    if (a.dead_s <= longest_dead_s_)
      body.death = death;
    else if (lies >= 0)
      body.frame =
          (*clips)[static_cast<size_t>(lies)].first + (*clips)[static_cast<size_t>(lies)].count - 1;
  }
  if (a.dead == nullptr) body.face = face(plan, a, t);
  if (f != nullptr && f->player) body.face.pitch *= 2.0f / 3;  // the rest his body leans
  if (arms_hang) {
    body.face.moved = moved_body(a.face, a.limbs, true);
    body.face.told = true;
  }
  if (f != nullptr && f->player && !level_.vweps.empty())
    body.vwep = held != nullptr && a.dead == nullptr ? held->vwep
                                                     : static_cast<int>(level_.vweps.size()) - 1;
  if (flash && level_.format != DemoFormat::q2 && !(guest_of && f->home == "q2"))
    body.effects |= kFlashBit;
  if (guest_of) {
    guest(*f, *who, held, body, a);
    return;
  }

  if (!in_slot) {
    entity(a.actor) = body;
    return;
  }
  const size_t k = static_cast<size_t>(slot++);
  now_.names[k] = track.name;
  now_.spectator[k] = false;
  int top = static_cast<int>(k) % 13, bottom = top;
  if (who != nullptr && !who->colours.empty()) {
    char* rest = nullptr;
    top = static_cast<int>(std::strtol(who->colours.c_str(), &rest, 10));
    bottom = rest != nullptr && *rest != '\0' ? std::atoi(rest) : top;
  }
  now_.top[k] = std::clamp(top, 0, 13), now_.bottom[k] = std::clamp(bottom, 0, 13);
  const bool named_skin = who != nullptr && !who->skin.empty();
  now_.skins[k] = named_skin ? who->skin : "";
  if (level_.format == DemoFormat::q2) {  // his figure by his slot's look, his gun by its place
    now_.looks[k] = !named_skin                                ? "male/grunt"
                    : who->skin.find('/') == std::string::npos ? "male/" + who->skin
                                                               : who->skin;
    body.model = kQ2Look;
    int place = 0;
    if (held != nullptr && !held->carried.empty()) {
      model(held->carried);
      for (const std::string& m : level_.models) {
        if (m.empty() || m[0] != '#') continue;
        place++;
        if (m == held->carried) break;
      }
      body.more[0] = kQ2Look;
    }
    body.skin = static_cast<int>(k) | place << 8;
  }
  now_.players[k] = body;
  if (slot - 1 == now_.player)  // the frame's own view is his too
    now_.angles = {static_cast<float>(-a.look_pitch * kDegrees), body.angles.y, 0};
}

// What `f` was blown into, where it died: each piece an entity of its own.
void MovieSet::gibs(const FilmFigure& f, const gm::ActorMoment& a, const ToldDeath& death,
                    const sh::Vec3f& place, const Trace& clear) {
  for (const FilmGib& g : gibs_.of(cast_.cast, f, a.actor, death, place, clear)) {
    if (gib_ >= kMostGibs) return;
    DemoEntity& e = entity(kMostActors + gib_++);
    e.model = model(g.piece.model);
    e.effects = g.piece.bits;
    e.origin = g.at;
    e.angles = g.angles;
    e.guest = f.home;
  }
}

void MovieSet::guest(const FilmFigure& f, const gm::ActorLine& who, const FilmShot* held,
                     DemoEntity body, const gm::ActorMoment& a) {
  body.model = model(guest_body(f, who, a.dead == nullptr ? held : nullptr));
  body.guest = f.home;
  const std::string weapon = a.dead == nullptr ? guest_weapon(f, who, held) : std::string();
  if (!weapon.empty()) {
    DemoEntity w = body;
    w.model = model(weapon);
    w.face = {};
    w.skin = 0;
    entity(kGuestHeld + a.actor) = w;
  }
  entity(a.actor) = std::move(body);
}

void MovieSet::guest_lands(const DemoEffect& what, const Vec3& from, const Vec3& to, int id,
                           int by) {
  const FilmEffect* const like = guest_effect(cast_.cast, what);
  const bool beam = what.kind == DemoEffectKind::named_trail || what.kind == DemoEffectKind::beam;
  const FilmShot* const rail = beam ? cast_.cast.shot("railgun") : nullptr;
  if (cast_.cast.put != nullptr && (like != nullptr || (rail != nullptr && rail->home.empty()))) {
    scene_.shown.push_back({.shot = like != nullptr ? nullptr : rail,
                            .effect = like,
                            .id = id,
                            .by = by,
                            .from = map_place(like != nullptr ? to : from),
                            .to = map_place(to),
                            .landed_new = true,
                            .at = map_place(to)});
    return;
  }
  DemoEffect e = like != nullptr ? like->shows : what;
  e.at = map_place(beam ? from : to), e.end = map_place(to);
  e.way = {0, 0, 1};
  e.entity = base_ + id;
  now_.effects.push_back(std::move(e));
}

// Something in the air at `at`, its nose along `vel`.
void MovieSet::missile(const std::string& name, int bits, const std::string& home, const Vec3& at,
                       const Vec3& vel, int id) {
  DemoEntity& e = entity(id);
  e.guest = home;
  e.model = model(name);
  e.effects = bits;
  e.origin = map_place(at);
  const double dx = vel.x, dy = vel.y, dz = vel.z;
  const double up = std::atan2(dy, std::sqrt(dx * dx + dz * dz)) * kDegrees;
  e.angles = {static_cast<float>(pitch_down_ ? -up : up),
              static_cast<float>(std::atan2(dz, dx) * kDegrees), 0};
}

const DemoState& MovieSet::frame(const gm::Plan& plan, const gm::Moment& now, double since_s,
                                 int hide, const Trace& clear, std::vector<DemoSound>& started) {
  now_ = level_;
  now_.time = level_.time + now.world_s;
  for (const Taken& gone : taken_)
    if (gone.at_s <= now.t) now_.entities[gone.entity] = {};
  scene_ = {};
  scene_.bare = lift_ != nullptr;
  scene_.t = now.world_s;
  scene_.eyes = hide;
  int slot = 0;
  gib_ = 0;
  // The last to die are bodies, as many as there is room for.
  std::vector<double> dead;
  for (const gm::ActorMoment& a : now.actors)
    if (a.dead != nullptr && a.dead->how != gm::Death::How::clip) dead.push_back(a.dead_s);
  std::ranges::sort(dead);
  longest_dead_s_ = dead.size() > kFallenPlaces ? dead[kFallenPlaces - 1] : 1e9;
  for (const gm::ActorMoment& a : now.actors) {
    const gm::ActorTrack& who = plan.actors[static_cast<size_t>(a.actor)];
    const FilmFigure* const f = figure_of(cast_.cast, who);
    const bool own_scene = cast_.cast.put != nullptr && (f == nullptr || f->home.empty());
    if ((a.actor == hide && !own_scene) || who.player) continue;
    figure(plan, a, now.world_s, slot, clear);
  }
  // All of it on the world's clock, which a scene's `speed to` slows down.
  const double t = now.world_s;
  const auto began = [&](double at) { return at > since_s && at <= t; };
  const auto show = [&](const DemoEffect& what, const Vec3& at, const Vec3& end, int id) {
    DemoEffect e = what;
    e.at = map_place(at);
    e.end = map_place(end);
    e.way = {0, 0, 1};
    e.entity = base_ + id;
    now_.effects.push_back(std::move(e));
  };
  const auto hear = [&](const char* sound, const Vec3& at, int id) {
    if (sound == nullptr) return;
    DemoSound s;
    s.name = sound;
    s.entity = base_ + id;
    s.origin = map_place(at);
    started.push_back(s);
  };
  for (const gm::ActorTrack& a : plan.actors) {
    const FilmFigure* const f = a.who != nullptr ? cast_.cast.figure(a.who->figure) : nullptr;
    for (const gm::Death& d : a.deaths)
      if (f != nullptr && d.how == gm::Death::How::gibbed && began(plan.clock.at(d.from_s)) &&
          plan.page(d.from_s) == now.page)
        hear(f->torn, d.pos, static_cast<int>(&a - plan.actors.data()));
  }
  int id = kMostActors + kMostGibs;
  for (const gm::Happening& h : plan.happenings) {
    id++;
    const double from_s = plan.clock.at(h.from_s), to_s = plan.clock.at(h.to_s);
    if (h.from_s > now.t || plan.page(h.from_s) != now.page) continue;
    if (h.kind == gm::Happening::Kind::effect) {
      const FilmEffect* const e = cast_.cast.effect(h.name);
      if (e == nullptr) continue;
      const bool own = cast_.cast.put != nullptr && e->home.empty();  // its game shows it itself
      const double age = t - from_s;
      const bool bends = h.flies && !h.flight.way.empty();
      const Vec3 at =
          !h.flies ? h.from
          : bends  ? h.flight.at(age)
                   : along(h.from, h.to, std::clamp(age / std::max(1e-6, to_s - from_s), 0.0, 1.0));
      const Vec3 vel =
          bends ? h.flight.vel(age) : Vec3{h.to.x - h.from.x, h.to.y - h.from.y, h.to.z - h.from.z};
      if (own)
        scene_.shown.push_back({.effect = e,
                                .id = id,
                                .from = map_place(h.from),
                                .to = map_place(h.flies ? h.to : h.from),
                                .age_s = t - from_s,
                                .flight_s = h.flies ? to_s - from_s : 0,
                                .landed_new = began(h.flies ? to_s : from_s),
                                .at = map_place(at),
                                .vel = map_place(vel)});
      if (own && began(from_s)) hear(e->sound, h.from, id);
      if (own) continue;
      if (h.flies && !e->missile.empty()) {
        if (t < to_s) missile(e->missile, e->bits, e->home, at, vel, id);
        if (began(from_s)) hear(e->sound, h.from, id);
      } else if (began(from_s)) {
        if (e->home.empty())
          show(e->shows, h.from, h.from, id);
        else
          guest_lands(e->shows, h.from, h.flies ? h.to : h.from, id, -1);
        hear(e->sound, h.from, id);
      }
    } else if (h.kind == gm::Happening::Kind::fire) {
      if (since_s > from_s + kShotMostS) continue;
      for (size_t nth = 0, last = 1; nth < last; nth++) {
        Fired f = fired(cast_.cast, plan, h, nth, clear);
        if (f.shot == nullptr) break;
        last = std::max<size_t>(1, f.shot->thrown.size());
        const bool own = cast_.cast.put != nullptr && f.shot->home.empty();
        const int own_id = id + static_cast<int>(nth * plan.happenings.size());
        if (const gm::ActorLine* by = plan.actors[static_cast<size_t>(h.actor)].who;
            lift_ != nullptr && by != nullptr) {
          const double lift = static_cast<double>(lift_(*by));
          f.from.y += lift, f.to.y += lift;
        }
        const double leaves = from_s + f.leaves_s, lands = leaves + f.flight_s;
        if (began(leaves)) hear(f.shot->sound, f.from, h.actor);
        if (began(lands)) {
          if (f.shot->lands.count > 0 && !f.shot->home.empty())
            guest_lands(f.shot->lands, f.from, f.to, own_id, h.actor);
          else if (f.shot->lands.count > 0 && !own)
            show(f.shot->lands, f.shot->beam ? f.from : f.to, f.to, own_id);
          hear(f.shot->lands_sound, f.to, own_id);
        }
        const Vec3 at =
            along(f.from, f.to, std::clamp((t - leaves) / std::max(1e-6, f.flight_s), 0.0, 1.0));
        const double each = 1 / std::max(1e-6, f.flight_s);
        const Vec3 vel{(f.to.x - f.from.x) * each, (f.to.y - f.from.y) * each,
                       (f.to.z - f.from.z) * each};
        if (own)
          scene_.shown.push_back({.shot = f.shot,
                                  .id = own_id,
                                  .by = h.actor,
                                  .from = map_place(f.from),
                                  .to = map_place(f.to),
                                  .age_s = t - leaves,
                                  .flight_s = f.flight_s,
                                  .landed_new = began(lands),
                                  .at = map_place(at),
                                  .vel = map_place(vel)});
        else if (t >= leaves && t < lands)
          missile(f.shot->missile, f.shot->bits, f.shot->home, at, vel, own_id);
      }
    }
  }
  if (cast_.cast.put != nullptr) cast_.cast.put(scene_, now_);
  return now_;
}

}  // namespace shooters_edge::client
