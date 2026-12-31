// LAB `se-rtcw-hud`: RETURN TO CASTLE WOLFENSTEIN'S HUD OVER A STILL VIEW (hud/rtcw_hud_file.hpp,
// client/rtcw_hud_draw.hpp), one picture a state: a weapon with its rounds, armour, a scope, the
// binoculars, a player hurt, the weapon and held items' bars, a scene's bands.
//
// `--content` is the game's base folder (its .pk3 files), so it has no smoke run.
//
// BESIDE THE GAME ITSELF: `--original=<folder>` holds, for a scene of kScenes, `<id>.png` taken
// from the game stood in that state with its world stopped, and `<id>-plain.png`, the same moment
// with nothing drawn over the view. Ours is drawn over the plain one, so what differs from the
// first is the HUD's alone; the shot shows the game's, ours and the change four times over, and the
// table says how much of it there is. Without the folder every scene is drawn over a plain grey.
//
// ge:summary Lab: Return to Castle Wolfenstein's HUD by state, beside the game's own pictures
// ge:keywords lab se-rtcw-hud rtcw hud status-bar scope binoculars weapon-bar side-by-side
// ge:skill labs ui classic-compare
// ge:test tests/rtcw_hud_test.cpp
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <utility>

#include "core/num_text.hpp"
#include "lab/diff.hpp"
#include "lab/lab.hpp"
#include "lab/png.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/client/remix/remix.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_hud_draw.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_own_pictures.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_select.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_worn_pictures.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_player_entity.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/games/rtcw/labs/rtcw_lab_files.hpp"
#include "ui/raster.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace gc = ge::classic;
namespace hud = shooters_edge::hud;
namespace lab = ge::lab;
namespace ui = ge::ui;
using ge::core::num::to_fixed;

constexpr int kWide = 640, kHigh = 480;
constexpr int32_t kNow = 14000;  // ms: long after the level began

struct Scene {
  const char* id;
  const char* title;
  const char* look_for;
  void (*set)(gc::RtcwPlayerState& ps, hud::RtcwHudMemory& m, hud::RtcwHudInput& in);
};

void hold(gc::RtcwPlayerState& ps, hud::RtcwHudMemory& m, int32_t weapon, int32_t rounds,
          int32_t clip) {
  ps.weapon = m.chosen = weapon;
  ps.weapons[0] |= 1 << weapon;
  ps.ammo[gc::rtcw_sp_ammo_slot(weapon)] = rounds;
  ps.ammo_clip[gc::rtcw_sp_clip_slot(weapon)] = clip;
}

constexpr int32_t kMany = 999;

const Scene kScenes[] = {
    {"mp40", "A WEAPON WITH ITS ROUNDS", "health and armour left, rounds, clip and icon right",
     [](gc::RtcwPlayerState& ps, hud::RtcwHudMemory& m, hud::RtcwHudInput&) {
       hold(ps, m, gc::kRtcwWeaponMp40, kMany, 32);
     }},
    {"venom", "ARMOUR AND A BIG CLIP", "three figures in the clip clear of the icon",
     [](gc::RtcwPlayerState& ps, hud::RtcwHudMemory& m, hud::RtcwHudInput&) {
       hold(ps, m, gc::kRtcwWeaponVenom, kMany, 500);
       ps.stats[gc::kRtcwStatArmor] = 100;
     }},
    {"empty", "NOTHING IN HAND", "no rounds and no icon",
     [](gc::RtcwPlayerState&, hud::RtcwHudMemory&, hud::RtcwHudInput&) {}},
    {"glasses", "THE BINOCULARS", "two rounds of view with a scale across, no rounds told",
     [](gc::RtcwPlayerState& ps, hud::RtcwHudMemory& m, hud::RtcwHudInput&) {
       hold(ps, m, gc::kRtcwWeaponLuger, kMany, 8);
       m.binoculars = true;
     }},
    {"bar", "CHOOSING A WEAPON", "the hand's group down the right edge, the chosen one bright",
     [](gc::RtcwPlayerState& ps, hud::RtcwHudMemory& m, hud::RtcwHudInput&) {
       hold(ps, m, gc::kRtcwWeaponSten, kMany, 32);
       hold(ps, m, gc::kRtcwWeaponThompson, kMany, 30);
       hold(ps, m, gc::kRtcwWeaponMp40, kMany, 32);
       ps.stats[gc::kRtcwStatArmor] = 100;
       cl::RtcwSelect select;
       select.chosen = gc::kRtcwWeaponThompson;
       select.chosen_at = kNow - 20;
       m.bar = cl::rtcw_weapon_bar(select, ps);
       m.bar_since = select.chosen_at;
     }},
    {"scope", "A RIFLE'S SCOPE", "one round of view, its cross hairs to the edges",
     [](gc::RtcwPlayerState& ps, hud::RtcwHudMemory& m, hud::RtcwHudInput&) {
       hold(ps, m, gc::kRtcwWeaponSniperrifle, kMany, 10);
     }},
    {"hurt", "A HARD FALL", "the whole view and its figures behind a deep red",
     [](gc::RtcwPlayerState& ps, hud::RtcwHudMemory& m, hud::RtcwHudInput&) {
       hold(ps, m, gc::kRtcwWeaponLuger, kMany, 8);
       ps.stats[gc::kRtcwStatHealth] = 55;
       m.hurt_until = kNow + 400;
       m.hurt_pitch = 10;
     }},
    {"told", "A MESSAGE", "small capitals with a shadow, below the middle",
     [](gc::RtcwPlayerState& ps, hud::RtcwHudMemory& m, hud::RtcwHudInput& in) {
       hold(ps, m, gc::kRtcwWeaponLuger, kMany, 8);
       m.centre = hud::rtcw_words_for(*in.words, "secretarea");
       m.centre_since = kNow - 500;
       m.centre_y = 360;
       m.centre_cell = 8;
     }},
    {"weak", "NEARLY DEAD", "the health's figures and its bar red",
     [](gc::RtcwPlayerState& ps, hud::RtcwHudMemory& m, hud::RtcwHudInput&) {
       hold(ps, m, gc::kRtcwWeaponMp40, 40, 3);
       ps.stats[gc::kRtcwStatHealth] = 15;
     }},
    {"playing", "THE CROSSHAIR AND A THING TAKEN", "the mark in the middle, the thing's name",
     [](gc::RtcwPlayerState& ps, hud::RtcwHudMemory& m, hud::RtcwHudInput& in) {
       hold(ps, m, gc::kRtcwWeaponMp40, 40, 32);
       in.paused = false;
       m.taken = "MP40";
       m.taken_since = kNow - 500;
     }},
};

ge::ui::Image backdrop(const lab::Picture* plain) {
  ui::Image out = ui::make_image(kWide, kHigh, {0.2F, 0.2F, 0.2F, 1});
  if (plain != nullptr) out.rgba = plain->rgba;
  return out;
}

lab::Picture picture_of(ui::Image&& image) {
  lab::Picture p;
  p.width = image.width;
  p.height = image.height;
  p.rgba = std::move(image.rgba);
  return p;
}

// The game's, ours, and what differs, `kLouder` times over.
lab::Picture side_by_side(const lab::Picture& theirs, const lab::Picture& ours) {
  constexpr int kLouder = 4, kPanels = 3;
  lab::Picture out;
  out.width = kWide * kPanels;
  out.height = kHigh;
  out.rgba.assign(size_t(out.width) * size_t(out.height) * 4, 255);
  for (size_t y = 0; y < size_t(kHigh); ++y)
    for (size_t x = 0; x < size_t(kWide) * 4; ++x) {
      if (x % 4 == 3) continue;
      const size_t from = y * kWide * 4 + x, to = y * size_t(out.width) * 4 + x;
      const int a = theirs.rgba[from], b = ours.rgba[from];
      out.rgba[to] = theirs.rgba[from];
      out.rgba[to + size_t(kWide) * 4] = ours.rgba[from];
      out.rgba[to + size_t(kWide) * 8] = uint8_t(std::min(255, std::abs(a - b) * kLouder));
    }
  return out;
}

// The game's picture `name` of the folder; an empty one when there is none the field's size.
lab::Picture of_the_game(const std::string& folder, const std::string& name) {
  if (folder.empty()) return {};
  lab::Picture p = lab::read_png(folder + "/" + name + ".png").value_or(lab::Picture{});
  if (p.width != kWide || p.height != kHigh) p = {};
  return p;
}

void run(lab::Lab& l) {
  gc::content::SearchPath files;
  std::string error;
  if (!shooters_edge::labs::rtcw_lab_files(l.arg("content"), false, files, error)) {
    l.fail("se-rtcw-hud: " + error, "next: pass --content=<the game's folder of .pk3 files>");
    return;
  }
  cl::RtcwHudArt art;
  if (!cl::open_rtcw_hud_art(art, files, {})) {
    l.fail("se-rtcw-hud: the packs hold no HUD (ui/hud.txt)",
           "next: pass --content=<the game's folder of .pk3 files>");
    return;
  }
  if (l.arg("items") == "se") art.open = cl::rtcw_own_pictures(std::move(art.open));
  cl::RemixFiles remix;
  const std::string wear = l.arg("wear");
  if (!wear.empty()) {
    cl::RemixState asked;
    asked.on = true, asked.other = wear, asked.other_basedir = l.arg("remix");
    if (!cl::open_remix(remix, asked, "rtcw", l.arg("content"), "main", error)) {
      l.fail("se-rtcw-hud: " + error,
             "next: point --remix at the folder that holds the packs folder of --wear's game");
      return;
    }
    art.open = cl::rtcw_worn_pictures(std::make_shared<const cl::SearchPath>(remix.files),
                                      std::move(art.open));
  }
  const std::string folder = l.arg("original");
  lab::LabTable table;
  table.title = "Against the game: levels of 255, the changed share, PSNR";
  table.columns = {"scene", "mean", "worst", "changed", "psnr"};
  for (const Scene& s : kScenes) {
    gc::RtcwPlayerState ps;
    ps.stats[gc::kRtcwStatHealth] = ps.stats[gc::kRtcwStatMaxHealth] = 100;
    ps.sprint_time = 20000;
    hud::RtcwHudMemory memory;
    hud::RtcwHudInput in;
    in.player = &ps;
    in.memory = &memory;
    in.words = &art.words;
    in.time = kNow;
    in.paused = true;  // as the game is while its picture is taken
    s.set(ps, memory, in);
    cl::RtcwDemoView view_of;
    view_of.release = gc::RtcwRelease::kSingle;
    view_of.player = ps;
    view_of.worn = gc::rtcw_worn(wear, view_of.release);
    hud::RtcwHudWorn worn;
    if (cl::rtcw_worn_told(view_of, true, &worn)) in.worn = &worn;
    hud::RtcwHudOps ops;
    hud::rtcw_hud_ops(art.file, in, ops);

    const lab::Picture whole = of_the_game(folder, s.id);
    const lab::Picture bare = of_the_game(folder, std::string(s.id) + "-plain");
    const bool there = whole.width > 0 && bare.width > 0;
    const lab::Picture* theirs = there ? &whole : nullptr;
    const lab::Picture* plain = there ? &bare : nullptr;
    ui::Image view = backdrop(plain);
    ui::DrawList list;
    list.begin(kWide, kHigh);
    cl::draw_rtcw_hud(list, art, ops, kWide, kHigh);
    ui::render(list, view);
    const lab::Picture ours = picture_of(std::move(view));
    if (theirs != nullptr) {
      const lab::RegionDiff d = lab::diff_pictures(*theirs, ours, nullptr, {}).all;
      table.rows.push_back({s.id, to_fixed(d.mean, 3), to_fixed(d.max, 0), to_fixed(d.changed, 4),
                            to_fixed(d.psnr, 1)});
    }
    l.shot(
        {s.id,
         s.title,
         theirs != nullptr ? "The game's, ours over the same view, and the change four times over."
                           : "The HUD in the packs' own letters and pictures.",
         s.look_for,
         {}},
        theirs != nullptr ? side_by_side(*theirs, ours) : ours, lab::Det::measured);
  }
  if (!table.rows.empty()) l.table(std::move(table), lab::Det::measured);
}

const lab::LabSpec kSpec{
    "se-rtcw-hud",
    lab::LabKind::picture,
    "game:shooters_edge",
    "Return to Castle Wolfenstein's HUD (games/rtcw/hud/rtcw_hud_file.hpp)",
    "ui",
    "Does the HUD stand, read and shine as the game's own does in the same state?",
    {
        {"content", "", "the game's base folder of .pk3 files"},
        {"original", "", "a folder of the game's own pictures, <scene>.png and <scene>-plain.png"},
        {"items", "", "se: the bar shows Shooter's Edge's own things (`cr_items se`)"},
        {"wear", "", "whose weapon is in the hand: q1, q2 or q3; empty: the game's own"},
        {"remix", "", "the install of --wear's game"},
    },
    "off",
    run,
};
GE_LAB(kSpec);

}  // namespace
