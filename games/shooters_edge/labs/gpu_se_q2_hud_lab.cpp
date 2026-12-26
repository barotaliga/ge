// LAB `se-q2-hud`: QUAKE II'S STATUS BAR. Quake II's rules write their own bar program,
// each player's stats and the pictures and item names they point at (q2/server/q2_bar.hpp); the
// window runs the program (q2/hud/q2_layout.hpp) and draws it in the game's own pictures
// (q2/client/q2_bar.hpp). Moments are staged on the player: a fresh start (health, the
// blaster selected), armed (a shotgun just picked up, its shells, combat armour), hurt (low health
// flashing, the blow's background behind the numbers), the quad running (its timer, the help icon
// flashing), a deathmatch (the frags in the corner, power armour's cells), a centre print, the
// scoreboard, the help computer and the inventory (q2/server/q2_screens.hpp) over the bar.
//
// Without `--game` the moments are staged on a hall built here and each is pictured as a plan of
// what the program draws (a box per picture, its name, the text), with the stats as deterministic
// metrics, so CI needs no game data. With `--game=<folder>` (the folder holding Quake II's base
// folder) they are staged on `--map` played on the window's listen server and each is drawn over
// the player's view as the window draws it, in the game's pictures: PRIVATE pictures only.
//
// With `--install=<folder> --original=<folder>` (labs/original_hud.sh runs it so) none of that is
// drawn: our server runs the lines each of the original's moments was staged with, and the bar it
// sends is held to the original's picture.
//
// ge:summary Lab: Quake II's status bar: stats, program and pictures over the player's view
// `--letters=<install>` writes the bar's words in Quake's letters there, as classic
// remix's `cr_menu q1` does (client/remix_pictures.hpp).
//
// ge:keywords cr_menu original compare-original hold_to_original
// ge:keywords lab se-q2-hud q2 status-bar stats layout pickup timer flash deathmatch
// ge:keywords power-shield q2-hud screenshot scoreboard help-computer inventory
// ge:skill ui labs
// ge:test tests/shooters_edge_q2_bar_test.cpp
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "brush/read.hpp"
#include "brush/write.hpp"
#include "console/console.hpp"
#include "gpu/device.hpp"
#include "gpu/target.hpp"
#include "lab/lab.hpp"
#include "lab/labs/liquid_scene.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/client/cvar_layers.hpp"
#include "shooters_edge/client/files.hpp"
#include "shooters_edge/client/game_adapter.hpp"
#include "shooters_edge/client/listen.hpp"
#include "shooters_edge/client/present.hpp"
#include "shooters_edge/client/remix_pictures.hpp"
#include "shooters_edge/client/world_draw.hpp"
#include "shooters_edge/client/world_fx.hpp"
#include "shooters_edge/labs/hud_original.hpp"
#include "shooters_edge/net/module_listen.hpp"
#include "shooters_edge/profiles/game_profile.hpp"
#include "shooters_edge/q1/net/qw_game.hpp"
#include "shooters_edge/q2/client/q2_bar.hpp"
#include "shooters_edge/q2/client/q2_game_screen.hpp"
#include "shooters_edge/q2/client/q2_worn_bar.hpp"
#include "shooters_edge/q2/defs/q2_move.hpp"
#include "shooters_edge/q2/hud/q2_layout.hpp"
#include "shooters_edge/q2/server/q2_bar.hpp"
#include "shooters_edge/q2/server/q2_combat.hpp"
#include "shooters_edge/q2/server/q2_items.hpp"
#include "shooters_edge/q2/server/q2_server.hpp"
#include "ui/draw.hpp"
#include "ui/raster.hpp"

namespace {

namespace br = ge::brush;
namespace cl = shooters_edge::client;
namespace gl = ge::lab;
namespace hud = shooters_edge::hud;
namespace ls = ge::lab::liquid_scene;
namespace pf = shooters_edge::profiles;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;

struct Moment {
  const char* id;
  const char* title;
  const char* look_for;
  const char* centre = "";  // a centre print shown over it
};
constexpr Moment kMoments[] = {
    {"start", "A fresh start",
     "the health (100) and its cross bottom left of centre, the blaster's icon at the right end"},
    {"armed", "A shotgun picked up",
     "the shells' count and icon, the combat armour's 50 and icon, and above them the shotgun's "
     "icon with its name"},
    {"hurt", "Hurt",
     "the health low in the coloured digits, the blow's background behind health and armour"},
    {"quad", "The quad running",
     "the quad's seconds left and its icon at the right of the upper row, the help icon in the "
     "middle"},
    {"deathmatch", "A deathmatch",
     "the frags in the top right corner, the power shield's icon and the cells in the armour's "
     "place"},
    {"centre", "A centre message",
     "the message's two lines centred a third of the way down in the game's own letters, the "
     "crosshair in the middle",
     "The door is locked.\nFind the key to open it."},
    {"scores", "The scoreboard",
     "two blocks over the view: the leader's face, name, score, ping and minutes, and the "
     "player's own under it behind the dog tag"},
    {"help", "The help computer",
     "the help computer's screen in the middle: the skill, the level's name, both messages in the "
     "green alternate letters, and the kills, goals and secrets"},
    {"inventory", "The inventory",
     "the inventory box in the middle: a row per item held (hotkey, count, name), the selected "
     "shotgun in white with the cursor, the rest in the green alternate letters"},
};

// The keys the inventory names: the stock game's weapon keys.
const std::map<std::string, std::string> kBinds = {
    {"2", "use Shotgun"}, {"7", "use Railgun"}, {"q", "use Quad Damage"}};

// The moment `m` staged on slot 0's player, then the stats written (deathmatch's program too).
void stage(sv::RulesRunner& r, sv::Q2Server& s, int m) {
  sv::Q2Player& p = s.players[0];
  const auto give = [&](const char* classname) {
    const int row = sv::sq_item(classname);
    if (row >= 0) p.body.counts[row] = 1;
  };
  const auto weapon = [&](sv::SqWeapon w) {
    p.hand.weapon = static_cast<int>(w);
    p.hand.frame = 0;
  };
  switch (m) {
    case 1:
      give("weapon_shotgun");
      weapon(sv::SqWeapon::shotgun);
      p.body.ammo[static_cast<int>(sv::SqAmmo::shells)] = 25;
      p.body.armour = sv::SqArmour::combat;
      p.body.armour_count = 50;
      p.picked = sv::sq_item_number(sv::sq_item("weapon_shotgun"));
      p.picked_at = s.level_time;
      p.body.selected = p.picked;
      break;
    case 2:
      p.health = 18;
      p.body.armour = sv::SqArmour::jacket;
      p.body.armour_count = 7;
      p.hit_frame = s.frame_number;
      p.hit_bits = 3;
      break;
    case 3:
      p.quad_until = s.level_time + 23.5;
      p.body.selected = 23;
      p.help_unread = 1;
      s.frame_number |= 8;  // the help icon's on half
      break;
    case 4:
      r.console("deathmatch 1");
      sv::bar_start(s);
      p.frags = 12;
      p.power_on = true;
      p.body.ammo[static_cast<int>(sv::SqAmmo::cells)] = 80;
      give("item_power_shield");
      break;
    case 6:
      r.console("deathmatch 1");
      sv::bar_start(s);
      r.connect(1, "Ben", false, false);
      p.frags = 3;
      s.players[1].frags = 7;
      r.client_command(0, "score");
      break;
    case 7:
      s.help[0] = "Find the data cd\nin the hangar.";
      s.help[1] = "Destroy the comm\nsatellite.";
      r.client_command(0, "help");
      break;
    case 8:
      give("weapon_shotgun");
      give("weapon_railgun");
      give("item_quad");
      p.body.ammo[static_cast<int>(sv::SqAmmo::shells)] = 25;
      p.body.ammo[static_cast<int>(sv::SqAmmo::slugs)] = 10;
      p.body.selected = sv::sq_item_number(sv::sq_item("weapon_shotgun"));
      r.client_command(0, "inven");
      break;
    default:
      break;
  }
  sv::bar_rows(s);
}

br::Entity entity(std::vector<std::pair<std::string, std::string>> pairs) {
  br::Entity e;
  e.pairs = std::move(pairs);
  return e;
}

// A floored hall and the player's start (the moments without game data).
std::shared_ptr<const br::Map> hall(std::string& error) {
  br::BrushWorld w;
  w.models.resize(1);
  const float lo[3] = {-512, -256, -16}, hi[3] = {512, 256, 0};
  w.models[0].push_back(br::box_brush(lo, hi, sh::kSqSolid, "world/floor"));
  w.entities.push_back(
      entity({{"classname", "info_player_start"}, {"origin", "0 0 24"}, {"angle", "0"}}));
  std::vector<uint8_t> bytes;
  auto map = std::make_shared<br::Map>();
  if (!br::write_brush_world(w, &bytes, &error) || !br::read_bsp(bytes, map.get(), &error))
    return nullptr;
  return map;
}

// The program's drawing as a plan: a box a picture (24 px, a digit 16 x 24), its name, the text.
gl::Picture plan(const std::vector<hud::LayoutOp>& ops, int w, int h) {
  gl::Picture p = gl::create_picture(w, h, {24, 26, 32});
  for (const hud::LayoutOp& op : ops) {
    if (op.kind == hud::LayoutOp::Kind::text) {
      gl::draw_text(p, op.x, op.y, op.text,
                    op.alt ? gl::Rgba{240, 170, 60} : gl::Rgba{230, 230, 230});
      continue;
    }
    if (op.kind == hud::LayoutOp::Kind::fill) {
      gl::fill_rect(p, op.x, op.y, op.w, op.h, gl::Rgba{op.rgba[0], op.rgba[1], op.rgba[2]});
      continue;
    }
    const bool digit = op.name.rfind("num_", 0) == 0 || op.name.rfind("anum_", 0) == 0;
    const int bw = digit ? 16 : 24;
    const gl::Rgba c = op.name == "field_3"             ? gl::Rgba{120, 40, 40}
                       : op.name.rfind("anum_", 0) == 0 ? gl::Rgba{200, 120, 40}
                       : digit                          ? gl::Rgba{90, 150, 90}
                                                        : gl::Rgba{70, 100, 160};
    gl::fill_rect(p, op.x + 1, op.y + 1, bw - 2, 22, c);
    const std::string label =
        digit ? op.name.substr(op.name.find('_') + 1, 1) : op.name.substr(0, 4);
    gl::draw_text(p, op.x + 3, op.y + 8, label, {255, 255, 255});
  }
  return p;
}

void report(gl::Lab& lab, const sv::Q2Server& s, const Moment& m) {
  const int16_t* st = s.world.clients[0].numbers.stats;
  for (int k : {1, 3, 5, 10, 12, 14, 15})
    lab.metric(std::string(m.id) + ".stat-" + std::to_string(k), st[k], "count");
  for (int k : {0, 2, 4, 6, 7, 9, 11}) {
    const int v = st[k];
    const std::string name =
        v > 0 && size_t(v) < s.world.images.size() ? s.world.images[size_t(v)] : "-";
    lab.note(std::string(m.id) + ": stat " + std::to_string(k) + " = " + name);
  }
}

const ge::progs::Progs& baseline() {
  static const ge::progs::Progs progs = [] {
    ge::progs::Progs p;
    std::string why;
    cl::baseline_progs(p, why);
    return p;
  }();
  return progs;
}

// QUAKE II'S BAR HELD TO THE ORIGINAL'S: our server runs the console lines each moment was staged
// with, as long before the picture as the original's did, and the bar it sends is drawn as the
// window draws it over the original's own view.
void hold_to_original(gl::Lab& lab) {
  constexpr double kStagedAgo = 1.5;  // s: from the lines to the picture (original_hud.sh)
  const pf::GameProfile& game = *pf::find_game("q2");
  const ge::classic::content::Profile& content = pf::content_of(game);
  // The keys of the game's own config that name what the moments hold.
  static const std::map<std::string, std::string> kKeys = {
      {"1", "use Blaster"}, {"2", "use Shotgun"}, {"9", "use Railgun"}};
  std::string error;
  cl::SearchPath files;
  if (!cl::open_game_dir(lab.arg("install"), std::string(content.base_dir), files, error, content))
    return lab.fail(error, "Pass --install=<the folder holding " + std::string(content.base_dir) +
                               "/pak0.pak>. Skill: shooter.");
  ge::hud::CrosshairSettings crosshair;
  ge::console::Console con;
  ge::hud::add_crosshair_cvars(con.cvars(), crosshair);
  cl::GameCvarValues cvars;
  cvars.screens = cl::make_game_screens({.files = &files,
                                         .shared_2d = &cvars.screen_2d,
                                         .rules_view = &cvars.rules_view,
                                         .console = &con});
  cl::add_game_cvars(con, cvars, game, {.files = &files, .crosshair = &crosshair});
  con.execute("crosshair 1; " + lab.arg("hudcvars"));  // the agent tool's own: a cross
  ge::classic::labs::HudHeld held(lab, "Quake II");
  for (const ge::classic::labs::HudMoment& m :
       ge::classic::labs::hud_moments(lab, lab.arg("original"))) {
    cl::ListenOptions opt = shooters_edge::net::game_listen_options("q2");
    opt.console = {"deathmatch 0", "sv_cheats 1"};
    cl::Listen l;
    std::unique_ptr<cl::LoadedMap> map = cl::load_named_map(files, m.text("map"), error);
    if (!map || !cl::listen_start(l, baseline(), std::move(map), opt, error))
      return lab.fail(error, "Check the packs hold the moment's map. Skill: shooter.");
    sv::Q2Server& s = *sv::q2_of(*l.rules);
    const auto until = [&](double level_time) {
      for (int i = 0; i < 4000 && s.level_time < level_time; i++) cl::listen_frame(l, {});
    };
    until(m.number("time") - kStagedAgo);
    for (const std::string& line : m.lines) {
      const std::string word = "weapon ";  // the agent tool's --weapon: given, with rounds, used
      if (line.rfind(word, 0) == 0) {
        l.rules->client_command(0, "give " + line.substr(word.size()));
        l.rules->client_command(0, "give ammo");
        l.rules->client_command(0, "use " + line.substr(word.size()));
      } else {
        l.rules->client_command(0, line);
      }
    }
    until(m.number("time"));
    cl::Q2Bar bar;
    bar.files = &files;
    bar.binds = &kKeys;
    bar.now = 0.4;  // the cursor's off half, as pictured
    bar.screen = &cl::q2_screen_of(cvars.screens)->screen;
    bar.shared_2d = &cvars.screen_2d;
    const int w = m.bare.width, h = m.bare.height;
    cl::run_q2_bar(bar, s.world, 0, s.frame_number, w, h);
    cl::add_q2_screen(bar, 0, "", w, h);
    ge::ui::DrawList dl;
    dl.begin(w, h);
    cl::draw_q2_crosshair(dl, bar, crosshair, w, h);
    cl::draw_q2_bar(dl, bar, cl::q2_bar_scale(bar, w, h));
    ge::ui::Image canvas;
    canvas.width = w, canvas.height = h, canvas.rgba = m.bare.rgba;
    ge::ui::render(dl, canvas);
    gl::Picture ours{w, h, std::move(canvas.rgba)};
    const float* rules = s.world.clients[0].numbers.blend;
    const double tint[4] = {rules[0], rules[1], rules[2], rules[3]};
    ge::classic::labs::tint_drawn(m, tint, ours);
    held.hold(m, ours);
    cl::listen_stop(l);
  }
  held.finish();
}

void run(gl::Lab& lab) {
  if (!lab.arg("original").empty()) return hold_to_original(lab);
  const auto size = lab.arg_nums("size");
  const int w = size.size() > 0 ? static_cast<int>(size[0]) : 640;
  const int h = size.size() > 1 ? static_cast<int>(size[1]) : 480;
  std::string error;
  if (lab.arg("game").empty()) {
    const auto map = hall(error);
    if (!map) {
      lab.fail(error, "The hall should write and read. Skill: brush.");
      return;
    }
    for (int m = 0; m < int(std::size(kMoments)); m++) {
      sv::RulesRunner r = sv::q2_runner(sv::make_q2_server({}));
      r.console("deathmatch 0");
      sv::MapSpec spec;
      spec.name = "hall";
      spec.brushes = map;
      if (!r.start(spec, error)) {
        lab.fail(error, "The hall should start. Skill: shooter.");
        return;
      }
      r.connect(0, "Ana", false, false);
      sh::Packet pk;
      pk.client = 0;
      for (int i = 0; i < 16; i++) {
        pk.sequence = uint32_t(i + 1);
        sh::MoveCmd c;
        c.msec = 13;
        pk.cmds[0] = pk.cmds[1] = pk.cmds[2] = c;
        r.frame(&pk, 1);
      }
      sv::Q2Server& s = *sv::q2_of(r);
      stage(r, s, m);
      report(lab, s, kMoments[m]);
      cl::Q2Bar bar;
      bar.binds = &kBinds;
      bar.now = 0.15;  // the cursor's on half
      cl::run_q2_bar(bar, s.world, 0, s.frame_number, w, h);
      cl::add_q2_screen(bar, 1, kMoments[m].centre, w, h);  // a centre print (no crosshair:
                                                            // no packs)
      lab.metric(std::string(kMoments[m].id) + ".drawn", double(bar.ops.size()), "count");
      lab.shot({std::string(kMoments[m].id) + "-plan",
                std::string(kMoments[m].title) + " (plan)",
                "What Quake II's own bar program draws for this moment, as boxes named by "
                "picture (digits by their figure; coloured digits orange, the blow's background "
                "red) on a " +
                    std::to_string(w) + " x " + std::to_string(h) + " screen.",
                kMoments[m].look_for,
                {{"moment", kMoments[m].id}}},
               plan(bar.ops, w, h));
    }
    return;
  }
  const pf::GameProfile& game = *pf::find_game("q2");
  const cl::GameAdapter& adapter = cl::adapter_of(game);
  const ge::classic::content::Profile& content = pf::content_of(game);
  cl::SearchPath files;
  if (!cl::open_game_dir(lab.arg("game"), std::string(content.base_dir), files, error, content)) {
    lab.fail(error, "Pass --game=<the folder holding " + std::string(content.base_dir) +
                        "/pak0.pak>. Skill: shooter.");
    return;
  }
  auto device = ge::gpu::create_device({.label = "se-q2-hud", .validation = 1});
  if (!device && ls::gpu_required())
    lab.fail("no GPU device, and GE_GPU_REQUIRE=1",
             "Install Mesa's Vulkan drivers (apt install mesa-vulkan-drivers). Skill: gpu.");
  if (!device) {
    lab.note("No GPU adapter on this machine: no pictures.");
    return;
  }
  const ge::progs::Progs& progs = baseline();
  const std::string map_name = lab.arg("map");
  cl::ClassicPictures letters;  // `--letters`: Quake's glyph sheet, as cr_charset q1 sets
  if (const std::string& other = lab.arg("letters"); !other.empty()) {
    const ge::classic::content::Profile& first = pf::content_of(pf::q1_game());
    cl::SearchPath of;
    if (!cl::open_game_dir(other, std::string(first.base_dir), of, error, first)) {
      lab.fail(error, "Pass --letters=<the folder holding Quake's base folder>. Skill: shooter.");
      return;
    }
    letters = cl::load_classic_pictures(of, false);
    letters.letters_swapped = !letters.menu.glyphs.empty();
  }
  // The crosshair as the player sets it (--hudcvars) with Quake II loaded: the engine's settings,
  // then Quake II's layer over them (client/cvar_layers.hpp), so `crosshair N` is its picture N.
  ge::hud::CrosshairSettings crosshair;
  ge::console::Console crosshair_con;
  ge::hud::add_crosshair_cvars(crosshair_con.cvars(), crosshair);
  cl::GameCvarValues game_cvars;
  game_cvars.screens = cl::make_game_screens({.files = &files,
                                              .shared_2d = &game_cvars.screen_2d,
                                              .rules_view = &game_cvars.rules_view,
                                              .console = &crosshair_con});
  cl::add_game_cvars(crosshair_con, game_cvars, game, {.files = &files, .crosshair = &crosshair});
  // Its view and 2D settings (--hudcvars: scr_scale, scr_lag_draw...), Quake II's own screen's.
  const cl::Q2Screen& screen = cl::q2_screen_of(game_cvars.screens)->screen;
  crosshair_con.execute(lab.arg("hudcvars"));
  // A joined server's last packets for the lag graph: round trips rising and falling about 60 ms,
  // one lost in every twelve; with --trouble, its moves unanswered past the `net` picture's 128.
  ge::hud::NetHistory lag;
  for (int i = 0; i < 60; i++) {
    if (i % 12 == 7) ge::hud::net_lost(lag, 1);
    ge::hud::net_arrived(lag, 40 + 30 * ((i * 7) % 11) / 10.0);
  }
  for (int m = 0; m < int(std::size(kMoments)); m++) {
    cl::ListenOptions opt = shooters_edge::net::game_listen_options("q2");
    opt.console = {"deathmatch 0"};
    cl::Listen l;
    std::unique_ptr<cl::LoadedMap> map = cl::load_named_map(files, map_name, error);
    if (!map || !cl::listen_start(l, progs, std::move(map), opt, error)) {
      lab.fail(error, "Check --map names a map in the game's packs. Skill: shooter.");
      return;
    }
    constexpr double kTic = 0.013;
    double t = 0;
    for (int i = 0; i < 120; i++, t += kTic) cl::listen_frame(l, {});
    sv::Q2Server& s = *sv::q2_of(*l.rules);
    stage(*l.rules, s, m);
    report(lab, s, kMoments[m]);
    shooters_edge::look::Picture look;
    look.classic = true;
    const cl::ModelLoad load{l.server->models, {}, {}};
    cl::WorldDrawPtr frame =
        cl::create_world_draw(*device, files, *l.map, uint32_t(w), uint32_t(h),
                              wgpu::TextureFormat::RGBA8Unorm, look, {}, error, load, adapter);
    if (!frame) {
      lab.fail(error, "Read the gpu: lines above. Skill: render.");
      return;
    }
    ge::gpu::Target out =
        ge::gpu::create_target(*device, "se-q2-hud.final", uint32_t(w), uint32_t(h));
    cl::ViewState shown;
    cl::FxState fx_state;
    cl::FxFrame fx;
    cl::frame_view(l, shown, 1, t, kTic);
    cl::step_fx(l, shown, fx_state, t + 1.0, 0, fx);
    const ge::render::FrameView v = cl::frame_view(l, shown, 0, t, 0);
    cl::draw_world(*device, *frame, v, fx, nullptr, 0, {}, out.view);
    const ge::gpu::Image img = ge::gpu::read_now(*device, out);
    ge::ui::Image canvas;
    canvas.width = int(img.width);
    canvas.height = int(img.height);
    canvas.rgba = img.rgba;
    cl::Q2Bar bar;
    cl::bar_pictures(bar, letters);
    bar.files = &files;
    bar.binds = &kBinds;
    bar.now = 0.15;  // the cursor's on half
    bar.screen = &screen;
    bar.shared_2d = &game_cvars.screen_2d;
    bar.lag = &lag;
    bar.unanswered = lab.arg("trouble") == "1" ? 200 : 0;
    cl::run_q2_bar(bar, s.world, 0, s.frame_number, w, h);
    cl::add_q2_screen(bar, 0, kMoments[m].centre, w, h);  // a centre print
    ge::ui::DrawList dl;
    dl.begin(w, h);
    cl::draw_q2_crosshair(dl, bar, crosshair, w, h);  // as --hudcvars sets it, under the bar
    const bool drew = cl::draw_q2_bar(dl, bar, cl::q2_bar_scale(bar, w, h));
    ge::ui::render(dl, canvas);
    lab.metric(std::string(kMoments[m].id) + ".drawn", double(bar.ops.size()), "count",
               gl::Det::measured);
    if (!drew)
      lab.fail(std::string(kMoments[m].id) + ": the bar drew nothing",
               "Check the packs hold pics/num_0.pcx. Skill: ui.");
    lab.shot({kMoments[m].id,
              kMoments[m].title,
              std::string("Quake II's own status bar, crosshair and centre print over the "
                          "player's view on ") +
                  map_name + ", drawn as the window draws them in the game's own pictures.",
              kMoments[m].look_for,
              {{"map", map_name}, {"moment", kMoments[m].id}}},
             gl::Picture{canvas.width, canvas.height, canvas.rgba}, gl::Det::measured);
    cl::listen_stop(l);
  }
  ls::checked(lab, static_cast<int>(device->errors.load()),
              static_cast<int>(device->pipelines_after_load));
}

const gl::LabSpec kSpec{
    "se-q2-hud",
    gl::LabKind::picture,
    "game:shooters_edge",
    "Quake II's status bar: q2/server/q2_bar.cpp's stats and program, q2/hud/q2_layout.cpp's "
    "language and q2/client/q2_bar.cpp's drawing",
    "ui",
    "Does Quake II's own status bar show health, ammo, armour, pickups, timers and frags in the "
    "game's own pictures, where its program puts them?",
    {{"size", "640,480", "the screen's width and height, px"},
     {"game", "", "the folder holding Quake II's base folder (empty: a hall, plans only)"},
     {"map", "base1", "the map to stand in (with --game)"},
     {"letters", "",
      "with --game: the folder holding Quake's base folder, its letters "
      "writing the bar's words (cr_charset q1)"},
     {"hudcvars", "",
      "the crosshair's cvars (crosshair, crosshair_color, crosshair_size, crosshair_alpha) and "
      "the screen's (scr_scale, scr_draw2d, scr_alpha, scr_lag_draw...)"},
     {"trouble", "0", "with --game, 1: the server's answers stopped (the `net` picture)"},
     {"install", "", "with --original: the folder holding Quake II's base folder"},
     {"original", "",
      "a folder of the original's status bars (labs/original_hud.sh): ours held to them, and "
      "nothing else drawn"}},
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
