// The se-q3-hud lab: Quake III Arena's HUD worked out as a list (games/q3/hud/q3_hud.hpp), fed as
// the client feeds it (games/q3/hud/q3_hud_feed.hpp) and drawn on the 2D layer (q3_hud_draw.hpp),
// one picture a staged moment: the plain bar, a bar with everything on it, the passing moments (a
// pickup, a blow, low ammunition, a message), a flag game, a warm-up and a watcher's screen.
//
// With `--pack` the pictures and letters are the player's own, the figures their models turned
// (games/q3/client/q3_hud_figures.hpp), and `--backdrop-<scene>` lays a
// scene over a picture (a frame of the game itself with its HUD off, to hold ours beside the
// game's own); `--cache` names classic-enhance's cache of those packs, read in their pictures'
// place as the window reads it under scr_upscale (q3_hud_draw.hpp's `cache`). With neither, every
// picture's place is drawn as an outlined box, so the layout reads with nothing loaded: that is
// what the smoke run digests. When the packs hold a recording, it is also played through the game's
// own screen (games/q3/client/q3_game_screen.hpp) as the window plays it, and three moments of it
// are drawn. The scoreboard (games/q3/hud/q3_scoreboard.hpp) is staged twice: a free for all after
// a death, and a flag game of eleven, then the watcher's board of a tournament; the lagometer
// (games/q3/hud/q3_lagometer.hpp) once, over a troubled connection. With the packs, the connecting
// screen (games/q3/client/q3_connect.hpp) twice: a challenge asked, and a pack coming down.
//
// `--remix=<install> --remix-game=<id>` with `--pack`: every staged moment with that game's things
// worn (classic remix's `cr_items`): its names and icons in the weapon bar, beside the rounds and
// on the pickup's line, as the game's screen puts them (games/q3/client/q3_worn_names.hpp).
//
// `--install=<folder> --original=<folder>` (labs/original_hud.sh runs it so) draws none of that:
// the HUD of each of the original's moments, held to its picture.
//
// ge:summary The se-q3-hud lab: Quake III Arena's HUD staged moment by moment, drawn with the packs
// ge:keywords lab se-q3-hud q3 hud status-bar weapon-bar powerups scores warm-up spectator pk3
// ge:keywords backdrop outlined-places q3_hud_layout draw_q3_hud q3_hud_fill recording game-screen
// ge:keywords original compare-original hold_to_original
// ge:keywords enhanced-cache connecting-screen cr_items remix worn-icons
// ge:skill labs ui
// ge:test tests/shooters_edge_q3_hud_test.cpp
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <map>
#include <span>
#include <string>
#include <vector>

#include "assets/image.hpp"
#include "bsp/read.hpp"
#include "hud/net_graph.hpp"
#include "lab/lab.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/materials.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/hud/screen_2d.hpp"
#include "shooters_edge/client/listen/listen_record.hpp"
#include "shooters_edge/client/remix/remix.hpp"
#include "shooters_edge/games/q3/client/q3_connect.hpp"
#include "shooters_edge/games/q3/client/q3_game_screen.hpp"
#include "shooters_edge/games/q3/client/q3_hud_draw.hpp"
#include "shooters_edge/games/q3/client/q3_hud_figures.hpp"
#include "shooters_edge/games/q3/client/q3_worn_names.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/defs/q3_items.hpp"
#include "shooters_edge/games/q3/hud/q3_hud_feed.hpp"
#include "shooters_edge/games/q3/hud/q3_lagometer.hpp"
#include "shooters_edge/games/q3/hud/q3_scoreboard.hpp"
#include "shooters_edge/games/q3/server/q3_worn_arms.hpp"
#include "shooters_edge/labs/hud_original.hpp"
#include "shooters_edge/profiles/game_profile.hpp"
#include "ui/raster.hpp"

namespace {

namespace cl = ge::classic;
namespace gl = ge::lab;
namespace hud = shooters_edge::hud;
namespace client = shooters_edge::client;
namespace ui = ge::ui;

bool read_whole(const std::string& path, std::vector<uint8_t>& out) {
  std::FILE* f = std::fopen(path.c_str(), "rb");
  if (f == nullptr) return false;
  uint8_t chunk[65536];
  for (size_t n; (n = std::fread(chunk, 1, sizeof chunk, f)) > 0;)
    out.insert(out.end(), chunk, chunk + n);
  std::fclose(f);
  return true;
}

// One staged moment: a player's state, what the client remembers, and the match round it.
struct Scene {
  const char* id;
  const char* title;
  const char* caption;
  const char* look_for;
  hud::Q3HudMemory memory;  // what `in` reads its message from: kept beside it
  hud::Q3HudInput in;
};

cl::Q3PlayerState player(int health, int armour, int weapon, int rounds, int bits) {
  cl::Q3PlayerState ps{};
  ps.stats[cl::kQ3StatHealth] = health;
  ps.stats[cl::kQ3StatArmor] = armour;
  ps.stats[cl::kQ3StatWeapons] = bits;
  ps.weapon = weapon;
  for (int w = cl::kQ3Machinegun; w < cl::kQ3WeaponCount; ++w) ps.ammo[w] = rounds;
  ps.ammo[cl::kQ3Gauntlet] = -1;
  return ps;
}

std::vector<hud::Q3HudFace> faces() {
  return {{"Sarge", "models/players/sarge/head.md3", "models/players/sarge/icon_default", true},
          {"^1V^7isor", "models/players/visor/head.md3", "models/players/visor/icon_default", true},
          {"Major", "models/players/major/head.md3", "models/players/major/icon_default", false}};
}

constexpr int kThree =
    (1 << cl::kQ3Gauntlet) | (1 << cl::kQ3Machinegun) | (1 << cl::kQ3RocketLauncher);
constexpr int kMany = kThree | (1 << cl::kQ3Shotgun) | (1 << cl::kQ3LightningGun) |
                      (1 << cl::kQ3Railgun) | (1 << cl::kQ3PlasmaGun);

std::vector<Scene> scenes(bool flat) {
  std::vector<Scene> out;
  out.reserve(8);  // a scene's snapshot points into its own memory: none may move
  const auto stage = [&](const char* id, const char* title, const char* caption,
                         const char* look_for, const cl::Q3PlayerState& ps,
                         const hud::Q3HudMemory& m, int time) -> hud::Q3HudInput& {
    Scene& s = out.emplace_back(Scene{id, title, caption, look_for, m, {}});
    hud::q3_hud_names(s.in);
    hud::q3_hud_fill(s.memory, ps, time, s.in);
    s.in.faces = faces();
    s.in.on.icons_3d = !flat;
    s.in.on.timer = true;
    s.in.head_yaw = 180, s.in.head_pitch = 0;
    return s.in;
  };
  {
    // Two and a half seconds into a free for all to 20, nobody on the board yet.
    hud::Q3HudMemory m;
    const auto ps = player(124, 0, cl::kQ3RocketLauncher, 999, kThree);
    hud::q3_hud_see(m, ps, 2606);
    hud::Q3HudInput& in = stage(
        "bar", "THE PLAIN BAR",
        "A player just in: ammunition, health and their own head along the bottom, the "
        "clock at the upper right, the leader's score and the limit at the lower right.",
        "amber 999, white 124, the clock 0:02, a framed blue 0 with 20 left of it", ps, m, 2606);
    in.leader = 0, in.frag_limit = 20;
  }
  {
    hud::Q3HudMemory m;
    auto ps = player(125, 200, cl::kQ3RocketLauncher, 999, kThree);
    hud::q3_hud_see(m, ps, 1000);
    ps.powerups[cl::kQ3PowerQuad] = 1356 + 28400;
    ps.stats[cl::kQ3StatHoldable] = cl::q3_find_item(cl::kQ3ItemHoldable, cl::kQ3HoldMedkit);
    hud::q3_hud_aim(m, 1, 1356);  // the eye on another player
    hud::Q3HudInput& in =
        stage("full", "A FULL BAR",
              "Armour worn, a power running, an item held for use, the weapon bar up after a "
              "change of weapon, and another player under the crosshair.",
              "amber 200 with the armour's picture, a red 28 beside the power's icon above the "
              "scores, the held item at the right edge, the chosen weapon framed and named, the "
              "other player's name at half strength above the crosshair",
              ps, m, 1356);
    in.select_since = 1000, in.selected = cl::kQ3RocketLauncher;
    in.leader = 0, in.frag_limit = 20;
  }
  {
    hud::Q3HudMemory m;
    auto ps = player(18, 35, cl::kQ3Machinegun, 100, kMany);
    ps.persistant[cl::kQ3PersScore] = 7;
    hud::q3_hud_see(m, ps, 60000);
    for (int w = cl::kQ3Machinegun; w < cl::kQ3WeaponCount; ++w) ps.ammo[w] = 0;
    ps.ammo[cl::kQ3Machinegun] = 9;
    ps.powerups[cl::kQ3PowerHaste] = 61300 + 2400;
    ps.powerups[cl::kQ3PowerRegeneration] = 61300 + 17000;
    ps.persistant[cl::kQ3PersAttacker] = 1;
    ps.damage_event = 1, ps.damage_count = 30, ps.damage_yaw = 96;
    ps.events[0] = cl::kQ3EvItemPickup;
    ps.event_parms[0] = cl::q3_find_item("item_health_mega");
    ps.event_sequence = 1;
    ps.persistant[cl::kQ3PersExcellent] = 2;  // a second quick frag: its reward
    hud::q3_hud_see(m, ps, 61200);
    hud::q3_hud_centre(m, "You fragged ^1V^7isor\n2nd place with 7", 60500);
    hud::Q3HudInput& in =
        stage("moments", "THE PASSING MOMENTS",
              "A blow a tenth of a second ago, a pickup, ammunition running low, a reward, a "
              "message in the middle and two powers, one in its last seconds.",
              "the blow's blood washed red over the view, a red or amber 18 beside a swollen head, "
              "the attacker's head and name at the upper right, the pickup's icon and name at the "
              "lower left, LOW AMMO WARNING, two medals, the "
              "message's two lines, the nearer power dimmed, the weapon bar crossing out the "
              "empty guns",
              ps, m, 61300);
    in.select_since = 61000, in.selected = cl::kQ3Machinegun;
    in.leader = 12, in.runner_up = 9, in.frag_limit = 20;
    in.on.fps = 125;
  }
  {
    hud::Q3HudMemory m;
    auto ps = player(100, 50, cl::kQ3Railgun, 14, kMany);
    ps.persistant[cl::kQ3PersTeam] = cl::kQ3TeamBlue;
    ps.powerups[cl::kQ3PowerRedFlag] = 0x7fffffff;
    hud::q3_hud_see(m, ps, 300000);
    hud::Q3HudInput& in =
        stage("flags", "A FLAG GAME",
              "On the blue team carrying the red flag, a vote under way, the snapshot told "
              "(cg_drawSnapshot).",
              "the bar on blue, the flag beside the head, both teams' scores with their flags' "
              "states over them and the capture limit, the vote's line at the left, the "
              "snapshot's time, number and commands at the upper right",
              ps, m, 300000);
    in.game_type = 4;
    in.leader = 3, in.runner_up = 5, in.capture_limit = 8;
    in.red_flag = 1, in.blue_flag = 0;
    in.on.snapshot = true;
    in.snapshot_time = 300000, in.snapshot_message = 4211, in.server_commands = 57;
    in.vote_since = 291000, in.vote_text = "map q3ctf2", in.vote_yes = 3, in.vote_no = 1;
  }
  {
    hud::Q3HudMemory m;
    const auto ps = player(100, 0, cl::kQ3Machinegun, 100, kThree);
    hud::q3_hud_see(m, ps, 8000);
    hud::Q3HudInput& in =
        stage("warm-up", "A WARM-UP", "A tournament about to start, two seconds to go.",
              "the two players' names across the top and the count under them "
              "in letters bigger than a second earlier",
              ps, m, 8000);
    in.game_type = 1;
    in.warm_up = 9500;
  }
  {
    hud::Q3HudMemory m;
    auto ps = player(100, 0, 0, 0, 0);
    ps.persistant[cl::kQ3PersTeam] = cl::kQ3TeamSpectator;
    hud::q3_hud_see(m, ps, 90000);
    hud::Q3HudInput& in =
        stage("watching", "WATCHING", "A watcher of a team game: no bar, the corners still kept.",
              "SPECTATOR and how to join at the bottom, both teams' scores", ps, m, 90000);
    in.game_type = 3;
    in.leader = 31, in.runner_up = 28, in.frag_limit = 50;
  }
  return out;
}

// The scene's picture: its backdrop (or a plain dark field), the list drawn, and an outline
// where a picture or a line has no art to draw.
// The screen drawn when no backdrop sizes it (`--size`).
int g_screen_w = 640, g_screen_h = 480;

gl::Picture draw(const std::vector<hud::Q3HudOp>& ops, client::Q3HudArt& art,
                 const ge::assets::Image* backdrop, int& missing,
                 ge::shooter::Vec3f to_sun = client::kQ3NoSun) {
  const int w = backdrop != nullptr ? backdrop->width : g_screen_w;
  const int h = backdrop != nullptr ? backdrop->height : g_screen_h;
  ui::Image target = ui::make_image(w, h, ui::Color{0.09F, 0.1F, 0.12F, 1});
  if (backdrop != nullptr) target.rgba = backdrop->rgba;
  ui::DrawList dl;
  dl.begin(w, h);
  static client::Q3HudFigures figures;  // the models read once for every picture of the run
  figures.to_sun = to_sun;
  client::draw_q3_hud(dl, art, ops, w, h, &figures);
  const float sx = static_cast<float>(w) / hud::kQ3FieldWidth;
  const float sy = static_cast<float>(h) / hud::kQ3FieldHeight;
  missing = 0;
  for (const hud::Q3HudOp& op : ops) {
    using Kind = hud::Q3HudOp::Kind;
    float wide = op.w;
    if (op.kind == Kind::fill) continue;
    if (op.kind == Kind::text) {
      if (client::q3_hud_picture(art, "gfx/2d/bigchars") != nullptr) continue;
      wide = op.w * static_cast<float>(hud::q3_hud_text_length(op.text));
    } else if (client::q3_hud_picture(art, op.kind == Kind::figure ? op.fallback : op.name) !=
               nullptr) {
      continue;
    }
    missing++;
    ui::Box b;
    b.rect = {op.x * sx, op.y * sy, wide * sx, op.h * sy};
    b.fill = ui::solid({op.tint.r, op.tint.g, op.tint.b, 0.12F * op.tint.a});
    b.border = 1;
    b.border_color = {op.tint.r, op.tint.g, op.tint.b, 0.3F + 0.6F * op.tint.a};
    b.feather = 0;
    dl.box(b);
  }
  ui::render(dl, target);
  gl::Picture pic;
  pic.width = target.width, pic.height = target.height, pic.rgba = std::move(target.rgba);
  return pic;
}

// THE SCOREBOARD (games/q3/hud/q3_scoreboard.hpp) staged: a free for all of five after a death, and
// a flag game of eleven with short lines and the teams' bands.
void boards(gl::Lab& lab, client::Q3HudArt& art, bool have_pack,
            const std::vector<std::pair<std::string, std::string>>& inputs) {
  static constexpr const char* kWho[] = {"sarge",  "visor", "major", "keel",  "doom", "grunt",
                                         "anarki", "bones", "crash", "razor", "xaero"};
  const auto row = [](int client, int score, int team) {
    hud::Q3BoardRow r;
    const std::string who = kWho[client % 11];
    r.client = client, r.score = score, r.ping = client == 0 ? 48 : 0, r.minutes = 7, r.team = team;
    r.name = who;
    r.name[0] = static_cast<char>(r.name[0] - 'a' + 'A');
    r.head_model = "models/players/" + who + "/head.md3";
    r.head_icon = "models/players/" + who + "/icon_default";
    r.bot_skill = client == 0 ? 0 : 1 + client % 5;
    return r;
  };
  gl::LabTable table{"What each board draws", {"board", "lines", "pictures and figures"}, {}};
  const auto show = [&](const char* id, const char* title, const char* caption,
                        const char* look_for, const hud::Q3BoardInput& in) {
    std::vector<hud::Q3HudOp> ops;
    hud::q3_scoreboard_layout(in, ops);
    int missing = 0, lines = 0;
    for (const hud::Q3HudOp& op : ops) lines += op.kind == hud::Q3HudOp::Kind::text ? 1 : 0;
    lab.shot({id, title, caption, look_for, inputs}, draw(ops, art, nullptr, missing),
             have_pack ? gl::Det::measured : gl::Det::deterministic);
    table.rows.push_back({id, std::to_string(lines), std::to_string(ops.size() - lines)});
    lab.metric(std::string(id) + ".drawn", static_cast<double>(ops.size()), "count");
  };
  hud::Q3HudInput names;
  hud::q3_hud_names(names);
  {
    hud::Q3BoardInput in;
    in.key = true;
    in.client = 0, in.rank = 1, in.own_score = 12;
    in.fragged_by = "Visor";
    in.rows = {row(1, 15, 0), row(0, 12, 0), row(2, 9, 0), row(3, 4, 0), row(4, 0, 3)};
    in.rows[2].handicap = 70, in.rows[2].bot_skill = 0;
    show("board", "THE SCOREBOARD, A FREE FOR ALL",
         "Held up after a death: who did it, the place and score, then a tall line a player "
         "with a bot's skill or a handicap left of the head; a watcher last.",
         "a red bar under the second line (second place), SPECT on the last line", in);
  }
  {
    hud::Q3BoardInput in;
    in.key = true;
    in.game_type = 4;
    in.red = 2, in.blue = 3;
    in.client = 0, in.own_team = 2;
    in.flag_model = names.flag_model, in.flag_icon = names.flag_icon;
    for (int c = 0; c < 11; ++c) in.rows.push_back(row(c, 30 - 2 * c, c == 10 ? 3 : 2 - c % 2));
    in.rows[3].flag = 2;  // red's Keel carries blue's flag
    show("board-teams", "THE SCOREBOARD, CAPTURE THE FLAG",
         "Eleven players: short lines, the leading team first, each team under a band of its "
         "colour, the watcher under both.",
         "Blue leads 3 to 2; a blue band over five lines, a red one under it, a flag by Keel", in);
  }
  {
    // The watcher who chose the scores in a tournament: the board in place of the view.
    hud::Q3BoardInput in;
    in.game_type = 1;
    in.rows = {row(3, 7, 0), row(1, 4, 0), row(0, 0, 3)};
    std::vector<hud::Q3HudOp> ops;
    hud::q3_watcher_board_layout(in, "Tourney Night", 754'000, ops);
    int missing = 0;
    lab.shot({"board-watcher", "THE WATCHER'S BOARD, A TOURNAMENT",
              "A watcher who chose the scores: black, the server's message, the clock, then "
              "each player of the match with the score at the right, in giant letters.",
              "Tourney Night, 12:34, Visor 4 above Keel 7 (by slot); no watcher listed", inputs},
             draw(ops, art, nullptr, missing),
             have_pack ? gl::Det::measured : gl::Det::deterministic);
    table.rows.push_back({"board-watcher", std::to_string(ops.size() - 1), "0"});
  }
  lab.table(std::move(table), gl::Det::deterministic);

  // THE LAGOMETER (games/q3/hud/q3_lagometer.hpp) over a troubled connection: frames drifting ahead
  // of the snapshots and back, a ping that climbs, a run held back for the rate and three lost.
  ge::gen3::LagMemory lag;
  for (int i = 0; i < 48; ++i) {
    ge::gen3::lag_frame(lag, i < 20 ? -40 + i * 2 : i < 34 ? (i - 20) * 22 : -30);
    if (i >= 30 && i < 33)
      ge::gen3::lag_snapshot(lag, ge::gen3::kLagLost);
    else
      ge::gen3::lag_snapshot(lag, 60 + i * 9, i >= 12 && i < 18);
  }
  ge::gen3::LagShown lag_in;
  lag_in.interrupted = true;
  lag_in.time = 512;  // the plug in its hidden half, so the graph under it shows
  std::vector<hud::Q3HudOp> ops;
  hud::q3_lagometer_layout(lag, lag_in, ops);
  int missing = 0;
  lab.shot({"lagometer", "THE LAGOMETER",
            "The graph at the lower right of a joined game: each frame above (blue blended "
            "between snapshots, yellow guessed ahead), each snapshot below (green its ping, "
            "yellow held back for the rate, red lost), and the notice of a connection gone quiet.",
            "blue then a yellow ramp on top; green bars growing with a yellow run and a red "
            "block below; Connection Interrupted across the middle",
            inputs},
           draw(ops, art, nullptr, missing),
           have_pack ? gl::Det::measured : gl::Det::deterministic);
  lab.metric("lagometer.drawn", static_cast<double>(ops.size()), "count");
}

// THE SAME RECORDING AS A GAME JOINED AND BEING RECORDED: the window's frame-time graph
// (`timegraph 1`) along the bottom and the game's `RECORDING <name>: <n>k` line at
// the top, drawn by the game's screen itself as the window draws it.
void joined_and_recorded(gl::Lab& lab, std::span<const uint8_t> bytes, client::Q3HudArt& art,
                         int until,
                         const std::vector<std::pair<std::string, std::string>>& inputs) {
  client::Demo demo;
  std::string error;
  if (!client::open_demo({bytes.begin(), bytes.end()}, demo, error)) return;
  client::Screen2D shared;
  shared.time_graph = true;
  client::JoinedRecord record;
  record.path = [] { return std::string("demos/demo0007.dm_68"); };
  int64_t written = 0;
  record.bytes = [&written] { return written; };
  shared.joined_record = &record;
  const auto screen = client::make_q3_screen({.shared_2d = &shared});
  auto& q3 = static_cast<client::Q3GameScreen&>(*screen);
  q3.art.files = art.files, q3.art.materials = art.materials, q3.art.cache = art.cache;
  ge::hud::NetHistory joined{};
  ui::DrawList dl;
  for (int frame = 1; client::next_frame(demo, error) == client::DemoRead::frame; ++frame) {
    // Frames of 11 to 17 ms, a hitch of 40 every 50th; a snapshot each, 40 to 70 ms late.
    const int hitches = frame / 50;
    const double t = frame * 0.0145 + (frame % 5) * 0.0015 + hitches * 0.025;
    ge::hud::net_arrived(joined, 40.0 + (frame * 7 % 31));
    written = static_cast<int64_t>(frame) * 160;
    dl.begin(640, 480);
    if (!screen->draw_recorded(dl, demo.state, &joined, 0, t, 640, 480, "")) return;
    if (frame < until) continue;
    ui::Image target = ui::make_image(640, 480, ui::Color{0.09F, 0.1F, 0.12F, 1});
    ui::render(dl, target);
    gl::Picture pic;
    pic.width = target.width, pic.height = target.height, pic.rgba = std::move(target.rgba);
    lab.shot(
        {"recording-joined", "A GAME JOINED, RECORDED, WITH TIMEGRAPH 1",
         "The recording's frame shown as a game joined: the lagometer at the lower right, "
         "the frame-time graph along the bottom (timegraph), and the game's line naming the "
         "recording being written and its size at the top.",
         "RECORDING demo0007: <n>k centred at the top, a column a frame along the bottom", inputs},
        pic, gl::Det::measured);
    lab.metric("recording.graph_columns", static_cast<double>(q3.graph.graph->count), "count");
    return;
  }
}

// THE CONNECTING SCREEN (games/q3/client/q3_connect.hpp) at two moments of a join: the challenge
// asked three times, and a pack coming down the connection with its time left and rate.
void connecting(gl::Lab& lab, client::Q3HudArt& art,
                const std::vector<std::pair<std::string, std::string>>& inputs) {
  client::JoinShown asking;
  asking.server = "arena.example.net:27960";
  asking.asked = 3;
  client::JoinShown fetching = asking;
  fetching.step = client::JoinShown::Step::level;
  fetching.map = "q3dm6";
  fetching.file = "maps-extra.pk3";
  fetching.got = 1258291, fetching.size = 4194304, fetching.for_s = 6.2;
  const struct {
    const char* id;
    const char* title;
    const char* caption;
    const char* look_for;
    const client::JoinShown* shown;
  } moments[] = {
      {"connect-challenge", "CONNECTING: THE CHALLENGE ASKED",
       "A server joined before it answered: the menus' backdrop, the server's name and the step "
       "with the requests sent so far.",
       "Connecting to arena.example.net:27960 at the top third, Awaiting challenge...3 under it",
       &asking},
      {"connect-download", "CONNECTING: A PACK COMING DOWN",
       "The server named its level and a pack it needs is coming: the level at the top, the "
       "file with its share, the time left, the bytes come and the rate.",
       "Loading q3dm6 large at the top; Downloading, Estimated time left and Transfer rate at "
       "the left with their values past them",
       &fetching},
  };
  client::Q3Loading loading;
  for (const auto& m : moments) {
    ui::DrawList dl;
    dl.begin(640, 480);
    if (!client::draw_q3_connect(dl, loading, art, *m.shown, 640, 480)) return;
    ui::Image target = ui::make_image(640, 480, ui::Color{0, 0, 0, 1});
    ui::render(dl, target);
    gl::Picture pic;
    pic.width = target.width, pic.height = target.height, pic.rgba = std::move(target.rgba);
    lab.shot({m.id, m.title, m.caption, m.look_for, inputs}, pic, gl::Det::measured);
  }
}

// THE PACKS' OWN RECORDING through the game's own screen (games/q3/client/q3_game_screen.hpp), as
// the window plays it: read frame by frame, each frame shown to the screen, and the HUD the screen
// laid out drawn at three moments of the match.
void recording(gl::Lab& lab, const cl::content::SearchPath& files, client::Q3HudArt& art,
               const std::vector<std::pair<std::string, std::string>>& inputs) {
  std::string name;
  for (const char* ext : {".dm_68", ".dm_67", ".dm_66"}) {
    const auto names = cl::content::files_in(files, "demos/", ext);
    if (name.empty() && !names.empty()) name = names.front();
  }
  if (name.empty()) return;  // these packs hold none
  if (name.find('/') == std::string::npos) name = "demos/" + name;
  std::vector<uint8_t> held;
  const std::span<const uint8_t> bytes = cl::content::find_file(files, name, held);
  client::Demo demo;
  std::string error;
  if (bytes.empty() || !client::open_demo({bytes.begin(), bytes.end()}, demo, error)) {
    lab.note("se-q3-hud: the recording " + name + " does not open: " + error);
    return;
  }
  // Once through for its length, then again with the screen watching.
  int frames = 0;
  {
    client::Demo count;
    if (client::open_demo({bytes.begin(), bytes.end()}, count, error))
      while (client::next_frame(count, error) == client::DemoRead::frame) ++frames;
  }
  const auto screen = client::make_q3_screen({});  // no files of its own: the lab draws its list
  auto& q3 = static_cast<client::Q3GameScreen&>(*screen);
  q3.on.timer = true;
  gl::LabTable table{"The packs' recording through the game's own screen",
                     {"frame", "match clock s", "health", "weapon", "drawn", "places with no art"},
                     {}};
  ui::DrawList scratch;
  int frame = 0, shot = 0;
  const int at[3] = {frames / 4, frames / 2, frames * 3 / 4};
  while (shot < 3 && client::next_frame(demo, error) == client::DemoRead::frame) {
    ++frame;
    scratch.begin(640, 480);
    if (!screen->draw_recorded(scratch, demo.state, nullptr, 0, demo.state.time, 640, 480,
                               demo.state.centre))
      return;
    if (frame != at[shot]) continue;
    const client::Q3DemoView* view = client::q3_demo_view(demo.state);
    int missing = 0;
    const gl::Picture pic = draw(q3.ops, art, nullptr, missing);
    const std::string id = "recording-" + std::to_string(shot + 1);
    lab.shot({id, "THE PACKS' RECORDING, FRAME " + std::to_string(frame),
              name + " on " + demo.state.map +
                  ", read by the shared demo reader and laid out by "
                  "the game's own screen as the window does it.",
              "the bar's numbers, the clock and the scores of that moment of the match", inputs},
             pic, gl::Det::measured);
    if (shot == 2 && view != nullptr && !view->scores.empty()) {
      // The scores key held on the last moment: the board from the scores the recording holds.
      q3.key_down = true;
      scratch.begin(640, 480);
      screen->draw_recorded(scratch, demo.state, nullptr, 0, demo.state.time, 640, 480, "");
      q3.key_down = false;
      int none = 0;
      lab.shot({"recording-board", "THE PACKS' RECORDING, THE SCORES KEY HELD",
                "The same frame with the scores key down: the last scores the server sent the "
                "recording's player.",
                "the players of the match, best first, the recording player's line lit", inputs},
               draw(q3.ops, art, nullptr, none), gl::Det::measured);
    }
    table.rows.push_back(
        {std::to_string(frame),
         std::to_string(view != nullptr ? (view->server_time - view->level_start) / 1000 : 0),
         std::to_string(demo.state.stats[client::kStatHealth]),
         std::to_string(view != nullptr ? view->player.weapon : 0), std::to_string(q3.ops.size()),
         std::to_string(missing)});
    ++shot;
  }
  lab.table(std::move(table), gl::Det::measured);
  joined_and_recorded(lab, bytes, art, frames / 2, inputs);
}

// QUAKE III ARENA'S HUD HELD TO THE ORIGINAL'S: each moment's player state built from the
// original's state file, fed as the client feeds it and drawn over the original's own view. What
// the file does not hold (a power, the thing held, whose team) is the moment's by its name.
void hold_to_original(gl::Lab& lab) {
  // The shipped game centres its messages round row 144. The original's checkout compiles the
  // game's code again, and that compiler works 480 * 0.30 out as 143: a row too high in its
  // pictures.
  constexpr int kCentreY = 143;
  constexpr int kStagedAgo = 750;  // ms: from the console lines to the picture (original_hud.sh)
  const auto& content =
      shooters_edge::profiles::content_of(*shooters_edge::profiles::find_game("q3"));
  cl::content::SearchPath files;
  std::string error;
  if (!client::open_game_dir(lab.arg("install"), std::string(content.base_dir), files, error,
                             content))
    return lab.fail(error, "next: pass --install=<the folder holding baseq3>");
  const cl::content::MaterialSet materials = cl::content::open_materials(files);
  client::Q3HudArt art;
  art.files = &files;
  art.materials = &materials.book;
  // The figures wear the sun of the moment's map.
  std::map<std::string, ge::shooter::Vec3f, std::less<>> suns;
  const auto sun_of = [&](const std::string& name) {
    const auto [it, fresh] = suns.try_emplace(name, client::kQ3NoSun);
    ge::bsp::Map map;
    std::vector<uint8_t> unpacked;
    std::string why;
    if (fresh) {
      if (ge::bsp::read_bsp(cl::content::find_file(files, "maps/" + name + ".bsp", unpacked), &map,
                            &why))
        it->second = client::q3_figure_sun(materials.book, map.textures);
      else
        lab.fail("se-q3-hud: the map " + name + " does not read: " + why,
                 "next: run original_hud.sh --game=q3 on an install that holds the map");
    }
    return it->second;
  };
  cl::labs::HudHeld held(lab, "Quake III Arena");
  for (const cl::labs::HudMoment& m : cl::labs::hud_moments(lab, lab.arg("original"))) {
    const int now = static_cast<int>(std::lround(m.number("time") * 1000)), then = now - kStagedAgo;
    cl::Q3PlayerState ps{};
    ps.stats[cl::kQ3StatHealth] = 125, ps.stats[cl::kQ3StatWeapons] = 6;
    ps.weapon = cl::kQ3Machinegun;
    hud::Q3HudMemory memory;
    hud::q3_hud_see(memory, ps, then - 50);
    ps.stats[cl::kQ3StatHealth] = static_cast<int>(m.number("health"));
    ps.stats[cl::kQ3StatArmor] = static_cast<int>(m.number("armor"));
    ps.stats[cl::kQ3StatWeapons] = static_cast<int>(m.number("weapons_owned"));
    ps.weapon = static_cast<int>(m.number("weapon_num"));
    for (int w = cl::kQ3Gauntlet; w < cl::kQ3WeaponCount; ++w)
      ps.ammo[w] = static_cast<int>(m.number("ammo.by_weapon." + std::to_string(w - 1)));
    const bool flags = m.name == "flags", watching = m.name == "watching";
    if (m.name == "quad") ps.powerups[cl::kQ3PowerQuad] = then + 30000;
    if (m.name == "holdable")
      ps.stats[cl::kQ3StatHoldable] = cl::q3_find_item(cl::kQ3ItemHoldable, cl::kQ3HoldMedkit);
    if (flags) ps.persistant[cl::kQ3PersTeam] = cl::kQ3TeamBlue;
    if (watching) ps.persistant[cl::kQ3PersTeam] = cl::kQ3TeamSpectator;
    hud::q3_hud_see(memory, ps, then);
    if (flags)
      hud::q3_hud_centre(memory, "UnnamedPlayer^7 joined the blue team.\n", then, kCentreY);
    if (watching)
      hud::q3_hud_centre(memory, "UnnamedPlayer^7 joined the spectators.\n", then, kCentreY);
    hud::q3_hud_see(memory, ps, now);
    hud::Q3HudInput in;
    hud::q3_hud_names(in);
    hud::q3_hud_fill(memory, ps, now, in);
    in.faces = faces();
    in.game_type = static_cast<int>(m.number("gametype"));
    in.leader = 0, in.frag_limit = 20;
    if (flags) in.faces[0].head_icon = "models/players/sarge/icon_blue";  // the team's skin
    if (flags) in.runner_up = 0, in.capture_limit = 8, in.red_flag = 0, in.blue_flag = 0;
    if (!watching) in.select_since = then, in.selected = ps.weapon;  // the weapon bar is up
    std::vector<hud::Q3HudOp> ops;
    hud::q3_hud_layout(in, ops);
    art.seconds = 0.001 * now;
    ge::assets::Image behind;
    behind.width = m.bare.width, behind.height = m.bare.height, behind.rgba = m.bare.rgba;
    int missing = 0;
    held.hold(m, draw(ops, art, &behind, missing, sun_of(m.text("map"))),
              "The head looks about at random in the game, so it never matches.");
  }
  held.finish();
}

void run(gl::Lab& lab) {
  if (!lab.arg("original").empty()) return hold_to_original(lab);
  cl::content::SearchPath files;
  cl::content::MaterialSet materials;
  client::Q3HudArt art;
  art.keep_shape = lab.arg("widehud") != "0";
  if (std::sscanf(lab.arg("size").c_str(), "%dx%d", &g_screen_w, &g_screen_h) != 2 ||
      g_screen_w < 64 || g_screen_h < 48)
    return lab.fail("se-q3-hud: --size=" + lab.arg("size") +
                        " is not a screen of at least 64x48; next: pass it as WIDTHxHEIGHT, "
                        "as --size=1280x720",
                    "name the screen as WIDTHxHEIGHT");
  bool have_pack = false;
  for (std::string rest = lab.arg("pack"); !rest.empty();) {
    const size_t comma = rest.find(',');
    const std::string path = rest.substr(0, comma);
    rest = comma == std::string::npos ? std::string() : rest.substr(comma + 1);
    std::vector<uint8_t> bytes;
    std::string error;
    if (!read_whole(path, bytes) ||
        !cl::content::add_archive(files, path, std::move(bytes), error)) {
      lab.fail("se-q3-hud: the pack " + path + " does not read" +
                   (error.empty() ? std::string() : ": " + error),
               "next: pass --pack=<the game's pak0.pk3>");
      return;
    }
    have_pack = true;
  }
  const shooters_edge::server::Q3Wear* wear = nullptr;
  client::RemixFiles remix;
  if (const std::string& other = lab.arg("remix"); have_pack && !other.empty()) {
    const std::filesystem::path pack(lab.arg("pack").substr(0, lab.arg("pack").find(',')));
    const std::filesystem::path folder = pack.parent_path();
    client::RemixState state;
    state.on = true;
    state.other = lab.arg("remix-game");
    state.other_basedir = other;
    std::string error;
    if (!client::open_remix(remix, state, "q3", folder.parent_path().string(),
                            folder.filename().string(), error))
      return lab.fail("se-q3-hud: the remix does not open: " + error,
                      "next: pass --remix=<the install's folder> --remix-game=<its profile id>");
    files = std::move(remix.files);
    wear = shooters_edge::server::q3_wear(state.other);
  }
  if (have_pack) {
    materials = cl::content::open_materials(files);
    art.files = &files;
    art.materials = &materials.book;
    art.cache = lab.arg("cache");
  }
  const std::vector<std::pair<std::string, std::string>> inputs = {
      {"pack", have_pack ? "the player's" : "none"},
      {"icons", lab.arg("icons")},
      {"cache", art.cache.empty() ? "none" : "enhanced"}};
  gl::LabTable table{"What each moment draws",
                     {"moment", "pictures", "lines", "fills", "figures", "places with no art"},
                     {}};
  client::Q3WornNames worn;
  for (Scene& s : scenes(lab.arg("icons") == "flat")) {
    client::q3_worn_names(wear, s.memory.pickup_item, art, worn, s.in);
    std::vector<hud::Q3HudOp> ops;
    hud::q3_hud_layout(s.in, ops);
    ge::assets::Image behind;
    const ge::assets::Image* backdrop = nullptr;
    if (const std::string path = lab.arg(std::string("backdrop-") + s.id); !path.empty()) {
      std::vector<uint8_t> bytes;
      std::optional<ge::assets::Image> read;
      if (read_whole(path, bytes)) read = ge::assets::decode_png(bytes);
      if (!read.has_value()) {
        lab.fail("se-q3-hud: the backdrop " + path + " is not a PNG this reads",
                 "next: pass an 8-bit PNG that is not interlaced");
        return;
      }
      behind = std::move(read.value());
      backdrop = &behind;
    }
    int count[4] = {}, missing = 0;
    for (const hud::Q3HudOp& op : ops) count[static_cast<int>(op.kind)]++;
    const gl::Picture pic = draw(ops, art, backdrop, missing);
    // A pack's pictures are the player's: their pixels are shown, never hashed.
    lab.shot({s.id, s.title, s.caption, s.look_for, inputs}, pic,
             have_pack || backdrop != nullptr ? gl::Det::measured : gl::Det::deterministic);
    table.rows.push_back({s.id, std::to_string(count[0]), std::to_string(count[1]),
                          std::to_string(count[2]), std::to_string(count[3]),
                          std::to_string(missing)});
    lab.metric(std::string(s.id) + ".drawn", static_cast<double>(ops.size()), "count");
  }
  lab.table(std::move(table), have_pack ? gl::Det::measured : gl::Det::deterministic);
  boards(lab, art, have_pack, inputs);
  if (have_pack) connecting(lab, art, inputs);
  if (have_pack) recording(lab, files, art, inputs);
}

const gl::LabSpec kSpec{
    "se-q3-hud",
    gl::LabKind::picture,
    "game:shooters_edge",
    "Quake III Arena's HUD (games/q3/hud/q3_hud.hpp): the bar, the corners, the weapon bar, "
    "messages",
    "ui",
    "Is every part of Quake III Arena's HUD where the game puts it, in its colours, at each of "
    "the moments a match passes through?",
    {{"pack", "", "the game's packs to draw with (comma-separated paths to .pk3 files)"},
     {"cache", "", "classic-enhance's cache of the packs, read in their pictures' place"},
     {"remix", "", "with --pack: another game's install, whose things are worn (cr_items)"},
     {"remix-game", "rtcw", "with --remix: that game's profile id"},
     {"icons", "turned", "turned: figures where the game turns a model; flat: its flat icons"},
     {"size", "640x480",
      "the screen drawn, WIDTHxHEIGHT, where no backdrop sizes it (1280x720: wide)"},
     {"widehud", "1", "cg_widehud: 1 the HUD keeps its shape on a wide screen; 0 stretched"},
     {"backdrop-bar", "", "a PNG the plain bar is drawn over"},
     {"backdrop-full", "", "a PNG the full bar is drawn over"},
     {"backdrop-moments", "", "a PNG the passing moments are drawn over"},
     {"backdrop-flags", "", "a PNG the flag game is drawn over"},
     {"backdrop-warm-up", "", "a PNG the warm-up is drawn over"},
     {"backdrop-watching", "", "a PNG the watcher's screen is drawn over"},
     {"install", "", "with --original: the folder holding baseq3"},
     {"original", "",
      "a folder of the original's HUD (labs/original_hud.sh): ours held to it, and nothing else "
      "drawn"}},
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
