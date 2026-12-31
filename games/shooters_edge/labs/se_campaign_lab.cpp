// LAB `se-campaign`: does a single-player program (the campaign's form, crc 5927) load and run on
// the mod server through its own layout table?
//
// The program is the player's own (`--game`: a release zip, a pack or an installed folder, its
// first pack's `progs.dat`, read by classic-enhance's source and never kept), or the test mod's
// single-player stub when no game is given (the smoke run). Tables: the program (its crc, the
// form it names, its size); the layout check, every engine-side global and field of that form
// against the program's definitions; the builtins it declares by number, each against what the
// server's catalogue installs for its form; the packs (whether the full game's second pack is
// there, which opens episodes 2 to 4). Pictures: the two forms' offsets compared name by name
// (where the single-player table shifts against the multiplayer one), and the autoaim on the
// arena from the side (the line of sight, the target, the aim the builtin hands back).
//
// ge:summary Lab: a single-player program on its layout table: the check, builtins, autoaim
// ge:keywords lab se-campaign single-player campaign layout-table layout-check crc 5927 form
// ge:keywords autoaim sv_aim builtins registered pop-lmp pak1 episodes progs-dat
// ge:skill quakec shooter labs
// ge:test tests/quakec_layout_test.cpp tests/shooters_edge_qc_single_player_test.cpp
#include <algorithm>
#include <chrono>
#include <cmath>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "arena_chart.hpp"
#include "campaign_free.hpp"
#include "campaign_movers.hpp"
#include "campaign_pickups.hpp"
#include "campaign_things.hpp"
#include "core/libm/libm.hpp"
#include "core/num_text.hpp"
#include "lab/chart.hpp"
#include "pack_mod.hpp"
#include "quakec/file.hpp"
#include "quakec/layout.hpp"
#include "shooters_edge/client/listen/campaign_view.hpp"
#include "shooters_edge/enhance/source.hpp"
#include "shooters_edge/games/q1/server/campaign.hpp"
#include "shooters_edge/games/q1/server/campaign_save.hpp"
#include "shooters_edge/games/q1/server/catalogue.hpp"
#include "shooters_edge/games/q1/server/commands.hpp"
#include "shooters_edge/games/q1/server/mod_match.hpp"
#include "shooters_edge/games/q1/server/q1_save.hpp"
#include "shooters_edge/games/q1/server/qc_server.hpp"
#include "shooters_edge/games/q1/server/test_mod.hpp"
#include "shooters_edge/server/baseline_mod.hpp"
#include "shooters_edge/server/bsp_map.hpp"
#include "shooters_edge/sim/arena.hpp"
#include "vfs/pak.hpp"

namespace {

namespace gl = ge::lab;
namespace pg = ge::quakec;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;
namespace la = shooters_edge::labs;
namespace cl = shooters_edge::client;
namespace ce = ge::enhance;
using ge::core::num::to_fixed;
using Inputs = std::vector<std::pair<std::string, std::string>>;

// The program to run and where it came from; `packs` the files the packs hold (empty for the stub).
struct Loaded {
  pg::Progs progs;
  std::string from;
  bool pak1 = false;             // a later pack beside the first
  bool pop_lmp = false;          // gfx/pop.lmp in the packs: the full game (`registered` 1)
  std::vector<uint8_t> content;  // every pack's files (empty for the stub)
  ge::vfs::Pak pak;
};

// The packs' maps for the campaign host: a map file read into the spec, its bytes kept until the
// next call.
struct PackMaps {
  const Loaded* l = nullptr;
  std::unique_ptr<sv::BspMap> bsp;
  std::vector<std::string> asked;
};

bool pack_map(void* ctx, const std::string& name, sv::MapSpec& out, std::string& error) {
  auto& m = *static_cast<PackMaps*>(ctx);
  m.asked.push_back(name);
  const ge::vfs::PakEntry* e = ge::vfs::pak_find(m.l->pak, ("maps/" + name + ".bsp").c_str());
  if (e == nullptr) {
    error = "no maps/" + name + ".bsp in the packs; next: pass --map with a map the packs hold";
    return false;
  }
  m.bsp = std::make_unique<sv::BspMap>();
  return sv::read_bsp_map(ge::vfs::pak_file(m.l->content, *e), name, m.bsp.get(), &out, error);
}

// The campaign stub's maps: the arena under its world.
bool stub_map(void* ctx, const std::string& name, sv::MapSpec& out, std::string& /*error*/) {
  static_cast<PackMaps*>(ctx)->asked.push_back(name);
  out.models = sv::arena_models();
  out.entities = sv::kStubEntities;
  return true;
}

bool load_program(gl::Lab& lab, Loaded& out) {
  std::string error;
  const std::string& game = lab.arg("game");
  if (game.empty()) {
    out.from = "the test mod's single-player stub";
    if (!sv::build_single_player_stub(out.progs, error)) {
      lab.fail("se-campaign: the stub did not assemble: " + error,
               "next: run tests/shooters_edge_qc_single_player_test.cpp");
      return false;
    }
    return true;
  }
  ce::Source src;
  if (!ce::open_source(game, &src, &error)) {
    lab.fail("se-campaign: " + error, "next: pass --game=<a release zip, a pack or a folder>");
    return false;
  }
  std::vector<uint8_t> content = src.content();
  // `--mod`: a mission pack's packs over the game's, its program and maps winning.
  if (const std::string& mod = lab.arg("mod"); !mod.empty()) {
    if (!la::lay_mod(game, mod, content, error)) {
      lab.fail("se-campaign: " + error, "next: pass --mod=<the pack's folder beside id1>");
      return false;
    }
  }
  ge::vfs::Pak pak;
  if (!ge::vfs::read_pak(content, &pak, &error)) {
    lab.fail("se-campaign: the pack does not read: " + error, "next: check the --game path");
    return false;
  }
  out.pak1 = !src.later.empty();
  out.pop_lmp = ge::vfs::pak_find(pak, "gfx/pop.lmp") != nullptr;
  out.content = content;
  out.pak = pak;
  const ge::vfs::PakEntry* e = ge::vfs::pak_find(pak, "progs.dat");
  if (e == nullptr) {
    lab.fail("se-campaign: the packs hold no progs.dat", "next: pass the game's own folder");
    return false;
  }
  // `--progs`: a program of our own (campaign) on the pack's maps.
  if (const std::string& own = lab.arg("progs"); !own.empty()) {
    if (!sv::own_mod(own, out.progs, error)) {
      lab.fail("se-campaign: " + error, "next: pass --progs=campaign");
      return false;
    }
    out.from = "our " + own;
    return true;
  }
  const std::span<const uint8_t> bytes = ge::vfs::pak_file(content, *e);
  out.from = "progs.dat of " + game;
  if (!pg::load_progs(bytes.data(), bytes.size(), out.progs, error, pg::every_form())) {
    lab.fail("se-campaign: the program was refused: " + error,
             "next: read the refusal; a crc of another form needs that form's table "
             "(kits/quakec/layout.hpp)");
    return false;
  }
  return true;
}

void program_tables(gl::Lab& lab, const Loaded& l) {
  const pg::Progs& p = l.progs;
  const pg::Layout* form = p.layout;
  int builtins = 0;
  for (const pg::Function& f : p.functions) builtins += f.first_statement < 0 ? 1 : 0;
  gl::LabTable t{"the program", {"what", "value"}, {}};
  t.rows = {{"from", l.from},
            {"crc", std::to_string(p.crc)},
            {"form", form != nullptr ? form->name : "none"},
            {"functions", std::to_string(p.functions.size() - 1 - builtins)},
            {"builtins declared", std::to_string(builtins)},
            {"statements", std::to_string(p.statements.size())},
            {"global words", std::to_string(p.globals.size())},
            {"entity words", std::to_string(p.entityfields)}};
  lab.table(t);
  lab.metric("program.crc", p.crc, "crc");
  lab.metric("program.statements", static_cast<double>(p.statements.size()), "count");
  if (form == nullptr) return;

  gl::LabTable check{std::string("the layout check: the ") + form->name + " form",
                     {"table", "name", "type", "offset", "the program has"},
                     {}};
  int declared = 0;
  for (int k = 0; k < 2; k++) {
    const int n = k == 0 ? form->num_globals : form->num_fields;
    for (int i = 0; i < n; i++) {
      const pg::LayoutEntry& e = k == 0 ? form->globals[i] : form->fields[i];
      const pg::Def* d = k == 0 ? pg::find_global(p, e.name) : pg::find_field(p, e.name);
      declared += d != nullptr ? 1 : 0;
      check.rows.push_back(
          {k == 0 ? "global" : "field", e.name, pg::type_name(e.type), std::to_string(e.offset),
           d == nullptr
               ? "(not declared)"
               : std::string(pg::type_name(d->type)) + " at " + std::to_string(d->offset)});
    }
  }
  lab.table(check);
  lab.metric("layout.entries", form->num_globals + form->num_fields, "count");
  lab.metric("layout.declared", declared, "count");
}

void builtin_table(gl::Lab& lab, const sv::QcServer& s) {
  const pg::Progs& p = *s.progs;
  gl::LabTable t{"the builtins the program declares, against the server's table for its form",
                 {"#", "the program's name", "the server installs"},
                 {}};
  int missing = 0;
  for (const pg::Function& f : p.functions) {
    if (f.first_statement >= 0) continue;
    const int n = -f.first_statement;
    const bool in = n < static_cast<int>(s.q.vm.builtins.size()) &&
                    s.q.vm.builtins[static_cast<size_t>(n)].fn != nullptr;
    missing += in ? 0 : 1;
    t.rows.push_back({std::to_string(n), pg::progs_string(p, f.name),
                      in ? s.q.vm.builtins[static_cast<size_t>(n)].name : "(none)"});
  }
  lab.table(t);
  lab.metric("builtins.missing", missing, "count");
}

// The single-player offsets minus the multiplayer ones, name by name, in the single-player order.
void draw_shift(gl::Lab& lab, const Inputs& in) {
  const pg::Layout& sp = pg::kSinglePlayerLayout;
  const pg::Layout& mp = pg::kMultiplayerLayout;
  gl::LineChart c;
  c.frame = {"THE SINGLE-PLAYER TABLE AGAINST THE MULTIPLAYER ONE",
             "every engine-side name both forms have, in the single-player order", "entry",
             "single-player offset - multiplayer offset (words)"};
  gl::Trace globals{"globals", {}, {}}, fields{"fields", {}, {}};
  for (int i = 0; i < sp.num_globals; i++) {
    const pg::LayoutEntry* m = pg::layout_global(mp, sp.globals[i].name);
    if (m == nullptr) continue;
    globals.x.push_back(i);
    globals.y.push_back(sp.globals[i].offset - m->offset);
  }
  for (int i = 0; i < sp.num_fields; i++) {
    const pg::LayoutEntry* m = pg::layout_field(mp, sp.fields[i].name);
    if (m == nullptr) continue;
    fields.x.push_back(i);
    fields.y.push_back(sp.fields[i].offset - m->offset);
  }
  c.traces = {globals, fields};
  c.rules = {0};
  c.spikes = false;
  la::shoot(lab, "layout-shift", gl::line_chart(c),
            "How far each engine-side global and field of the single-player form sits from the "
            "same name in the multiplayer form. Globals: -1 after newmis (absent), then +2 after "
            "deathmatch, coop and teamplay. Fields: -1 after lastruntime (absent), +2 after "
            "punchangle (3 words), +3 after idealpitch. One table per form is what the adapter "
            "and the builtins read, so the shift lives here and nowhere else.",
            "both lines in flat steps only, no step anywhere but at those names; nothing past "
            "the table's end",
            in);
}

// The autoaim on the arena: a shooter, a target ahead and above, the aim handed back.
void autoaim(gl::Lab& lab, const Inputs& in) {
  pg::Progs stub;
  std::string error;
  if (!sv::build_single_player_stub(stub, error)) return;
  sv::QcServerOptions o;
  o.loop.max_edicts = 64;
  std::unique_ptr<sv::QcServer> s = sv::make_qc_server(stub, o, error);
  if (!s) {
    lab.fail("se-campaign: no server: " + error, "next: run the single-player test");
    return;
  }
  sv::MapSpec map;
  map.models = sv::arena_models();
  map.entities = sv::kStubEntities;
  if (!sv::load_map(*s, map, error)) {
    lab.fail("se-campaign: the map did not load: " + error, "next: run the single-player test");
    return;
  }
  sv::server_command(*s, "sv_aim 0.93");  // the classic cone (off by default)
  const pg::LayoutFields f = pg::kSinglePlayerLayout.f;
  pg::Vm& vm = s->q.vm;
  auto box = [&](sh::Vec3f at, float takedamage) {
    shooters_edge::sim::enter_qc(s->q, s->sv);
    const int e = shooters_edge::sim::qc_spawn_entity(s->q);
    *pg::entity_field(vm, e, f.solid) = pg::as_word(2.0f);
    *pg::entity_field(vm, e, f.takedamage) = pg::as_word(takedamage);
    shooters_edge::sim::flush_to_world(s->q);
    sh::set_size(s->sv, e, {-16, -16, -24}, {16, 16, 32});
    sh::set_origin(s->sv, e, at);
    shooters_edge::sim::refresh_from_world(s->q);
    shooters_edge::sim::leave_qc(s->q);
    return e;
  };
  const sh::Vec3f eye{-416, -256, 24};
  const int shooter = box(eye, 0);
  const float rise = static_cast<float>(lab.arg_num("rise"));
  const sh::Vec3f at{-216, -256, 24 + rise};
  box(at, 2);
  // aim(shooter) with v_forward along +x, as a program would call it after makevectors.
  shooters_edge::sim::enter_qc(s->q, s->sv);
  const int fwd = pg::kSinglePlayerLayout.g.v_forward;
  pg::set_global_float(vm, fwd, 1);
  pg::set_global_float(vm, fwd + 1, 0);
  pg::set_global_float(vm, fwd + 2, 0);
  pg::set_global_int(vm, pg::parm(0), pg::entity_value(vm, shooter));
  pg::set_global_float(vm, pg::parm(1), 1000);
  vm.argc = 2;
  vm.builtins[44].fn(vm);
  const sh::Vec3f aim{pg::global_float(vm, pg::kGlobalReturn),
                      pg::global_float(vm, pg::kGlobalReturn + 1),
                      pg::global_float(vm, pg::kGlobalReturn + 2)};
  shooters_edge::sim::leave_qc(s->q);
  const float pitch =
      static_cast<float>(ge::core::libm::atan2(aim.z, std::sqrt(aim.x * aim.x + aim.y * aim.y))) *
      57.29578f;
  lab.metric("autoaim.pitch", pitch, "deg");
  gl::LabTable t{"the autoaim", {"what", "value"}, {}};
  t.rows = {{"sv_aim", s->cvars.find("sv_aim")->value},
            {"target above the shooter units", to_fixed(rise, 0)},
            {"aim", to_fixed(aim.x, 4) + " " + to_fixed(aim.y, 4) + " " + to_fixed(aim.z, 4)},
            {"pitch up deg", to_fixed(pitch, 2)}};
  lab.table(t);

  gl::LineChart c;
  c.frame = {"AUTOAIM FROM THE SIDE", "the arena, x against z; the target 200 ahead", "x (units)",
             "z (units)"};
  const sh::Vec3f start = eye + sh::Vec3f{0, 0, 20};
  gl::Trace sight{"line of sight", {start.x, start.x + 260}, {start.z, start.z}};
  gl::Trace aimed{
      "aim handed back", {start.x, start.x + 260 * aim.x}, {start.z, start.z + 260 * aim.z}};
  gl::Trace boxes{"shooter and target", {}, {}};
  la::rect(boxes, eye + sh::Vec3f{-16, -16, -24}, eye + sh::Vec3f{16, 16, 32}, 0, 2);
  la::rect(boxes, at + sh::Vec3f{-16, -16, -24}, at + sh::Vec3f{16, 16, 32}, 0, 2);
  c.traces = {boxes, sight, aimed};
  c.spikes = false;
  la::shoot(lab, "autoaim-side", gl::line_chart(c),
            "A single-player program's aim (builtin 44) with the shooter looking level along +x "
            "and a target that takes aimed damage ahead and above: nothing lies on the line of "
            "sight, so the builtin turns onto the target nearest it (within sv_aim's cosine) by "
            "correcting the pitch alone.",
            "the aim line passing through the target box's middle; the heading unchanged (the "
            "aim stays in this x-z plane)",
            in);
}

// THE SAVE CHECKED (games/q1/server/campaign_save.hpp): the game saved now, the save loaded into a
// second campaign (`load` and `load_ctx` its own maps), and both run on `frames` frames with the
// same packets (`packet(i)`, null for none): the frame their digests part at, -1 when they never
// do.
struct SaveCheck {
  bool ok = false;
  std::string why;
  size_t bytes = 0;
  int frames = 0, parted = -1;
  double save_ms = 0, load_ms = 0;
  double saved_at = 0;         // the server's time when saved, s
  std::string a_maps, b_maps;  // the maps each started after the save
  gl::Trace a_x{"never saved: the player's x / 10", {}, {}};
  gl::Trace b_x{"loaded: the player's x / 10", {}, {}};
  gl::Trace a_live{"never saved: entities live / 10", {}, {}};
  gl::Trace b_live{"loaded: entities live / 10", {}, {}};
};

template <class Packet>
SaveCheck save_and_go_on(sv::Campaign& a, const sv::CampaignOptions& opt, int frames,
                         Packet packet) {
  SaveCheck r;
  std::vector<uint8_t> file;
  const auto t0 = std::chrono::steady_clock::now();
  if (!sv::campaign_save(a, file, r.why)) return r;
  const auto t1 = std::chrono::steady_clock::now();
  sv::Campaign b;
  if (!sv::campaign_load(b, *a.progs, opt, file, "lab", r.why)) return r;
  const auto t2 = std::chrono::steady_clock::now();
  r.ok = true;
  r.saved_at = a.server->sv.time;
  const size_t a_from = a.history.size(), b_from = b.history.size();
  r.bytes = file.size();
  r.save_ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
  r.load_ms = std::chrono::duration<double, std::milli>(t2 - t1).count();
  const auto live = [](const sv::QcServer& s) {
    int n = 0;
    for (int e = 1; e < s.sv.num_edicts; e++) n += s.sv.edicts[static_cast<size_t>(e)].free ? 0 : 1;
    return n / 10.0;
  };
  if (sv::campaign_digest(*sv::qc_of(a.server)) != sv::campaign_digest(*sv::qc_of(b.server)))
    r.parted = 0;
  for (int i = 0; i < frames && r.parted < 0; i++) {
    const sh::Packet* p = packet(i);
    std::string error;
    if (!sv::campaign_frame(a, p, p ? 1 : 0, error) || !sv::campaign_frame(b, p, p ? 1 : 0, error))
      break;
    if (!a.server || !b.server) break;
    sv::clear_frame(a.server->out);
    sv::clear_frame(b.server->out);
    r.frames = i + 1;
    const double at = (i + 1) * sv::kCampaignStep;
    r.a_x.x.push_back(at), r.a_x.y.push_back(a.server->sv.edicts[1].origin.x / 10);
    r.b_x.x.push_back(at), r.b_x.y.push_back(b.server->sv.edicts[1].origin.x / 10);
    r.a_live.x.push_back(at), r.a_live.y.push_back(live(*sv::qc_of(a.server)));
    r.b_live.x.push_back(at), r.b_live.y.push_back(live(*sv::qc_of(b.server)));
    if (sv::campaign_digest(*sv::qc_of(a.server)) != sv::campaign_digest(*sv::qc_of(b.server)))
      r.parted = i + 1;
  }
  for (size_t k = a_from; k < a.history.size(); k++) r.a_maps += " " + a.history[k];
  for (size_t k = b_from; k < b.history.size(); k++) r.b_maps += " " + b.history[k];
  return r;
}

// The campaign host on the campaign stub: a new game on `first`, the level change its thinker
// asks for, the parms and the runes carried, then a restart.
void campaign_flow(gl::Lab& lab) {
  pg::Progs mod;
  std::string error;
  if (!sv::build_campaign_stub(mod, error)) {
    lab.fail("se-campaign: " + error, "next: run tests/shooters_edge_campaign_test.cpp");
    return;
  }
  PackMaps maps;
  sv::CampaignOptions o;
  o.server.loop.max_edicts = 64;
  o.load = &stub_map;
  o.load_ctx = &maps;
  o.settings = {"skill 1.4", "deathmatch 0"};
  sv::Campaign c;
  if (!sv::campaign_new_game(c, mod, o, "first", error)) {
    lab.fail("se-campaign: the campaign did not start: " + error,
             "next: run tests/shooters_edge_campaign_test.cpp");
    return;
  }
  sv::campaign_join(c, 0, "player");
  const pg::LayoutFields& f = pg::kSinglePlayerLayout.f;
  auto field = [&](int e, int ofs) {
    return pg::as_float(*pg::entity_field(sv::qc_of(c.server)->q.vm, e, ofs));
  };
  gl::LabTable t{
      "the campaign host on the campaign stub",
      {"map", "time at the first frame", "skill", "player health", "maps played", "serverflags"},
      {}};
  auto row = [&] {
    t.rows.push_back({c.history.back(), to_fixed(c.server->sv.time, 4),
                      c.server->cvars.find("skill")->value, to_fixed(field(1, f.health), 0),
                      to_fixed(field(1, f.frags), 0), to_fixed(c.serverflags, 0)});
  };
  row();
  int frames = 0;
  while (c.history.size() < 2 && frames < 400) {
    if (!sv::campaign_frame(c, nullptr, 0, error)) break;
    frames++;
  }
  row();
  sv::server_command(*sv::qc_of(c.server), "restart");
  sv::campaign_frame(c, nullptr, 0, error);
  row();
  lab.table(t);
  PackMaps loaded_maps;
  sv::CampaignOptions lo = o;
  lo.load_ctx = &loaded_maps;
  const SaveCheck sc = save_and_go_on(c, lo, 200, [](int) { return nullptr; });
  lab.metric("campaign.save.ok", sc.ok ? 1 : 0, "bool");
  lab.metric("campaign.save.parted", sc.parted, "frame");
  lab.metric("campaign.save.frames", sc.frames, "frames");
  if (!sc.ok) lab.fail("se-campaign: the stub's save: " + sc.why, "next: run the save's tests");
  lab.metric("campaign.change_frame", frames, "frames");
  lab.metric("campaign.carried_health", field(1, f.health), "units");
  lab.note(
      "the campaign stub's level change: expected health 100, 75, 75; maps played 0, 1, 1; "
      "serverflags 0, 1, 1; skill 1 throughout; every map's first frame at 1.2");
}

constexpr double kExitWait = 2.5;  // s after the intermission before the attack is held

// The player's own program on its own map: the campaign host's map start with the full rules.
void pack_campaign(gl::Lab& lab, const Loaded& l) {
  PackMaps maps;
  maps.l = &l;
  sv::CampaignOptions o;
  o.server.loop.max_edicts = 1024;
  o.load = &pack_map;
  o.load_ctx = &maps;
  o.registered = l.pop_lmp;
  o.settings = {"skill " + lab.arg("skill"), "deathmatch " + lab.arg("deathmatch"),
                "coop " + lab.arg("coop"), "teamplay " + lab.arg("teamplay")};
  sv::Campaign c;
  std::string error;
  const std::string map = lab.arg("map");
  const bool ok = sv::campaign_new_game(c, l.progs, o, map, error);
  la::ThingsWatch things;
  if (ok && lab.arg_num("things") > 0) la::things_loaded(things, c);
  gl::LabTable t{"the campaign host on the player's own map", {"what", "value"}, {}};
  t.rows.push_back({"map", map});
  t.rows.push_back({"started", ok ? "yes" : "no: " + error});
  if (ok) {
    sv::campaign_join(c, 0, "player");
    if (lab.arg_num("things") > 0)
      la::things_table(lab, things, c, l.progs, lab.arg_num("things"), lab.arg("hurt"),
                       lab.arg("beside"));
    if (lab.arg_num("movers") > 0) la::movers_table(lab, c, l.progs, lab.arg_num("movers"));
    if (lab.arg_num("pickups") > 0) {
      const la::PickupCounts n = la::pickups_table(lab, c, l.progs, lab.arg_num("pickups"));
      lab.metric("pack.pickups.items", n.items, "count");
      lab.metric("pack.pickups.taken", n.taken, "count");
      lab.metric("pack.pickups.back", n.back, "count");
      lab.metric("pack.pickups.text_only", n.text_only, "count");
      t.rows.push_back({"pickups: on the map, taken, shown again later",
                        std::to_string(n.items) + ", " + std::to_string(n.taken) + ", " +
                            std::to_string(n.back)});
    }
    const int seconds = static_cast<int>(lab.arg_num("seconds"));
    const int frames = static_cast<int>(seconds / sv::kCampaignStep);
    // The player's hands: the forward axis held (and the view's yaw), a packet a frame.
    sh::Packet p;
    for (sh::MoveCmd& cmd : p.cmds) {
      cmd.msec = 14;
      cmd.forward = static_cast<int16_t>(lab.arg_num("forward"));
      cmd.angles.y = static_cast<float>(lab.arg_num("yaw"));
    }
    const sh::Vec3f start = c.server->sv.edicts[1].origin;
    double walked = 0;
    sh::Vec3f last = start;
    // The client data on the way (client_data.hpp): the blows, the punch, the ideal pitch.
    int blows = 0, blood = 0, armour = 0;
    float punch = 0, ideal_lo = 0, ideal_hi = 0;
    const bool fire = lab.arg_num("fire") != 0;
    gl::Trace ideal_line{"the ideal pitch (deg)", {}, {}}, punch_line{"the punch (deg)", {}, {}};
    gl::Trace health_line{"health / 10", {}, {}};
    std::vector<gl::Mark> blow_marks;
    cl::CampaignView effect_view;
    std::vector<cl::Effect> effects;
    int particles = 0;
    for (int i = 0; i < frames && c.server; i++) {
      p.sequence = static_cast<uint32_t>(i + 1);
      for (sh::MoveCmd& cmd : p.cmds) cmd.buttons = fire && (i & 1) ? 1 : 0;
      if (!sv::campaign_frame(c, &p, 1, error)) break;
      if (!c.server) break;
      const sh::Vec3f now = c.server->sv.edicts[1].origin;
      walked += static_cast<double>(sh::length(now - last));
      last = now;
      const sv::ClientBlow& b = c.server->clients[0].blow;
      if (b.hit) blows++, blood += b.blood, armour += b.armor;
      punch = std::min(punch, c.server->sv.edicts[1].punchangle.x);
      const int ip = sv::qc_of(c.server)->q.layout->f.idealpitch;
      const float ideal = pg::as_float(*pg::entity_field(sv::qc_of(c.server)->q.vm, 1, ip));
      ideal_lo = std::min(ideal_lo, ideal), ideal_hi = std::max(ideal_hi, ideal);
      const double at = c.server->sv.time;
      ideal_line.x.push_back(at), ideal_line.y.push_back(ideal);
      punch_line.x.push_back(at), punch_line.y.push_back(c.server->sv.edicts[1].punchangle.x);
      health_line.x.push_back(at), health_line.y.push_back(c.server->sv.edicts[1].health / 10);
      if (b.hit) blow_marks.push_back({at, "-" + std::to_string(b.blood)});
      // The effects the window would draw: the temporary entities and the particle bursts.
      cl::read_effects(effect_view, c.server->out.unreliable, effects);
      for (const sv::NetEvent& ev : c.server->out.events)
        if (ev.kind == sv::EventKind::particle) particles++;
      sv::clear_frame(c.server->out);
    }
    int by_kind[7] = {};
    for (const cl::Effect& e : effects) by_kind[static_cast<int>(e.kind)]++;
    t.rows.push_back({"effects (impact, spike, explosion, teleport, lava, beam; particle bursts)",
                      std::to_string(by_kind[0]) + ", " + std::to_string(by_kind[1]) + ", " +
                          std::to_string(by_kind[2]) + ", " + std::to_string(by_kind[3]) + ", " +
                          std::to_string(by_kind[4]) + ", " + std::to_string(by_kind[5]) + "; " +
                          std::to_string(particles)});
    t.rows.push_back({"unread on the unreliable stream",
                      effect_view.unknown.empty() ? "(none)" : effect_view.unknown});
    lab.metric("pack.effects", static_cast<double>(effects.size()), "count");
    lab.metric("pack.effects.unread", effect_view.unread, "bytes");
    gl::LineChart chart;
    chart.frame = {"THE CLIENT DATA ON A WALK",
                   "map " + map + ", yaw " + lab.arg("yaw") + ", forward " + lab.arg("forward") +
                       (fire ? ", firing" : ""),
                   "server time (s)", "degrees; health / 10"};
    chart.traces = {ideal_line, punch_line, health_line};
    chart.marks = blow_marks;
    chart.spikes = false;
    const gl::Chart drawn = gl::line_chart(chart);
    lab.shot({"client-data",
              drawn.title,
              "What the server sends the player of himself each frame on the walk: the pitch "
              "his view drifts to with lookspring (positive: down a slope), the program's punch "
              "on the view when he fires (decaying 10 degrees a second), and his health; each "
              "blow he took is a mark with the blood it cost.",
              "the ideal pitch off zero only on the stairs; a mark at every drop of the health; "
              "the punch springing back to zero after each shot",
              {}},
             gl::to_picture(drawn.plot), gl::Det::measured);
    t.rows.push_back({"blows taken (blood, armour)", std::to_string(blows) + " (" +
                                                         std::to_string(blood) + ", " +
                                                         std::to_string(armour) + ")"});
    t.rows.push_back({"the punch's most (pitch)", to_fixed(punch, 2) + " deg"});
    t.rows.push_back({"the ideal pitch's range",
                      to_fixed(ideal_lo, 2) + " .. " + to_fixed(ideal_hi, 2) + " deg"});
    lab.metric("pack.blows", blows, "count");
    lab.metric("pack.punch", punch, "deg");
    lab.metric("pack.ideal_pitch.lo", ideal_lo, "deg");
    lab.metric("pack.ideal_pitch.hi", ideal_hi, "deg");
    if (c.server) {
      const sh::Edict& pl = c.server->sv.edicts[1];
      t.rows.push_back({"the player move", c.server->sv.set.playermove == sh::PlayerMove::original
                                               ? "original"
                                               : "arena"});
      t.rows.push_back({"the player: start, end",
                        to_fixed(start.x, 1) + " " + to_fixed(start.y, 1) + " " +
                            to_fixed(start.z, 1) + " -> " + to_fixed(pl.origin.x, 1) + " " +
                            to_fixed(pl.origin.y, 1) + " " + to_fixed(pl.origin.z, 1)});
      t.rows.push_back({"the player: walked, on the ground",
                        to_fixed(walked, 1) + " units, " +
                            ((pl.flags & sh::kFlagOnGround) != 0 ? "yes" : "no")});
      lab.metric("pack.walked", walked, "units");
    }
    // The save: made after the walk, loaded into a second campaign, both walked on.
    if (c.server && lab.arg_num("save") > 0) {
      PackMaps loaded_maps;
      loaded_maps.l = &l;
      sv::CampaignOptions lo = o;
      lo.load_ctx = &loaded_maps;
      const int more = static_cast<int>(lab.arg_num("save") / sv::kCampaignStep);
      const SaveCheck sc = save_and_go_on(c, lo, more, [&](int i) {
        p.sequence = static_cast<uint32_t>(frames + i + 1);
        for (sh::MoveCmd& cmd : p.cmds) {
          cmd.buttons = fire && (i & 1) ? 1 : 0;
          cmd.angles.y = static_cast<float>(lab.arg_num("yaw")) + static_cast<float>(i % 360);
        }
        return &p;
      });
      t.rows.push_back({"the save", sc.ok ? std::to_string(sc.bytes) + " bytes, written in " +
                                                to_fixed(sc.save_ms, 2) + " ms, loaded in " +
                                                to_fixed(sc.load_ms, 1) + " ms"
                                          : "refused: " + sc.why});
      t.rows.push_back({"the loaded game against the one never saved",
                        sc.parted < 0
                            ? "the same digest every frame of " + std::to_string(sc.frames)
                            : "parted at frame " + std::to_string(sc.parted)});
      t.rows.push_back({"maps started after the save (never saved; loaded)",
                        (sc.a_maps.empty() ? " none" : sc.a_maps) + ";" +
                            (sc.b_maps.empty() ? " none" : sc.b_maps)});
      lab.metric("pack.save.bytes", static_cast<double>(sc.bytes), "bytes");
      lab.metric("pack.save.parted", sc.parted, "frame");
      lab.metric("pack.save.frames", sc.frames, "frames");
      if (sc.ok) {
        gl::LineChart sch;
        sch.frame = {"THE SAVE LOADED AND PLAYED ON",
                     "map " + map + ": saved at " + to_fixed(sc.saved_at, 1) +
                         " s, both games given the same commands" +
                         (sc.a_maps.empty() ? "" : "; then" + sc.a_maps),
                     "seconds after the save", "the player's x / 10; entities live / 10"};
        sch.traces = {sc.a_x, sc.b_x, sc.a_live, sc.b_live};
        sch.spikes = false;
        const gl::Chart sch_drawn = gl::line_chart(sch);
        lab.shot({"save-continue",
                  sch_drawn.title,
                  "The game saved, its save loaded into a second campaign (the map started "
                  "again, the save's state read over it), and both played on with the same "
                  "commands, turning as they walk: the player's place and the live entities "
                  "(the monsters, their missiles, the gibs) of each.",
                  "each loaded line exactly over its never-saved line (one line seen per pair), "
                  "and the table's digest the same every frame",
                  {}},
                 gl::to_picture(sch_drawn.plot), gl::Det::measured);
      }
    }
    // The classic text save: written, read into a third campaign, written again; then both
    // games walked on side by side (the text keeps less, so they may part: when is measured).
    if (c.server && lab.arg_num("save") > 0) {
      PackMaps text_maps;
      text_maps.l = &l;
      sv::CampaignOptions lo = o;
      lo.load_ctx = &text_maps;
      std::string text, again, why;
      sv::Campaign b;
      const bool wrote = sv::q1_save_text(c, text, why);
      const bool read = wrote && sv::q1_load_text(b, l.progs, lo, text, "lab", "player", why);
      const bool same = read && sv::q1_save_text(b, again, why) && again == text;
      int lines = 0;
      for (const char ch : text) lines += ch == '\n' ? 1 : 0;
      t.rows.push_back({"the classic text save",
                        !read ? "refused: " + why
                              : std::to_string(text.size()) + " bytes, " + std::to_string(lines) +
                                    " lines; read back and written again: " +
                                    (same ? "the same text" : "a different text")});
      lab.metric("pack.classic.same", same ? 1 : 0, "bool");
      if (read) {
        int parted = -1, ran = 0;
        const int more = static_cast<int>(lab.arg_num("save") / sv::kCampaignStep);
        for (int i = 0; i < more; i++) {
          sh::Packet q = p;
          q.sequence = static_cast<uint32_t>(frames + more + i + 1);
          if (!sv::campaign_frame(c, &q, 1, why) || !sv::campaign_frame(b, &q, 1, why)) break;
          if (!c.server || !b.server) break;
          sv::clear_frame(c.server->out);
          sv::clear_frame(b.server->out);
          ran = i + 1;
          if (parted < 0 && sv::campaign_digest(*sv::qc_of(c.server)) !=
                                sv::campaign_digest(*sv::qc_of(b.server)))
            parted = ran;
        }
        // Where the two games stand after the walk: they keep the program's state, so they stay
        // the same game (the player near his place, the same monsters killed) though no longer
        // bit for bit.
        double apart = -1;
        std::string ends = "a game ended";
        if (c.server && b.server) {
          const auto& pa = c.server->sv.edicts[1].origin;
          const auto& pb = b.server->sv.edicts[1].origin;
          const double dx = pa.x - pb.x, dy = pa.y - pb.y, dz = pa.z - pb.z;
          apart = std::sqrt(dx * dx + dy * dy + dz * dz);
          const pg::LayoutFields& lf = sv::qc_of(c.server)->q.layout->f;
          const auto live = [](const sv::QcServer& s) {
            int n = 0;
            for (int e = 1; e < s.sv.num_edicts; e++)
              n += s.sv.edicts[static_cast<size_t>(e)].free ? 0 : 1;
            return n;
          };
          const auto kills = [](const sv::QcServer& s) {
            const pg::Def* d = pg::find_global(*s.q.vm.progs, "killed_monsters");
            return d ? to_fixed(pg::as_float(s.q.vm.globals[d->offset]), 0) : std::string("?");
          };
          ends = to_fixed(apart, 1) + " units apart; health " +
                 to_fixed(pg::as_float(*pg::entity_field(sv::qc_of(c.server)->q.vm, 1, lf.health)),
                          0) +
                 ", " +
                 to_fixed(pg::as_float(*pg::entity_field(sv::qc_of(b.server)->q.vm, 1, lf.health)),
                          0) +
                 "; entities live " + std::to_string(live(*sv::qc_of(c.server))) + ", " +
                 std::to_string(live(*sv::qc_of(b.server))) + "; monsters killed " +
                 kills(*sv::qc_of(c.server)) + ", " + kills(*sv::qc_of(b.server));
        }
        t.rows.push_back({"after " + to_fixed(ran * sv::kCampaignStep, 1) +
                              " s on (original, classic): the players",
                          ends});
        lab.metric("pack.classic.apart", apart, "units");
        t.rows.push_back({"the classic save's game against the original",
                          (parted < 0 ? "the same digest every frame of " + std::to_string(ran)
                                      : "parted at frame " + std::to_string(parted)) +
                              "; faults " +
                              std::to_string(b.server ? sv::qc_of(b.server)->q.faults : -1)});
        lab.metric("pack.classic.parted", parted, "frame");
        lab.metric("pack.classic.faults",
                   b.server ? static_cast<double>(sv::qc_of(b.server)->q.faults) : -1, "count");
      }
    }
    // The exit: the player stood in the map's first changelevel trigger; the program's messages
    // read as the window reads them (the intermission, the counts), then the attack button held
    // after `kExitWait` until the next map starts.
    if (c.server && lab.arg_num("exit") != 0) {
      const sv::QcServer& s = *sv::qc_of(c.server);
      int trigger = 0;
      for (int e = 1; e < s.sv.num_edicts && trigger == 0; e++) {
        const pg::Vm& vm = s.q.vm;
        const char* cn = pg::vm_string(
            vm, static_cast<int32_t>(*pg::entity_field(vm, e, s.q.layout->f.classname)));
        if (!s.sv.edicts[static_cast<size_t>(e)].free && cn != nullptr &&
            std::string_view(cn) == "trigger_changelevel")
          trigger = e;
      }
      t.rows.push_back({"the exit (a changelevel trigger)",
                        trigger == 0 ? "none on this map" : "entity " + std::to_string(trigger)});
      if (trigger != 0) {
        const sh::Edict& tr = c.server->sv.edicts[static_cast<size_t>(trigger)];
        const sh::Vec3f centre = (tr.absmin + tr.absmax) * 0.5f;
        sh::set_origin(c.server->sv, 1, centre);
        cl::CampaignView view;
        const sv::CampaignStats st = sv::campaign_stats(*sv::qc_of(c.server));
        cl::join_stats(view, st.total_secrets, st.total_monsters, st.found_secrets,
                       st.killed_monsters);
        const double entered = c.server->sv.time;
        const size_t started = c.history.size();
        double pressed_at = -1;
        sh::Packet still;
        for (sh::MoveCmd& cmd : still.cmds) cmd.msec = 14;
        for (int i = 0; i < static_cast<int>(20 / sv::kCampaignStep); i++) {
          const bool press = view.end == cl::LevelEnd::intermission &&
                             c.server->sv.time - view.ended_at > kExitWait;
          if (press && pressed_at < 0) pressed_at = c.server->sv.time;
          for (sh::MoveCmd& cmd : still.cmds) cmd.buttons = press && (i & 1) ? 1 : 0;
          still.sequence = static_cast<uint32_t>(frames + i + 1);
          if (!sv::campaign_frame(c, &still, 1, error) || c.history.size() != started) break;
          sv::MessageSink& out = c.server->out;
          cl::read_campaign(view, out.all, c.server->sv.time);
          cl::read_campaign(view, out.one[0], c.server->sv.time);
          out.all.clear();
          out.one[0].clear();
        }
        int mins = 0, secs = 0;
        cl::completed_time(view, entered, mins, secs);
        t.rows.push_back({"the level's end the client read",
                          view.end == cl::LevelEnd::intermission
                              ? "the intermission at " + to_fixed(view.ended_at, 2) + " s"
                              : "none"});
        t.rows.push_back({"its counts (kills, secrets)",
                          to_fixed(view.monsters, 0) + "/" + to_fixed(view.total_monsters, 0) +
                              ", " + to_fixed(view.secrets, 0) + "/" +
                              to_fixed(view.total_secrets, 0)});
        t.rows.push_back({"unread messages", view.unknown.empty() ? "(none)" : view.unknown});
        t.rows.push_back({"the attack pressed, then",
                          pressed_at < 0 ? "never"
                                         : "at " + to_fixed(pressed_at, 2) + " s: " +
                                               (c.history.size() != started ? c.history.back()
                                                                            : "no level change")});
        lab.metric("pack.exit.intermission", view.end == cl::LevelEnd::intermission ? 1 : 0,
                   "bool");
        lab.metric("pack.exit.changed", c.history.size() != started ? 1 : 0, "bool");
      }
    }
    // A console line after it (`changelevel e1m2`): the change, then one frame on the next map.
    if (c.server && !lab.arg("then").empty()) {
      sv::server_command(*sv::qc_of(c.server), lab.arg("then"));
      if (!sv::campaign_frame(c, nullptr, 0, error))
        t.rows.push_back({"after `" + lab.arg("then") + "`", "failed: " + error});
    }
  }
  if (c.server) {
    const sv::QcServer& s = *sv::qc_of(c.server);
    const sv::CampaignStats st = sv::campaign_stats(s);
    int live = 0;
    for (int e = 1; e < s.sv.num_edicts; e++)
      if (!s.sv.edicts[static_cast<size_t>(e)].free) live++;
    t.rows.push_back({"registered (the packs carry the full game)", l.pop_lmp ? "1" : "0"});
    t.rows.push_back({"skill", s.cvars.find("skill")->value});
    t.rows.push_back({"entities live", std::to_string(live)});
    t.rows.push_back({"inhibited by skill", std::to_string(s.inhibited)});
    t.rows.push_back({"monsters (killed / total)",
                      to_fixed(st.killed_monsters, 0) + " / " + to_fixed(st.total_monsters, 0)});
    t.rows.push_back({"secrets (found / total)",
                      to_fixed(st.found_secrets, 0) + " / " + to_fixed(st.total_secrets, 0)});
    t.rows.push_back({"models precached", std::to_string(s.models.size() - 1)});
    t.rows.push_back({"sounds precached", std::to_string(s.sounds.size() - 1)});
    t.rows.push_back({"faults", std::to_string(s.q.faults)});
    t.rows.push_back({"last fault", s.q.last_fault.empty() ? "(none)" : s.q.last_fault});
    t.rows.push_back({"server time", to_fixed(s.sv.time, 3)});
    const pg::LayoutFields& f = s.q.layout->f;
    auto field = [&](int ofs) { return pg::as_float(*pg::entity_field(s.q.vm, 1, ofs)); };
    t.rows.push_back({"the player: health, armour, items", to_fixed(field(f.health), 0) + ", " +
                                                               to_fixed(field(f.armorvalue), 0) +
                                                               ", " + to_fixed(field(f.items), 0)});
    t.rows.push_back(
        {"the player's spawn parms 1..4", to_fixed(s.clients[0].spawn_parms[0], 0) + " " +
                                              to_fixed(s.clients[0].spawn_parms[1], 0) + " " +
                                              to_fixed(s.clients[0].spawn_parms[2], 0) + " " +
                                              to_fixed(s.clients[0].spawn_parms[3], 0)});
    std::string history;
    for (const std::string& h : c.history) history += (history.empty() ? "" : ", ") + h;
    t.rows.push_back({"maps started", history});
    lab.metric("pack.monsters", st.total_monsters, "count");
    lab.metric("pack.faults", static_cast<double>(s.q.faults), "count");
  }
  lab.table(t, gl::Det::measured);
}

void run(gl::Lab& lab) {
  Loaded l;
  if (!load_program(lab, l)) return;
  const Inputs in = {{"game", lab.arg("game").empty() ? "(stub)" : "the player's own"},
                     {"rise", lab.arg("rise")}};
  program_tables(lab, l);
  if (l.progs.layout == nullptr) {
    lab.fail("se-campaign: the program names no form (crc " + std::to_string(l.progs.crc) + ")",
             "next: pass a single-player progs");
    return;
  }
  sv::QcServerOptions o;
  o.loop.max_edicts = 1024;
  std::string error;
  std::unique_ptr<sv::QcServer> s = sv::make_qc_server(l.progs, o, error);
  if (!s) {
    lab.fail("se-campaign: the server refused the program: " + error,
             "next: read the error; skill: quakec");
    return;
  }
  // The VM and its builtin table are made with a map: the arena under a bare world, so the
  // program's own worldspawn runs (its precaches and light styles) on our server.
  sv::MapSpec map;
  map.models = sv::arena_models();
  map.entities = "{\n\"classname\" \"worldspawn\"\n}\n";
  const bool loaded = sv::load_map(*s, map, error);
  if (!loaded) {
    lab.fail("se-campaign: the world did not spawn: " + error,
             "next: read the error; the console below says what the program printed");
  }
  gl::LabTable world{"the program's worldspawn on the arena", {"what", "value"}, {}};
  world.rows = {{"spawned", loaded ? "yes" : "no"},
                {"models precached", std::to_string(s->models.size() - 1)},
                {"sounds precached", std::to_string(s->sounds.size() - 1)},
                {"faults", std::to_string(s->q.faults)},
                {"last fault", s->q.last_fault.empty() ? "(none)" : s->q.last_fault}};
  lab.table(world);
  lab.metric("world.faults", static_cast<double>(s->q.faults), "count");
  builtin_table(lab, *s);
  if (!lab.arg("game").empty()) {
    gl::LabTable packs{"the packs", {"what", "value"}, {}};
    packs.rows = {{"a later pack beside the first", l.pak1 ? "yes" : "no"},
                  {"gfx/pop.lmp (the full game: episodes 2 to 4)", l.pop_lmp ? "yes" : "no"}};
    lab.table(packs, gl::Det::measured);
  }
  draw_shift(lab, in);
  autoaim(lab, in);
  campaign_flow(lab);
  if (!lab.arg("game").empty()) pack_campaign(lab, l);
  if (lab.arg_num("free") > 0) la::free_campaign(lab, lab.arg_num("free"));
}

const gl::LabSpec kSpec{
    "se-campaign",
    gl::LabKind::scenario,
    "game:shooters_edge",
    "kits/quakec' layout tables (the single-player form, crc 5927) and games/shooters_edge/"
    "server's mod server running a single-player program: the mirror, the builtins of that form",
    "quakec",
    "Does a single-player program load through its own layout table, and does the server give it "
    "the builtins its form expects (prints without a level, autoaim, no multicast)?",
    {
        {"game", "",
         "the player's classic game: a release zip, a pack or a folder (empty: the stub)"},
        {"rise", "60", "how far above the shooter the autoaim's target stands, units"},
        {"progs", "",
         "with --game: a program of our own to run on the pack's maps (campaign); empty: the "
         "pack's own progs.dat"},
        {"mod", "",
         "with --game: a mission pack's folder (hipnotic, rogue) beside the game's, its packs "
         "laid over the game's: its own program and maps"},
        {"map", "start", "with --game: the map the campaign starts on"},
        {"skill", "1", "with --game: the skill the campaign is played at"},
        {"coop", "0", "with --game: the `coop` setting the campaign starts with"},
        {"deathmatch", "0",
         "with --game: the `deathmatch` setting the map starts with (a deathmatch look at what "
         "the program spawns only there)"},
        {"teamplay", "0", "with --game: the `teamplay` setting the map starts with"},
        {"seconds", "5", "with --game: how long the map runs after the player joins, s"},
        {"then", "", "with --game: a console line run after that (`changelevel e1m2`)"},
        {"forward", "0", "with --game: the forward axis the player holds every frame, units/s"},
        {"yaw", "0", "with --game: the player's view yaw, degrees"},
        {"fire", "0", "with --game, 1: the attack held every other frame while the player walks"},
        {"save", "0",
         "with --game, s: after the walk the game saved, loaded into a second campaign, and "
         "both walked on this long with the same commands (their digests compared each frame)"},
        {"movers", "0",
         "with --game, s: first every door and plat of the map set off in turn and run this long, "
         "the sounds each plays (and a key door's without its key) tabled and folded by kind"},
        {"free", "0",
         "s: our campaign on the free episode: three fixture maps "
         "(a hall, five monsters to an exit, a key door and the rune) played by a scripted player "
         "this long"},
        {"things", "0",
         "with --game, s: every thing the map's entity text placed, watched while the map runs "
         "this long and then while each name it targets is used in turn (this long each): what "
         "each class did (moved, turned, shown, hidden, animated, removed, made, sounded, hurt), "
         "by the class name the map gave it"},
        {"hurt", "",
         "with --things: the map's class names (a comma list) whose every thing is then shot "
         "from beside it, and what it did when hurt watched (a boss's copies at its markers)"},
        {"beside", "",
         "with --things: the map's class names (a comma list) looked at again from beside their "
         "first things even when they acted (a field shown only to a player who sees it)"},
        {"pickups", "0",
         "with --game, s: every item and weapon of the map touched by the player in turn, then "
         "the map run this long: whether each is still shown (in single player and co-op a taken "
         "item never is)"},
        {"exit", "0",
         "with --game, 1: then the player stood in the map's exit, the level's end read as the "
         "window reads it and the attack held until the next map"},
    },
    "--free=40",
    run,
};
GE_LAB(kSpec);

}  // namespace
