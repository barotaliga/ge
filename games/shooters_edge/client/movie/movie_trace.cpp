// A film's moment as numbers (movie_trace.hpp).
//
// ge:summary ThingsTrace: a recording's or a film set's players and things as places and frames
// ge:keywords things_trace movie_trace drawn moved last-frame mix
// ge:skill shooter replay debug
// ge:test tests/shooters_edge_movie_set_test.cpp
#include "shooters_edge/client/movie/movie_trace.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <utility>

#include "shooters_edge/client/demos/demo_highlights.hpp"
#include "shooters_edge/client/demos/demo_lerp.hpp"
#include "shooters_edge/client/demos/demo_players.hpp"
#include "shooters_edge/client/view/view.hpp"

namespace shooters_edge::client {

namespace gm = ge::movie;

namespace {
constexpr int kOwnLook = 255;  // Quake II's word for a player drawn by his slot's look
constexpr double kDegrees = 180 / 3.14159265358979323846;
}  // namespace

void ThingsTrace::cut() {
  known_.clear();
  told_.reset();
  ways_.clear();
  last_ = -1;
}

const std::vector<FilmClip>& ThingsTrace::clips(const GameAdapter& game, const SearchPath& files,
                                                const std::string& model) {
  const auto [it, fresh] = clips_.try_emplace(model);
  if (!fresh || model.empty() || model[0] == '*') return it->second;
  OpenedModel read;
  std::string why;
  if (game.open_model != nullptr && game.open_model(game, files, model, read, why) &&
      read.form == ge::classic::content::ModelForm::morph)
    it->second = film_clips(read.morph);
  return it->second;
}

void ThingsTrace::take(const DemoState& drawn, const DemoState& read, double t, int eyes,
                       const FilmCast& cast, const GameAdapter& game, const SearchPath& files,
                       std::vector<gm::Drawn>& out) {
  const auto thing = [&](std::string name, const std::string& model, const DemoEntity& e,
                         const sh::Vec3f& as_read, float snap) {
    gm::Drawn f;
    f.name = std::move(name), f.model = model;
    f.pos = {e.origin.x, e.origin.z, e.origin.y};
    f.yaw = engine_heading(e.angles.y);
    f.pitch = engine_pitch(e.angles.x);
    f.roll = static_cast<double>(e.angles.z) / kDegrees;
    f.frame = f.last_frame = e.frame;
    Known& k = known_[f.name];
    const bool here_before = k.seen >= 0 && k.seen == last_;
    if (!here_before) {
      f.moved = true;  // it came into being, or the film cut to another moment
      k = {.read = as_read, .frame = e.frame, .last = e.frame};
    } else {
      const sh::Vec3f d = as_read - k.read;
      f.moved = d.x * d.x + d.y * d.y + d.z * d.z > snap * snap;
      k.read = as_read;
      if (k.frame != e.frame) k.last = std::exchange(k.frame, e.frame), k.since = t;
    }
    if (k.since >= 0 && t - k.since < kFilmFrameS) {
      f.last_frame = k.last;
      f.mix = 1 - (t - k.since) / kFilmFrameS;
    }
    k.seen = t;
    for (const FilmClip& c : clips(game, files, model))
      if (e.frame >= c.first && e.frame < c.first + c.count) f.animation = c.name;
    out.push_back(std::move(f));
  };
  const auto model_of = [&](int m) -> std::string {
    return m > 0 && static_cast<size_t>(m) < drawn.models.size()
               ? drawn.models[static_cast<size_t>(m)]
               : "";
  };
  const auto player = [&](size_t k, const DemoEntity& e) {
    const std::string said = player_name(drawn.names, static_cast<int>(k));
    const std::string model = e.model == kOwnLook && !drawn.looks[k].empty()
                                  ? "players/" + drawn.looks[k]
                                  : model_of(e.model);
    const sh::Vec3f& as_read = k < read.players.size() ? read.players[k].origin : e.origin;
    const bool fell = e.death.told();  // thrown: it has no feet on the ground
    DemoEntity facing = e;  // told by where he looks: his body leans by a part of it alone
    facing.angles = player_look(drawn, static_cast<int>(k), e);
    thing("player " + std::to_string(k + 1) + (said.empty() ? "" : " " + said), model, facing,
          as_read, kPlayerSnapUnits);
    out.back().carried = fell;
  };
  for (size_t k = 0; k < drawn.players.size(); k++) {
    const DemoEntity& e = drawn.players[k];
    if (e.present && e.model > 0 && !(k < drawn.spectator.size() && drawn.spectator[k]))
      player(k, e);
  }
  for (size_t k = 1; k < drawn.entities.size(); k++) {
    const DemoEntity& e = drawn.entities[k];
    if (!e.present || e.model <= 1) continue;
    const std::string model = model_of(e.model);
    const sh::Vec3f& as_read = k < read.entities.size() ? read.entities[k].origin : e.origin;
    // The number is used again for another thing once this one is gone: the model is in the name.
    DemoEntity facing = e;  // a single-player recording's players are among them
    if (drawn.format == DemoFormat::single && k <= static_cast<size_t>(drawn.max_clients))
      facing.angles = player_look(drawn, static_cast<int>(k) - 1, e);
    thing("#" + std::to_string(k) + " " + std::filesystem::path(model).stem().string(), model,
          facing, as_read, kEntitySnapUnits);
    // A rocket, a grenade or a thing that lies there has no feet to walk with.
    out.back().carried =
        e.death.told() || std::none_of(cast.figures.begin(), cast.figures.end(),
                                       [&](const FilmFigure& f) { return f.model == model; });
  }
  if (cast.tell != nullptr) {
    std::vector<FilmPart> parts;
    cast.tell(drawn, files, told_, parts);
    for (FilmPart& p : parts) {
      gm::Drawn d;
      d.name = std::move(p.name), d.model = std::move(p.model);
      d.animation = std::move(p.animation);
      d.pos = {p.origin.x, p.origin.z, p.origin.y};
      d.yaw = engine_heading(p.angles.y), d.pitch = engine_pitch(p.angles.x);
      d.roll = static_cast<double>(p.angles.z) / kDegrees;
      d.frame = p.frame, d.last_frame = p.last_frame, d.mix = p.mix, d.moved = p.moved,
      d.carried = p.carried;
      out.push_back(std::move(d));
    }
  }
  // A game whose recordings give its players no model number tells their figures' parts above; one
  // it did not tell is told by his place alone.
  for (size_t k = 0; k < drawn.players.size(); k++) {
    DemoEntity e;
    if (!drawn.players[k].present || drawn.players[k].model > 0 ||
        !player_stands(drawn, static_cast<int>(k), e))
      continue;
    const std::string number = "player " + std::to_string(k + 1);
    if (std::none_of(out.begin(), out.end(), [&](const gm::Drawn& d) {
          return d.name == number || d.name.starts_with(number + " ");
        }))
      player(k, e);
  }
  if (eyes >= 0) {
    DemoEntity hand;
    hand.model = drawn.stats[kStatWeapon];
    hand.origin = drawn.eye, hand.angles = drawn.angles;
    hand.frame =
        drawn.format != DemoFormat::single && static_cast<size_t>(eyes) < drawn.players.size()
            ? drawn.players[static_cast<size_t>(eyes)].weapon_frame
            : drawn.weapon_frame;
    if (hand.model > 0) {
      thing("held weapon", model_of(hand.model), hand, read.eye, kPlayerSnapUnits);
      out.back().carried = true;
    }
  }
  last_ = t;
}

void ThingsTrace::tails(std::span<const Flying> missiles, std::vector<gm::Drawn>& out) {
  ways_next_.clear();
  for (const Flying& m : missiles) {
    const auto was = ways_.find(m.entity);
    MissileWay way = was != ways_.end() ? was->second : MissileWay{.from = m.at};
    way.fly(m.at);
    ways_next_[m.entity] = way;
    if (!way.known()) continue;
    const std::string number = "#" + std::to_string(m.entity) + " ";
    const auto of = std::find_if(out.begin(), out.end(),
                                 [&](const gm::Drawn& d) { return d.name.starts_with(number); });
    if (of == out.end()) continue;
    if (of->moved)
      ways_next_[m.entity] = {.from = m.at};
    else
      of->tail = gm::Tail{.pos = {m.at.x, m.at.z, m.at.y},
                          .yaw = std::atan2(way.dir.x, way.dir.y),
                          .pitch = std::asin(std::clamp(way.dir.z, -1.0f, 1.0f))};
  }
  ways_.swap(ways_next_);
}

}  // namespace shooters_edge::client
