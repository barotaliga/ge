// Shooter's Edge's picture quality: the table, a column a level.
//
// The levels climb: a row once on stays on at every level above it, and a row's setting never
// falls, so each level costs at least the one under it. The picture's size (r_scale 0.25, 0.5,
// 1) is the steepest lever: the levels under 5 draw at a quarter or half the window, 5 is the
// first at full size with everything 4 has, and the dear rows come on over it one by one.
//
//  0  the classic look: the packs as they are (no map's .lit light, every light grey where the
//     game's own renderer drew it grey, no fog in the air, the weapon moving as the games first
//     moved it), at a quarter of the window's size; vid_classic 1
//     holds every other row of the table at this level's value (and the crosshair's colour and
//     see-through at the game's own), so the frame is the original's
//     and nothing of the later looks can cost it (vid_classic 0 frees them one by one).
//  1  the modern look at a quarter size, crisp: the enhanced textures, skins and 2D art, the
//     rooms lit by the map's own lamps (r_living), the glowing texels, our effects and the marks,
//     the bodies that fall, our sky (its
//     mean cloud), the windows as glass that mirror the still room.
//  2  drawn at half the window's size, crisp.
//  3  smoothed and sharpened (r_scale_smooth, r_scale_sharpen 0.8); the surfaces' relief, the fog
//     lit by the light it hangs in.
//  4  the figures' shadows, each from the lamp that lights it most; our water (still), bloom, the
//     heat haze and the fumes, still at half size.
//  5  the window's full size, with all of 4.
//  6  the figures' shadows from two lamps; the surfaces' depth, the cloud layer, the water's chop
//     and reflection; the moment's lights half way to throwing bold shadows.
//  7  the glossy floors' reflections, the windows mirroring who stands before them.
//  8  no jagged edges: the full-size picture smoothed over time (r_scale_smooth 1); the figures'
//     shadows from three lamps, and bold ones from rockets, blasts and powers going by
//     (r_fx_lights_bold); the windows at their finest, more rooms kept and kept fresh.
//  9  the room mirrored whole in the water, the sun's caustics and shafts under it, the far land:
//     every default.
//  10 the edges smoothed by the resolve that keeps the finest detail (r_scale_smooth 3); the
//     figures' shadows from four lamps, the faintest ones too.
//
// THE PAINTED LIGHT'S ROWS (r_living 0, r_raytrace) climb beside
// them and do nothing under the lamps' own light, which has its own of each: the contact shade from
// 7 (r_ao), the figures' shadows from 7 and soft from 9 (r_shadows_live_quality), the moving
// lights throwing the map's shadows from 8 (r_shadows_moving), every map light throwing the
// figures' at 10 (r_fill_shadows).
//
// OFF THE LADDER, each the player's own to turn on: r_raytrace (it takes the place of the lamps'
// own light at several times the price), vid_framegen (more frames for a little delay),
// vid_hdr (the screen's), r_teleports_view (a server's rules may forbid it).
//
// Measured (the GPU's ms a frame, M3 Max at 2560x1440 on Quake's demo1, the `se-timedemo` lab's
// --price-cvars, docs/goals/M41y.md): 10 4.88, 9 4.77, 8 4.49, 7 3.54, 6 3.60, 5 3.09, 4 2.18,
// 3 1.83, 2 1.20, 1 0.66, 0 0.39.
//
// ge:summary Shooter's Edge's picture quality: the table of the eleven levels, the command
// ge:keywords quality r_quality quality_table add_quality hold_level_zero preset-table vid_classic
// ge:keywords quality-auto r_budget quality_auto_frame
// ge:skill console render
// ge:test tests/shooters_edge_quality_test.cpp
#include "shooters_edge/menu/quality.hpp"

#include <algorithm>
#include <string>
#include <string_view>
#include <utility>

#include "shooters_edge/classic/classic_mode.hpp"

namespace shooters_edge::menu {

namespace {

using ge::console::PresetRow;

// A column a level, so clang-format leaves the grid alone.
// clang-format off
//                            0       1      2      3      4      5      6      7      8      9      10
constexpr PresetRow kRows[] = {
    // First, so a level above 0 lets the rows under it go before it sets them.
    {"vid_classic",        "1      0      0      0      0      0      0      0      0      0      0"},
    {"r_scale",            "0.25   0.25   0.5    0.5    0.5    1      1      1      1      1      1"},
    // How the smaller picture is enlarged, and from 8 the full one's edges smoothed over time; at
    // 10 by the resolve that keeps the finest detail.
    {"r_scale_smooth",     "0      0      0      1      1      0      0      0      1      1      3"},
    {"r_scale_sharpen",    "0.5    0.5    0.5    0.8    0.8    0.5    0.5    0.5    0.5    0.5    0.5"},
    {"r_fill_shadows",     "0      0      0      0      0      0      0      0      0      0      1"},
    // The map's light from the sources the player sees, and the bright details' own glow.
    {"r_light_sources",    "0      2      2      2      2      2      2      2      2      2      2"},
    // The rooms lit by the map's own lamps as they burn, where that suits the game.
    {"r_living",           "0      -1     -1     -1     -1     -1     -1     -1     -1     -1     -1"},
    {"r_light_accents",    "0      1      1      1      1      1      1      1      1      1      1"},
    // Lamps of our own where the map's lights are unseen.
    {"r_lamps",            "0      2      2      2      2      2      2      2      2      2      2"},
    {"r_enhance",         "1      1      1      1      1      1      1      1      1      1      1"},
    // The enhanced pack: from 1.
    {"r_textures_upscale",        "0      1      1      1      1      1      1      1      1      1      1"},
    {"scr_upscale",        "0      1      1      1      1      1      1      1      1      1      1"},
    {"r_models_upscale",          "0      1      1      1      1      1      1      1      1      1      1"},
    {"r_models_smooth",          "0      1      1      1      1      1      1      1      1      1      1"},
    {"r_viewmodel_light",         "0      1      1      1      1      1      1      1      1      1      1"},
    // The weapon switch as the games first made it: at once, no put away and raise.
    {"r_viewmodel_switch",        "0      0.2    0.2    0.2    0.2    0.2    0.2    0.2    0.2    0.2    0.2"},
    {"r_rebake",          "0      1      1      1      1      1      1      1      1      1      1"},
    // The maps' coloured light (.lit files): a later engine's, none in the games as first made.
    {"r_loadlit",         "0      1      1      1      1      1      1      1      1      1      1"},
    // The light's colour: as each game's own renderer first drew it (grey in Quake and in Quake
    // II's software look), then every light in its colour.
    {"r_colored_lights",  "2      1      1      1      1      1      1      1      1      1      1"},
    {"r_flicker",         "0      1      1      1      1      1      1      1      1      1      1"},
    {"r_glow",            "0      1      1      1      1      1      1      1      1      1      1"},
    // Our effects and the marks on the walls: from 1 (cheap where the picture is small).
    {"r_decals",          "0      1      1      1      1      1      1      1      1      1      1"},
    {"r_lava",            "0      1      1      1      1      1      1      1      1      1      1"},
    {"r_slime",           "0      1      1      1      1      1      1      1      1      1      1"},
    {"r_wade",            "0      1      1      1      1      1      1      1      1      1      1"},
    {"r_teleports",       "0      1      1      1      1      1      1      1      1      1      1"},
    {"r_teleports_lit",   "0      1      1      1      1      1      1      1      1      1      1"},
    {"r_teleports_view",  "0      0      0      0      0      0      0      0      0      0      0"},
    {"r_flames",          "0      1      1      1      1      1      1      1      1      1      1"},
    {"r_bonfires",        "0      1      1      1      1      1      1      1      1      1      1"},
    {"r_muzzleflash_smoke",         "0      1      1      1      1      1      1      1      1      1      1"},
    {"r_explosions",      "0      1      1      1      1      1      1      1      1      1      1"},
    {"r_trails",          "0      1      1      1      1      1      1      1      1      1      1"},
    {"r_hits",            "0      1      1      1      1      1      1      1      1      1      1"},
    {"r_blood",           "0      1      1      1      1      1      1      1      1      1      1"},
    {"v_ragdoll",         "0      1      1      1      1      1      1      1      1      1      1"},
    {"r_shells",          "0      1      1      1      1      1      1      1      1      1      1"},
    {"r_flares",          "0      1      1      1      1      1      1      1      1      1      1"},
    {"r_bubbles",         "0      1      1      1      1      1      1      1      1      1      1"},
    {"r_beams",           "0      1      1      1      1      1      1      1      1      1      1"},
    {"r_warps",           "0      1      1      1      1      1      1      1      1      1      1"},
    {"r_respawns",        "0      1      1      1      1      1      1      1      1      1      1"},
    {"r_powerups",        "0      1      1      1      1      1      1      1      1      1      1"},
    {"r_missiles",        "0      1      1      1      1      1      1      1      1      1      1"},
    {"r_burning",         "0      1      1      1      1      1      1      1      1      1      1"},
    {"r_wind",            "0      1      1      1      1      1      1      1      1      1      1"},
    // The surfaces' relief and the fog: from 3; bloom from 4.
    {"r_relief",          "0      0      0      1      1      1      1      1      1      1      1"},
    {"r_fog",             "0      0      0      1      1      1      1      1      1      1      1"},
    {"r_bloom",           "0      0      0      0      1      1      1      1      1      1      1"},
    // The dear rows, each from its level on and never off again above it (a level costs at least
    // the one under it): the half-size picture's from 4, the full size from 5, the rest after.
    {"r_shadows_live",         "0      0      0      0      1      1      1      1      1      1      1"},
    {"r_shadows_live_quality", "low    low    low    low    low    low    low    medium medium high   high"},
    {"r_shadows_lights",       "4      4      4      4      4      4      8      8      12     12     16"},
    // The moment's lights (a rocket, a blast, a power) bright enough to throw bold shadows.
    {"r_fx_lights_bold",       "0      0      0      0      0      0      0.5    0.5    1      1      1"},
    {"r_shadows_moving",       "0      0      0      0      0      0      0      0      1      2      4"},
    {"r_water",           "0      0      0      0      1      1      1      1      1      1      1"},
    {"r_water_quality",   "low    low    low    low    low    low    medium medium medium high   high"},
    {"r_skies",           "0      1      1      1      1      1      1      1      1      1      1"},
    {"r_skies_quality",   "low    low    low    low    low    low    medium medium medium high   high"},
    {"r_parallax",        "0      0      0      0      0      0      1      1      1      1      1"},
    {"r_heathaze",        "0      0      0      0      1      1      1      1      1      1      1"},
    {"r_fumes",           "0      0      0      0      1      1      1      1      1      1      1"},
    {"r_clouds",          "0      0      0      0      0      0      1      1      1      1      1"},
    {"r_reflections",     "0      0      0      0      0      0      0      1      1      1      1"},
    // The windows as real glass: how many rooms they keep and how finely.
    {"r_glass",           "1      1      1      1      1      1      1      2      3      3      3"},
    // The room probe stays off at every level: at 10 it cost 0.44-0.77 ms on a Mac and changed
    // no pixel of any game's demo. The setting is still there to turn on by hand.
    {"r_reflections_probe", "0     0      0      0      0      0      0      0      0      0      0"},
    {"r_ao",              "0      0      0      0      0      0      0      1      1      1      1"},
};
// clang-format on

constexpr ge::console::PresetTable kTable{"r_quality", kQualityLevels, kRows};

// The auto level's pace: frames left alone after a level changes (its first frames load and
// warm), frames whose median is read, and how far under the budget a median steps up (a level is
// about a sixth dearer than the one under it).
constexpr int kAutoSettle = 30;
constexpr size_t kAutoFrames = 60;
constexpr double kAutoUp = 0.75;

void restart(QualityAuto& a) {
  a.ceiling = kQualityLevels;
  a.settle = kAutoSettle;
  a.spans.clear();
}

// `r_budget`, and `r_quality auto` over the level command: a level typed ends auto.
void add_auto(ge::console::Console& con, QualityAuto& a) {
  con.cvars().add({.name = "r_budget",
                   .fallback = "8.3",
                   .flags = ge::console::kArchive,
                   .help = "The GPU time a frame may take when r_quality is auto, in milliseconds.",
                   .min = 1,
                   .max = 100,
                   .values = "1..100: that many milliseconds, 8.3 for 120 frames a second (the "
                             "default)",
                   .related = "r_quality gpustats"});
  const auto it = con.commands().find("r_quality");
  if (it == con.commands().end()) return;
  const ge::console::Console::Command was = it->second;
  con.add_command(
      "r_quality", was.help,
      [&a, level = was.fn](ge::console::Console& k, const ge::console::Args& args) {
        if (args.size() == 2 && args[1] == "auto") {
          a.on = true;
          restart(a);
          const ge::console::Cvar* budget = k.cvars().find("r_budget");
          k.print("r_quality auto: the level follows the GPU's frame against r_budget (" +
                  (budget != nullptr ? budget->value : std::string("8.3")) + " ms).");
          return;
        }
        if (args.size() >= 2) a.on = false;
        if (args.size() == 1 && a.on) k.print("r_quality is auto, at the level below.");
        level(k, args);
      },
      was.flags);
  con.set_command_values("r_quality", was.values +
                                          "; auto: the level that keeps the GPU's frame "
                                          "within r_budget, followed as it plays");
  con.set_command_related("r_quality", was.related + " r_budget");
}

}  // namespace

const ge::console::PresetTable& quality_table() { return kTable; }

// vid_classic 1 (classic mode, classic/classic_mode.hpp): each row but the picture's size (a
// frame-rate step, not a look) held at level 0's value, and every setting marked `classic_mode` at
// its own; a setting another owner (a ruleset) already holds stays theirs. 0: each given back.
void hold_classic(ge::console::Cvars& cvars, bool on) {
  ge::classic::hold_classic_mode(cvars, on);
  if (!on) return;
  for (const PresetRow& r : kTable.rows) {
    const std::string_view name = r.cvar;
    if (name == ge::classic::kClassicModeOwner || name.starts_with("r_scale")) continue;
    ge::classic::hold_classic_one(cvars, name, std::string(ge::console::preset_value(r, 0)));
  }
}

// The switch is the picture's (classic/app/look_cvars.cpp registers it, bound to Picture::classic,
// which picks the classic or the modern drawing); added here when a console has no picture, and
// given its hold. Settings registered below the classic layer are marked here by name: the
// engine's crosshair tint and see-through (a later client's; each game's spelling is a synonym of
// these) and the held weapon's breath (view/hand.cpp), each held at its default (the game's own).
// The view's own (v_body, v_breath) are marked where the view registers them
// (client/view/present.cpp).
void add_classic(ge::console::Console& con) {
  auto& cv = con.cvars();
  if (cv.find("vid_classic") == nullptr) cv.add(ge::classic::classic_switch_spec());
  ge::classic::classic_mode("crosshair_color");
  ge::classic::classic_mode("crosshair_alpha");
  ge::classic::classic_mode("r_crosshair", "0");  // the game's own crosshair
  ge::classic::classic_mode("r_viewmodel_idle");
  ge::classic::classic_mode("r_viewmodel_idle_rate");
  ge::classic::classic_mode("r_viewmodel_idle_exertion");
  ge::classic::classic_mode("r_viewmodel_shots", "0");
  ge::classic::classic_mode("r_viewmodel_cloak", "0");
  cv.on_change("vid_classic",
               [&cv](const ge::console::Cvar& c) { hold_classic(cv, c.number != 0); });
}

void add_quality(ge::console::Console& con, QualityAuto* automatic) {
  add_classic(con);
  ge::console::add_preset_command(
      con, kTable,
      "r_quality <level>: The picture's quality, from the game as it first looked at 0 to every "
      "effect at 10, each level about a sixth slower to draw than the one under it. A level sets "
      "every picture setting at once; change one of them yourself and the level reads custom.",
      "0: the classic look, drawn at a quarter of the window's size; 1: the modern look, enhanced "
      "textures and models, rooms lit by their own lamps and windows of real glass, still a "
      "quarter size; 2: drawn at half the window's size; 3: smoothed and sharpened, with relief "
      "and fog; 4: the figures' shadows, our water, bloom and heat haze, still at half size; 5: "
      "the full window's size; 6: depth in the walls, clouds, rippling water and a second shadow "
      "for each figure; 7: shiny floors that reflect, and windows that mirror you; 8: "
      "smooth edges, a third shadow, and the windows' mirrors at their finest; 9: the whole room "
      "mirrored in the "
      "water, its light rippling on the floor, and the far land (the default); 10: the "
      "finest detail kept in the smooth picture, and a fourth shadow for each figure");
  con.set_command_related("r_quality",
                          "vid_classic r_scale r_living r_shadows_live r_water r_skies r_glass");
  if (automatic != nullptr) add_auto(con, *automatic);
}

int quality_auto_frame(ge::console::Console& con, QualityAuto& a, double span_ms, int width,
                       int height) {
  if (!a.on) return -1;
  if (width != a.width || height != a.height) {  // a new size: what was too slow may not be
    a.width = width;
    a.height = height;
    restart(a);
  }
  if (a.settle > 0) {
    a.settle--;
    return -1;
  }
  if (span_ms != span_ms || span_ms <= 0) return -1;  // not measured
  a.spans.push_back(span_ms);
  if (a.spans.size() < kAutoFrames) return -1;
  std::sort(a.spans.begin(), a.spans.end());
  const double median = a.spans[a.spans.size() / 2];
  a.spans.clear();
  const ge::console::Cvar* budget = con.cvars().find("r_budget");
  if (budget == nullptr || !(budget->number > 0)) return -1;
  const int level = ge::console::preset_level(con.cvars(), kTable);
  if (level < 0) {  // a setting changed by hand: the player's own mix from here
    a.on = false;
    con.print("r_quality auto stopped: a picture setting was changed by hand.");
    return -1;
  }
  int next = level;
  if (median > budget->number && level > 0) {
    a.ceiling = level;
    next = level - 1;
  } else if (median < budget->number * kAutoUp && level + 1 < a.ceiling &&
             level < kQualityShipped) {
    next = level + 1;
  }
  if (next == level) return -1;
  ge::console::apply_preset(con.cvars(), kTable, next, ge::console::Source::code);
  a.settle = kAutoSettle;
  return next;
}

void hold_level_zero(ge::console::Console& con) {
  for (const PresetRow& r : kTable.rows) {
    ge::console::Cvar* c = con.cvars().find(r.cvar);
    // The picture's size is a frame-rate step, not a look: it keeps its own default (the window's).
    if (c == nullptr || std::string_view(r.cvar).starts_with("r_scale")) continue;
    c->fallback = std::string(ge::console::preset_value(r, 0));
    con.cvars().reset(*c, ge::console::Source::code);
  }
}

}  // namespace shooters_edge::menu
