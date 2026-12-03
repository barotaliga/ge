// The se-q3-hud lab: Quake III Arena's HUD worked out as a list (q3/hud/q3_hud.hpp), fed as the
// client feeds it (q3/client/q3_hud_feed.hpp) and drawn on the 2D layer (q3_hud_draw.hpp), one
// picture a staged moment: the plain bar, a bar with everything on it, the passing moments (a
// pickup, a blow, low ammunition, a message), a flag game, a warm-up and a watcher's screen.
//
// With `--pack` the pictures and letters are the player's own, and `--backdrop-<scene>` lays a
// scene over a picture (a frame of the game itself with its HUD off, to hold ours beside the
// game's own). With neither, every picture's place is drawn as an outlined box, so the layout
// reads with nothing loaded: that is what the smoke run digests.
//
// ge:summary The se-q3-hud lab: Quake III Arena's HUD staged moment by moment, drawn with the packs
// ge:keywords lab se-q3-hud q3 hud status-bar weapon-bar powerups scores warm-up spectator pk3
// ge:keywords backdrop outlined-places q3_hud_layout draw_q3_hud q3_hud_fill
// ge:skill labs ui
// ge:test tests/shooters_edge_q3_hud_test.cpp
#include <cstdio>
#include <string>
#include <vector>

#include "assets/image.hpp"
#include "lab/lab.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/materials.hpp"
#include "shooters_edge/q3/client/q3_hud_draw.hpp"
#include "shooters_edge/q3/client/q3_hud_feed.hpp"
#include "shooters_edge/q3/defs/q3_defs.hpp"
#include "shooters_edge/q3/defs/q3_items.hpp"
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
  client::Q3HudMemory memory;  // what `in` reads its message from: kept beside it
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
                         const client::Q3HudMemory& m, int time) -> hud::Q3HudInput& {
    Scene& s = out.emplace_back(Scene{id, title, caption, look_for, m, {}});
    client::q3_hud_names(s.in);
    client::q3_hud_fill(s.memory, ps, time, s.in);
    s.in.faces = faces();
    s.in.on.icons_3d = !flat;
    s.in.on.timer = true;
    s.in.head_yaw = 180, s.in.head_pitch = 0;
    return s.in;
  };
  {
    // Two and a half seconds into a free for all to 20, nobody on the board yet.
    client::Q3HudMemory m;
    const auto ps = player(124, 0, cl::kQ3RocketLauncher, 999, kThree);
    client::q3_hud_see(m, ps, 2606);
    hud::Q3HudInput& in = stage(
        "bar", "THE PLAIN BAR",
        "A player just in: ammunition, health and their own head along the bottom, the "
        "clock at the upper right, the leader's score and the limit at the lower right.",
        "amber 999, white 124, the clock 0:02, a framed blue 0 with 20 left of it", ps, m, 2606);
    in.leader = 0, in.frag_limit = 20;
  }
  {
    client::Q3HudMemory m;
    auto ps = player(125, 200, cl::kQ3RocketLauncher, 999, kThree);
    client::q3_hud_see(m, ps, 1000);
    ps.powerups[cl::kQ3PowerQuad] = 1356 + 28400;
    ps.stats[cl::kQ3StatHoldable] = cl::q3_find_item(cl::kQ3ItemHoldable, cl::kQ3HoldMedkit);
    hud::Q3HudInput& in =
        stage("full", "A FULL BAR",
              "Armour worn, a power running, an item held for use, and the weapon bar up after a "
              "change of weapon.",
              "amber 200 with the armour's picture, a red 28 beside the power's icon above the "
              "scores, the held item at the right edge, the chosen weapon framed and named",
              ps, m, 1356);
    in.select_since = 1000, in.selected = cl::kQ3RocketLauncher;
    in.leader = 0, in.frag_limit = 20;
  }
  {
    client::Q3HudMemory m;
    auto ps = player(18, 35, cl::kQ3Machinegun, 100, kMany);
    ps.persistant[cl::kQ3PersScore] = 7;
    client::q3_hud_see(m, ps, 60000);
    for (int w = cl::kQ3Machinegun; w < cl::kQ3WeaponCount; ++w) ps.ammo[w] = 0;
    ps.ammo[cl::kQ3Machinegun] = 9;
    ps.powerups[cl::kQ3PowerHaste] = 61300 + 2400;
    ps.powerups[cl::kQ3PowerRegeneration] = 61300 + 17000;
    ps.persistant[cl::kQ3PersAttacker] = 1;
    ps.damage_event = 1, ps.damage_count = 30, ps.damage_yaw = 96;
    ps.events[0] = cl::kQ3EvItemPickup;
    ps.event_parms[0] = cl::q3_find_item("item_health_mega");
    ps.event_sequence = 1;
    client::q3_hud_see(m, ps, 61200);
    client::q3_hud_centre(m, "You fragged ^1V^7isor\n2nd place with 7", 60500);
    hud::Q3HudInput& in =
        stage("moments", "THE PASSING MOMENTS",
              "A blow a tenth of a second ago, a pickup, ammunition running low, a message in "
              "the middle and two powers, one in its last seconds.",
              "a red or amber 18 beside a swollen head, the attacker's head and name at the upper "
              "right, the pickup's icon and name at the lower left, LOW AMMO WARNING, the "
              "message's two lines, the nearer power dimmed, the weapon bar crossing out the "
              "empty guns",
              ps, m, 61300);
    in.select_since = 61000, in.selected = cl::kQ3Machinegun;
    in.leader = 12, in.runner_up = 9, in.frag_limit = 20;
    in.on.fps = 125;
  }
  {
    client::Q3HudMemory m;
    auto ps = player(100, 50, cl::kQ3Railgun, 14, kMany);
    ps.persistant[cl::kQ3PersTeam] = cl::kQ3TeamBlue;
    ps.powerups[cl::kQ3PowerRedFlag] = 0x7fffffff;
    client::q3_hud_see(m, ps, 300000);
    hud::Q3HudInput& in =
        stage("flags", "A FLAG GAME", "On the blue team carrying the red flag, a vote under way.",
              "the bar on blue, the flag beside the head, both teams' scores with their flags' "
              "states over them and the capture limit, the vote's line at the left",
              ps, m, 300000);
    in.game_type = 4;
    in.leader = 3, in.runner_up = 5, in.capture_limit = 8;
    in.red_flag = 1, in.blue_flag = 0;
    in.vote_since = 291000, in.vote_text = "map q3ctf2", in.vote_yes = 3, in.vote_no = 1;
  }
  {
    client::Q3HudMemory m;
    const auto ps = player(100, 0, cl::kQ3Machinegun, 100, kThree);
    client::q3_hud_see(m, ps, 8000);
    hud::Q3HudInput& in =
        stage("warm-up", "A WARM-UP", "A tournament about to start, two seconds to go.",
              "the two players' names across the top and the count under them "
              "in letters bigger than a second earlier",
              ps, m, 8000);
    in.game_type = 1;
    in.warm_up = 9500;
  }
  {
    client::Q3HudMemory m;
    auto ps = player(100, 0, 0, 0, 0);
    ps.persistant[cl::kQ3PersTeam] = cl::kQ3TeamSpectator;
    client::q3_hud_see(m, ps, 90000);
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
gl::Picture draw(const std::vector<hud::Q3HudOp>& ops, client::Q3HudArt& art,
                 const ge::assets::Image* backdrop, int& missing) {
  const int w = backdrop != nullptr ? backdrop->width : 640;
  const int h = backdrop != nullptr ? backdrop->height : 480;
  ui::Image target = ui::make_image(w, h, ui::Color{0.09F, 0.1F, 0.12F, 1});
  if (backdrop != nullptr) target.rgba = backdrop->rgba;
  ui::DrawList dl;
  dl.begin(w, h);
  client::draw_q3_hud(dl, art, ops, w, h);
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

void run(gl::Lab& lab) {
  cl::content::SearchPath files;
  cl::content::MaterialSet materials;
  client::Q3HudArt art;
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
  if (have_pack) {
    materials = cl::content::open_materials(files);
    art.files = &files;
    art.materials = &materials.book;
  }
  const std::vector<std::pair<std::string, std::string>> inputs = {
      {"pack", have_pack ? "the player's" : "none"}, {"icons", lab.arg("icons")}};
  gl::LabTable table{"What each moment draws",
                     {"moment", "pictures", "lines", "fills", "figures", "places with no art"},
                     {}};
  for (const Scene& s : scenes(lab.arg("icons") == "flat")) {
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
}

const gl::LabSpec kSpec{
    "se-q3-hud",
    gl::LabKind::picture,
    "game:shooters_edge",
    "Quake III Arena's HUD (q3/hud/q3_hud.hpp): the bar, the corners, the weapon bar, messages",
    "ui",
    "Is every part of Quake III Arena's HUD where the game puts it, in its colours, at each of "
    "the moments a match passes through?",
    {{"pack", "", "the game's packs to draw with (comma-separated paths to .pk3 files)"},
     {"icons", "turned", "turned: figures where the game turns a model; flat: its flat icons"},
     {"backdrop-bar", "", "a PNG the plain bar is drawn over"},
     {"backdrop-full", "", "a PNG the full bar is drawn over"},
     {"backdrop-moments", "", "a PNG the passing moments are drawn over"},
     {"backdrop-flags", "", "a PNG the flag game is drawn over"},
     {"backdrop-warm-up", "", "a PNG the warm-up is drawn over"},
     {"backdrop-watching", "", "a PNG the watcher's screen is drawn over"}},
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
