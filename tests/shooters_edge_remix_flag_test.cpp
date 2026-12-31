// Quake II's grapple and techs in the classic rules (classic remix's `cr_grapple q2`, `cr_techs
// q2`, M147): the settings mount Quake II's capture the flag and say what is missing without it;
// `hook` flies, bites the roof, draws the player up and holds him, and lets him down unhurt; the
// four techs lie in a deathmatch, one to a player, and each does what it does in Quake II.
//
// ge:summary Tests Quake II's grapple and techs played by the classic rules under classic remix
// ge:keywords test remix cr_grapple cr_techs hook tech_touch autodoc time-accel sigils items2
// ge:skill shooter testing
#include <bit>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "bsp/write.hpp"
#include "check.hpp"
#include "quakec/file.hpp"
#include "quakec/layout.hpp"
#include "quakec/vm.hpp"
#include "shooter/hull.hpp"
#include "shooter/pmove.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/remix/remix.hpp"
#include "shooters_edge/games/q1/net/qw_game.hpp"
#include "shooters_edge/games/q1/server/commands.hpp"
#include "shooters_edge/games/q1/server/qc_server.hpp"
#include "shooters_edge/games/q2/defs/q2_hook.hpp"
#include "shooters_edge/games/q2/defs/q2_tech_rules.hpp"
#include "vfs/pak.hpp"

namespace cl = shooters_edge::client;
namespace gc = ge::classic;
namespace br = ge::bsp;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;

namespace {

constexpr float kRoof = 600;

// A walled hall under a roof high enough for a fall that hurts, the start in the middle.
std::vector<uint8_t> hall() {
  br::BrushWorld world;
  world.models.resize(1);
  const auto box = [&](float x0, float y0, float z0, float x1, float y1, float z1) {
    const float lo[3] = {x0, y0, z0}, hi[3] = {x1, y1, z1};
    world.models[0].push_back(br::box_brush(lo, hi, sh::kSqSolid, "world/wall"));
  };
  box(-512, -512, -16, 512, 512, 0);
  box(-512, -512, kRoof, 512, 512, kRoof + 16);
  box(-528, -512, -16, -512, 512, kRoof);
  box(512, -512, -16, 528, 512, kRoof);
  box(-528, 512, -16, 528, 528, kRoof);
  box(-528, -528, -16, 528, -512, kRoof);
  br::Entity start;
  start.pairs = {{"classname", "info_player_deathmatch"}, {"origin", "0 0 24"}, {"angle", "90"}};
  world.entities.push_back(start);
  std::vector<uint8_t> bsp;
  std::string error;
  CHECK_MSG(br::write_brush_world(world, &bsp, &error), error);
  return bsp;
}

// The classic rules on the hall with the server lines `lines`.
struct Match {
  cl::Listen l;
  sv::QcServer* qc = nullptr;
  sh::MoveCmd cmd;

  explicit Match(std::vector<std::string> lines) {
    cl::SearchPath mine;
    cl::RemixFiles remix;  // the hall is in Quake II's format, a map of the other game's
    remix.played = "q1";
    remix.state.on = true;
    remix.state.other = "q2";
    std::string error;
    std::vector<uint8_t> pack;
    CHECK_MSG(ge::vfs::write_pak({{"maps/hall.bsp", hall()}}, &pack, &error), error);
    CHECK(cl::add_archive(remix.files, "pak0.pak", pack, error));
    std::unique_ptr<cl::LoadedMap> map = cl::load_remixed_map(mine, "hall", &remix, error);
    CHECK_MSG(map != nullptr, error);
    static const ge::quakec::Progs progs = [] {
      ge::quakec::Progs out;
      std::string why;
      CHECK_MSG(cl::baseline_progs(out, why), why);
      return out;
    }();
    cl::ListenOptions opt = shooters_edge::net::listen_options();
    opt.arsenal = std::move(lines);
    CHECK_MSG(cl::listen_start(l, progs, std::move(map), opt, error), error);
    qc = sv::qc_of(*l.rules);
    run(1);
  }
  void run(double seconds) {
    const double until = l.server->sv.time + seconds;
    while (l.server->sv.time < until) cl::listen_frame(l, cmd);
  }
  int32_t at(const char* name) const {
    const ge::quakec::Def* d = ge::quakec::find_field(*qc->q.vm.progs, name);
    CHECK_MSG(d != nullptr, name);
    return d == nullptr ? 0 : d->offset;
  }
  float f(const char* name, int32_t e = 1, int axis = 0) const {
    return std::bit_cast<float>(*ge::quakec::entity_field(qc->q.vm, e, at(name) + axis));
  }
  void set(const char* name, float v, int32_t e = 1, int axis = 0) {
    *ge::quakec::entity_field(qc->q.vm, e, at(name) + axis) = std::bit_cast<int32_t>(v);
  }
  void health(float v) { l.server->sv.edicts[1].health = v; }  // the server's own, told each frame
  void say(const char* line) { sv::client_command(*qc, 0, line); }
  bool loaded(std::string_view name) const {
    for (const std::string& n : l.server->sounds)
      if (n == name) return true;
    return false;
  }
  gc::Q2Hook hook() const { return gc::Q2Hook(int(f("hook_state"))); }
  gc::Q2Tech tech(int32_t e = 1) const { return gc::Q2Tech(int(f("tech", e))); }
  // The entity that is tech `t` lying in the world, 0 none.
  int32_t lies(gc::Q2Tech t) const {
    for (int32_t e = 2; e < l.server->sv.num_edicts; e++)
      if (!l.server->sv.edicts[size_t(e)].free && tech(e) == t) return e;
    return 0;
  }
};

}  // namespace

TEST(the_hook_draws_a_quake_player_to_the_roof_and_down_unhurt) {
  Match m({"set sv_grapple q2", "set sv_falldamage 1"});
  CHECK(m.loaded(gc::kQ2HookFiles.thrown) && !m.loaded(gc::kQ2TechTaken));
  m.l.view = {-89, 90, 0};
  m.run(0.1);
  m.say("hook");
  CHECK(m.hook() == gc::Q2Hook::flying);
  m.run(0.5);
  CHECK(m.hook() == gc::Q2Hook::flying && m.f("origin", 1, 2) < 30);
  m.run(0.6);
  CHECK(m.hook() == gc::Q2Hook::bitten);
  CHECK_MSG(m.f("velocity", 1, 2) > 500, std::to_string(m.f("velocity", 1, 2)));
  m.run(1.5);
  CHECK(m.hook() == gc::Q2Hook::hanging);
  const float up = m.f("origin", 1, 2);
  CHECK_MSG(up > kRoof - 90, std::to_string(up));
  m.run(1);
  CHECK(std::fabs(m.f("origin", 1, 2) - up) < 8);  // held there
  bool cable = false;
  for (const std::string& n : m.qc->effect_names) cable = cable || n == gc::kQ2HookCable;
  CHECK(cable);
  m.say("unhook");
  CHECK(m.hook() == gc::Q2Hook::none);
  const float health = m.f("health");
  m.run(0.5);
  CHECK(m.f("origin", 1, 2) < up - 40);
  m.run(2);
  CHECK(m.f("health") < health);  // let go that high, the fall is his own
  // Drawn down to the floor, he lands unhurt.
  m.health(100);
  m.say("hook");
  m.run(2.5);
  m.l.view = {89, 90, 0};
  m.run(0.05);
  m.say("hook");
  m.run(2);
  CHECK_MSG(m.f("origin", 1, 2) < 60 && m.f("health") == 100, std::to_string(m.f("health")));
}

TEST(a_quake_match_without_the_grapple_says_so) {
  Match m({});
  CHECK(!m.loaded(gc::kQ2HookFiles.thrown));
  m.say("hook");
  CHECK(m.hook() == gc::Q2Hook::none);
  m.run(3);
  for (int t = 1; t <= gc::kQ2Techs; t++) CHECK(m.lies(gc::Q2Tech(t)) == 0);
}

TEST(the_four_techs_lie_in_a_quake_deathmatch_one_to_a_player) {
  Match m({"set sv_techs q2"});
  m.run(1.5);  // the first come two seconds in
  int about = 0;
  for (int t = 1; t <= gc::kQ2Techs; t++)
    about += (m.lies(gc::Q2Tech(t)) != 0) + (m.tech() == gc::Q2Tech(t));
  CHECK_MSG(about == gc::kQ2Techs, std::to_string(about));
  // One at a time: thrown ahead, it lies there; another is not taken while he has one.
  m.set("tech", 4);
  CHECK(m.f("health") == 100);
  m.run(1.1);
  CHECK_MSG(m.f("health") == 115 || m.f("health") == 110, std::to_string(m.f("health")));
  CHECK(int(m.f("items2")) == 1 << 8);  // where the fourth rune shows
  m.say("drop tech");
  CHECK(m.tech() == gc::Q2Tech::none && m.lies(gc::Q2Tech::autodoc) != 0);
}

TEST(each_tech_does_in_quake_what_it_does_in_quake_ii) {
  const auto shots = [](float tech) {
    Match m({"set sv_techs q2"});
    m.set("tech", tech);
    m.set("ammo_shells", 100);
    m.cmd.buttons = sh::kButtonAttack;
    m.run(4);
    return 100 - m.f("ammo_shells");
  };
  const float slow = shots(1), quick = shots(3);
  CHECK_MSG(slow >= 7 && quick >= slow * 2 - 2, std::to_string(slow) + " " + std::to_string(quick));
  // A rocket at his feet: the shield halves it, the amplifier doubles it.
  const auto hurt = [](float tech) {
    Match m({"set sv_techs q2"});
    m.set("tech", tech);
    m.health(400);
    m.set("ammo_rockets", 10);
    m.set("items", m.f("items") + 32);
    m.l.impulse = 7;
    m.l.view = {89, 90, 0};
    m.run(0.5);
    m.health(400);
    m.cmd.buttons = sh::kButtonAttack;
    m.run(0.1);
    m.cmd.buttons = 0;
    m.run(0.4);
    return 400 - m.f("health");
  };
  const float plain = hurt(3), shield = hurt(1), amplified = hurt(2);
  const std::string all =
      std::to_string(plain) + " " + std::to_string(shield) + " " + std::to_string(amplified);
  CHECK_MSG(plain > 20 && std::fabs(shield - plain / 2) <= 3, all);
  CHECK_MSG(std::fabs(amplified - plain * 2) <= 6, all);
}

// The settings read Quake II's own files, from its capture the flag's folder, and say what is
// missing when it is not there.
TEST(the_settings_need_quake_iis_capture_the_flag) {
  namespace fs = std::filesystem;
  const fs::path root = fs::temp_directory_path() / "ge_se_flag_files";
  fs::remove_all(root);
  const auto put = [&](const fs::path& file) {
    fs::create_directories(file.parent_path());
    std::ofstream(file) << "bytes";
  };
  put(root / "quake/id1/here.txt");
  put(root / "quake2/baseq2/here.txt");
  cl::RemixSettings s;
  s.enabled = true;
  s.grapple = s.techs = "q2";
  CHECK(cl::asks_flag_things(s));
  std::vector<cl::KnownGame> games(1);
  games[0].id = "q2";
  games[0].basedir = (root / "quake2").string();
  std::string why;
  CHECK(cl::flag_install(s, games, why).empty() && !why.empty());
  // Our own grapple needs none of its files; its techs do.
  why.clear();
  s.items = "se";
  CHECK(cl::flag_install(s, games, why).empty() && !why.empty());
  why.clear();
  s.techs.clear();
  CHECK(cl::flag_install(s, games, why).empty() && why.empty());
  s.items.clear();
  s.techs = "q2";
  put(root / "quake2/ctf/ctf/tech1.wav");
  why.clear();
  cl::RemixState state;
  state.on = true;
  state.other = "q2";
  state.other_basedir = games[0].basedir;
  state.flag_basedir = cl::flag_install(s, games, why);
  CHECK_MSG(!state.flag_basedir.empty() && why.empty(), why);
  cl::RemixFiles r;
  CHECK_MSG(cl::open_remix(r, state, "q1", (root / "quake").string(), "id1", why), why);
  std::vector<uint8_t> store;
  CHECK(!gc::content::find_file(r.files, "ctf/tech1.wav", store).empty());
  CHECK(cl::remix_dress(r, s, "q1"));
  CHECK(r.grapple == "q2" && r.techs == "q2");
  s.techs.clear();
  CHECK(cl::remix_dress(r, s, "q1") && r.grapple == "q2" && r.techs.empty());
  r.state.flag_basedir.clear();
  cl::remix_dress(r, s, "q1");
  CHECK(r.grapple.empty());
  s.items = "se";
  // In every game whose rules throw it.
  for (const char* played : {"q1", "q2", "q3", "rtcw"}) {
    cl::remix_dress(r, s, played);
    CHECK_MSG(r.grapple == "q2", std::string(played));
  }
  cl::remix_dress(r, s, "doom");
  CHECK(r.grapple.empty());
  fs::remove_all(root);
}
