// ANOTHER GAME'S FLAMETHROWER in Quake's rules (classic remix, games/shooters_edge/games/q1/server/
// rules_common_flame.cpp), the labs' sample in the lightning gun's slot: how far and how fast it
// burns, what a wall and water do to it, how a body goes on burning; and the client's own throw of
// the same fire (client/effects/thrown_fire.hpp), which must be where the rules' flames are.
//
// ge:summary Tests: a lent flamethrower in Quake: reach, pace, walls, water, burning, client fire
// ge:keywords test flamethrower lent-remix cr_items burning thrown-fire ge_flame flame-stream
// ge:skill shooter quakec testing
#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooter/brush_hull.hpp"
#include "shooters_edge/client/effects/thrown_fire.hpp"
#include "shooters_edge/games/q1/server/commands.hpp"
#include "shooters_edge/games/q1/server/qc_server.hpp"
#include "shooters_edge/labs/lent_sample.hpp"
#include "shooters_edge/profiles/arsenal.hpp"
#include "shooters_edge/profiles/lent_remix.hpp"
#include "shooters_edge/server/baseline_mod.hpp"
#include "shooters_edge/sim/arena.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace pf = shooters_edge::profiles;
namespace pg = ge::quakec;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;

constexpr int kShooter = 1, kTarget = 2;
constexpr float kStock = 100, kBody = 1000;

// A long floor with a wall across it at `wall` and a pool behind; the shooter on his mark looking
// along x, the body kept where the test puts it.
struct Hall {
  pg::Progs progs;
  sh::ModelData map;
  std::unique_ptr<sv::QcServer> s;
  uint32_t sequence = 0;
  sh::Vec3f body{-200, 0, 24.125f};
  std::string error;

  int field(const char* name) const {
    const pg::Def* d = pg::find_field(progs, name);
    return d == nullptr ? 0 : static_cast<int>(d->offset);
  }
  float read(int e, const char* name) {
    return pg::as_float(pg::entity_field(s->q.vm, e, field(name))[0]);
  }
  void write(int e, const char* name, float v) {
    pg::entity_field(s->q.vm, e, field(name))[0] = pg::as_word(v);
  }

  bool open(const std::vector<std::string>& settings, float wall) {
    if (!sv::baseline_mod(progs, error)) return false;
    sv::QcServerOptions o;
    o.loop.max_edicts = 512;
    s = sv::make_qc_server(progs, o, error);
    if (s == nullptr) return false;
    for (const char* line : {"localinfo rules q1", "deathmatch 1"}) sv::server_command(*s, line);
    for (const std::string& line : settings) sv::server_command(*s, line);
    std::vector<sh::Brush> brushes = {
        shooters_edge::sim::box_brush({-256, -256, -32}, {1200, 256, 0}),
        shooters_edge::sim::box_brush({wall, -256, 0}, {wall + 32, 256, 256}),
        shooters_edge::sim::box_brush({-256, 100, 0}, {-100, 256, 100})};
    brushes.back().contents = sh::kContentsWater;
    map = sh::build_brush_model(brushes);
    sv::MapSpec spec;
    spec.name = "hall";
    spec.models = {map.model()};
    spec.entities = R"({ "classname" "worldspawn" }
{ "classname" "info_player_start" "origin" "0 0 24" }
{ "classname" "info_player_deathmatch" "origin" "0 0 24" }
{ "classname" "info_player_deathmatch" "origin" "-200 0 24" })";
    if (!sv::load_map(*s, spec, error)) return false;
    sv::connect(*s, 0, "Ana", false, true);
    sv::connect(*s, 1, "Ben", false, true);
    frame(false);
    enter([&] {
      write(kShooter, "items", 4096 + 64);  // the axe and the last gun
      write(kShooter, "ammo_cells", kStock);
      write(kTarget, "health", kBody);
    });
    frame(false, 8);
    for (int i = 0; i < 10; ++i) frame(false);
    return true;
  }
  template <class F>
  void enter(F&& f) {
    shooters_edge::sim::enter_qc(s->q, s->sv);
    f();
    shooters_edge::sim::leave_qc(s->q);
  }
  void frame(bool held, uint8_t impulse = 0) {
    sh::set_origin(s->sv, kShooter, {0, 0, 24.125f});
    sh::set_origin(s->sv, kTarget, body);
    for (const int e : {kShooter, kTarget}) s->sv.edicts[static_cast<size_t>(e)].velocity = {};
    sh::Packet packets[2];
    sequence++;
    for (int c = 0; c < 2; c++) {
      packets[c].client = c;
      packets[c].sequence = sequence;
      for (sh::MoveCmd& m : packets[c].cmds) {
        m = {};
        m.msec = 14;
        if (c == 0 && held) m.buttons = sh::kButtonAttack;
        if (c == 0) m.impulse = impulse;
      }
    }
    sv::qc_frame(*s, packets, 2);
  }
  // Held or not for `seconds`, then what the body has left.
  float after(double seconds, bool held) {
    const double end = s->sv.time + seconds;
    while (s->sv.time < end) frame(held);
    return read(kTarget, "health");
  }
};

// The sample's things with its flamethrower where the lightning gun lies.
std::vector<std::string> on() {
  pf::LentPlaces places = *pf::lent_places("q1", "rtcw");
  places.slots[7].arm = "flamethrower";
  const auto worn = pf::lent_remix(places, shooters_edge::labs::kLentSample);
  std::vector<std::string> lines = pf::arsenal_lines(worn->row.arsenal);
  lines.emplace_back("set arsenal_by_row 1");
  return lines;
}
const std::vector<std::string> kOn = on();

}  // namespace

TEST(it_stands_in_the_lightning_guns_slot_and_falls_short_of_its_reach) {
  Hall bolt, fire;
  CHECK_MSG(bolt.open({}, 1100), bolt.error);
  CHECK_MSG(fire.open(kOn, 1100), fire.error);
  for (Hall* h : {&bolt, &fire}) h->body = {600, 0, 24.125f};
  CHECK(bolt.after(1, true) < kBody);
  CHECK(fire.after(2, true) == kBody);
  fire.body = {250, 0, 24.125f};
  CHECK(fire.after(1, true) < kBody);
}

TEST(it_burns_a_body_ten_times_a_second_and_a_cell_a_flame) {
  Hall h;
  CHECK_MSG(h.open(kOn, 1100), h.error);
  h.body = {150, 0, 24.125f};
  h.after(1, true);  // the fire is on it
  const float cells = h.read(kShooter, "ammo_cells"), health = h.read(kTarget, "health");
  const float left = h.after(2, true);
  const float spent = cells - h.read(kShooter, "ammo_cells"), lost = health - left;
  CHECK_MSG(std::abs(spent - 20) <= 1, std::to_string(spent) + " cells in 2 s");
  // 10 a touch, twenty touches, and 5 each half second of burning once it is alight.
  CHECK_MSG(lost >= 190 && lost <= 235, std::to_string(lost) + " in 2 s");
  CHECK_MSG(h.read(kShooter, "health") == 100, "the holder burnt himself in the open");
}

TEST(a_body_goes_on_burning_and_then_stops) {
  Hall h;
  CHECK_MSG(h.open(kOn, 1100), h.error);
  h.body = {150, 0, 24.125f};
  h.after(1.5, true);
  // Let go: the last flames burn out within their life, then 5 each half second for 3 s.
  const float out = h.after(1, false);
  const float one = h.after(1, false);
  CHECK_MSG(out - one >= 5 && out - one <= 15, std::to_string(out - one) + " in a second alight");
  const float done = h.after(3, false);
  CHECK(done < one);
  CHECK_MSG(h.after(2, false) == done, "still burning five seconds after the fire");
}

TEST(a_wall_stops_the_fire) {
  Hall h;
  CHECK_MSG(h.open(kOn, 200), h.error);
  h.body = {290, 0, 24.125f};
  CHECK_MSG(h.after(2, true) == kBody, "burnt through a wall");
  // A body beside the wall is in the pile of fire there.
  h.body = {170, 40, 24.125f};
  CHECK(h.after(1, true) < kBody);
}

TEST(water_puts_a_burning_body_out) {
  Hall dry, wet;
  for (Hall* h : {&dry, &wet}) {
    CHECK_MSG(h->open(kOn, 1100), h->error);
    h->body = {150, 0, 24.125f};
    h->after(1.5, true);
  }
  dry.body = {-200, 0, 24.125f};
  wet.body = {-200, 200, 24.125f};
  const float before = wet.after(0.05, false), dry_before = dry.after(0.05, false);
  const float out = wet.after(2, false);
  CHECK_MSG(before - out <= 5, std::to_string(before - out) + " under water");
  CHECK(dry_before - dry.after(2, false) >= 15);
}

TEST(the_clients_fire_is_where_the_rules_flames_are) {
  Hall h;
  CHECK_MSG(h.open(kOn, 300), h.error);
  cl::ThrownFire fire;
  int64_t read = h.s->out.events_total;
  float worst = 0;
  int flames = 0;
  const double end = h.s->sv.time + 1.5;
  while (h.s->sv.time < end) {
    h.frame(true);
    const auto& events = h.s->out.events;
    const int64_t first = h.s->out.events_total - static_cast<int64_t>(events.size());
    for (int64_t k = std::max(read, first); k < h.s->out.events_total; ++k) {
      const sv::NetEvent& e = events[static_cast<size_t>(k - first)];
      if (e.kind == sv::EventKind::trail_effect && e.text == "ge_flame")
        cl::tell_fire(fire, e.ent, e.origin, {e.values[0], e.values[1], e.values[2]}, e.time, {});
    }
    read = h.s->out.events_total;
    const sh::BrushModel world = h.map.model();
    cl::step_fire(fire, &world.hulls[0], h.s->sv.time, {});
    // Each flame of the rules' has one of the client's near it.
    if (h.s->sv.time < end - 0.5) continue;
    for (int e = kTarget + 1; e < h.s->sv.num_edicts; ++e) {
      const sh::Edict& f = h.s->sv.edicts[static_cast<size_t>(e)];
      if (f.free || f.velocity == sh::Vec3f{}) continue;
      float best = 1e9f;
      for (const sh::FlameJet& j : fire.stream.jets)
        for (const sh::Flame& c : j.flames) best = std::min(best, sh::length(c.at - f.origin));
      worst = std::max(worst, best);
      ++flames;
    }
  }
  CHECK_MSG(flames > 100, std::to_string(flames) + " flames read");
  CHECK_MSG(worst < 24, "a flame of the rules' is " + std::to_string(worst) + " from any drawn");
  // Not told any more, the nozzle is let go and the jet burns out.
  cl::step_fire(fire, nullptr, h.s->sv.time + 1, {});
  cl::step_fire(fire, nullptr, h.s->sv.time + 2, {});
  CHECK(fire.nozzles.empty() && fire.stream.jets.empty());
}

TEST(a_nozzle_goes_with_its_holder_between_two_lines) {
  cl::ThrownFire fire;
  sh::Vec3f stands{0, 0, 0};
  const cl::FireHolder holder = [&](int e, sh::Vec3f& at) {
    at = stands;
    return e == 7;
  };
  cl::tell_fire(fire, 7, {0, 0, 0}, {450, 0, 0}, 1, holder);
  cl::step_fire(fire, nullptr, 1, holder);
  stands = {0, 30, 0};
  cl::step_fire(fire, nullptr, 1.1, holder);
  CHECK(fire.stream.jets.size() == 1);
  CHECK_MSG(fire.stream.jets[0].told.at.y == 30, "the nozzle stayed behind");
  // With no entity told, two lines near each other are one nozzle, a far one another's.
  cl::ThrownFire told;
  cl::tell_fire(told, 0, {0, 0, 0}, {450, 0, 0}, 1, {});
  cl::tell_fire(told, 0, {20, 0, 0}, {470, 0, 0}, 1.1, {});
  cl::tell_fire(told, 0, {900, 0, 0}, {450, 0, 0}, 1.1, {});
  CHECK(told.nozzles.size() == 2);
}
