// LAB `rtcw-weapons`: every gun of the campaign and of a match fired by a player on the server's
// rules, its trigger held, at a wall and at a body. For each: the rounds it used, when the first
// left, how far apart they came, how wide they went (at 8192 units, the measure the gun tables
// use) and what one round took from a body near by. The same numbers can be read off the original
// game's own dumps, so the two stand beside each other; the range is built, so it needs no packs.
//
// ge:summary Lab: each gun held on a wall and a body: rounds, first shot, gaps, spread, damage
// ge:keywords lab rtcw rtcw-weapons gun rate spread damage clip reload heat trigger
// ge:skill labs shooter classic-compare
// ge:test tests/rtcw_hands_test.cpp
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <set>
#include <span>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "brush/map.hpp"
#include "brush/read.hpp"
#include "brush/trace.hpp"
#include "brush/write.hpp"
#include "core/num_text.hpp"
#include "lab/lab.hpp"
#include "lab/raster.hpp"
#include "shooters_edge/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_bodies.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_told.hpp"

namespace {

namespace br = ge::brush;
namespace gc = ge::classic;
namespace lab = ge::lab;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;
using ge::core::num::to_fixed;

struct Gun {
  const char* name;
  int32_t number;
};
constexpr Gun kCampaign[] = {
    {"luger", gc::kRtcwWeaponLuger},
    {"silencer", gc::kRtcwWeaponSilencer},
    {"colt", gc::kRtcwWeaponColt},
    {"akimbo", gc::kRtcwWeaponAkimbo},
    {"mp40", gc::kRtcwWeaponMp40},
    {"thompson", gc::kRtcwWeaponThompson},
    {"sten", gc::kRtcwWeaponSten},
    {"mauser", gc::kRtcwWeaponMauser},
    {"sniperrifle", gc::kRtcwWeaponSniperrifle},
    {"garand", gc::kRtcwWeaponGarand},
    {"snooperscope", gc::kRtcwWeaponSnooperscope},
    {"fg42", gc::kRtcwWeaponFg42},
    {"fg42scope", gc::kRtcwWeaponFg42scope},
    {"venom", gc::kRtcwWeaponVenom},
};
constexpr Gun kMatch[] = {
    {"luger", gc::kRtcwMpWeaponLuger},
    {"colt", gc::kRtcwMpWeaponColt},
    {"mp40", gc::kRtcwMpWeaponMp40},
    {"thompson", gc::kRtcwMpWeaponThompson},
    {"sten", gc::kRtcwMpWeaponSten},
    {"mauser", gc::kRtcwMpWeaponMauser},
    {"sniperrifle", gc::kRtcwMpWeaponSniperrifle},
    {"venom", gc::kRtcwMpWeaponVenom},
};

constexpr int32_t kFrameMs = 50, kCommandMs = 10;
constexpr float kWallAt = 1200, kWide = 8192, kBodyAt = 200;

struct Fired {
  int32_t used = 0, first_ms = -1, least_gap = 0, most_gap = 0, usual_gap = 0;
  size_t struck = 0;
  float across = 0, high = 0;  // the furthest a round went aside
  float across_rms = 0, high_rms = 0;
  std::vector<std::pair<float, float>> places;
};

// A long yard with a wall across its end, the player at its start looking at it and one more body
// far off to a side.
class Yard {
 public:
  explicit Yard(bool match) : match_(match) {
    br::BrushWorld world;
    const float low[2][3] = {{-400, -1600, -32}, {kWallAt, -1600, 0}};
    const float high[2][3] = {{kWallAt + 64, 1600, 0}, {kWallAt + 64, 1600, 2000}};
    auto& solids = world.models.emplace_back();
    for (int n = 0; n < 2; ++n) solids.push_back(br::box_brush(low[n], high[n]));
    std::vector<uint8_t> bytes;
    if (!br::write_brush_world(world, &bytes, &fault_, br::Family::v46) ||
        !br::read_bsp(bytes, &map_, &fault_))
      return;
    tracer_ = std::make_unique<br::BrushTracer>(map_);
    r_->set.map_name = "yard";
    r_->set.max_clients = 8;
    if (match) {
      r_->set.release = gc::RtcwRelease::kMulti;
      r_->set.game_type = gc::kRtcwGameObjective;
    }
    std::string level = "{\n\"classname\" \"worldspawn\"\n}\n";
    for (const char* spot : {"info_player_start", "team_CTF_redspawn", "team_CTF_bluespawn"})
      level.append("{\n\"classname\" \"").append(spot).append("\"\n\"origin\" \"0 0 24\"\n}\n");
    if (!sv::rtcw_rules_start(*r_, level, sv::rtcw_brush_collide(*tracer_), now_, 3)) {
      fault_ = r_->fault;
      return;
    }
    for (int slot = 0; slot < 2; ++slot) {
      fault_ = sv::rtcw_rules_connect(*r_, slot, "\\name\\p", true);
      if (!fault_.empty()) return;
      sv::rtcw_rules_begin(*r_, slot);
      if (match)
        sv::rtcw_rules_typed(*r_, slot, {"team", slot == 0 ? "r" : "b", "0", "0", "0", "0", "0"});
    }
    r_->campaign.gathering = false;
  }

  const std::string& fault() const { return fault_; }

  // The gun `weapon` full and in hand; the trigger held `hold_ms` of `ms`.
  Fired hold(int32_t weapon, int32_t hold_ms, int32_t ms) {
    Fired out;
    gc::RtcwPlayerState& ps = take(weapon, -1000);
    const int32_t from = now_, had = rounds();
    int32_t held = had, last = -1;
    std::set<std::tuple<int32_t, float, float, float>> seen;
    std::vector<int32_t> gaps;
    while (now_ < from + ms) {
      frame(weapon, now_ - from < hold_ms);
      if (const int32_t left = rounds(); left != held) {
        if (last >= 0) gaps.push_back(now_ - last);
        if (out.first_ms < 0) out.first_ms = now_ - from;
        last = now_, held = left;
        if (weapon == gc::kRtcwWeaponSten && !match_) std::fprintf(stderr, "DBG %d heat %d\n", now_ - from, r_->seats[0].keep.weapon_heats[size_t(weapon)]);
      }
      const sh::Vec3f eye{ps.origin[0], ps.origin[1], ps.origin[2] + float(ps.view_height)};
      for (const sv::RtcwEnt& e : r_->game.ents) {
        if (!e.r.linked || e.s.type < sv::kRtcwTypeEvents) continue;
        const sh::Vec3f at = e.r.origin;
        if (at.x < kWallAt / 2 || !seen.insert({e.s.number, at.x, at.y, at.z}).second) continue;
        const float across = (at.y - eye.y) / (at.x - eye.x) * kWide;
        const float high = (at.z - eye.z) / (at.x - eye.x) * kWide;
        out.places.emplace_back(across, high);
        out.across = std::max(out.across, std::abs(across));
        out.high = std::max(out.high, std::abs(high));
        out.across_rms += across * across, out.high_rms += high * high;
      }
    }
    out.used = had - held;
    out.struck = seen.size();
    const float all = float(std::max<size_t>(1, seen.size()));
    out.across_rms = std::sqrt(out.across_rms / all), out.high_rms = std::sqrt(out.high_rms / all);
    if (!gaps.empty()) {
      std::ranges::sort(gaps);
      out.least_gap = gaps.front(), out.most_gap = gaps.back();
      out.usual_gap = gaps[gaps.size() / 2];
    }
    return out;
  }

  // What the first round that lands takes from a body.
  int32_t takes(int32_t weapon) {
    take(weapon, 0);
    int32_t& health = r_->game.clients[1].stats[gc::kRtcwStatHealth];
    constexpr int32_t kMuch = 500, kLongestMs = 3000;
    health = kMuch;
    for (const int32_t end = now_ + kLongestMs; now_ < end && health == kMuch;) frame(weapon, true);
    return kMuch - health;
  }

 private:
  int32_t rounds() const {
    const gc::RtcwPlayerState& ps = r_->game.clients[0];
    int32_t all = 0;
    for (const int32_t n : ps.ammo) all += n;
    for (const int32_t n : ps.ammo_clip) all += n;
    return all;
  }

  void place(int slot, float x, float y) {
    gc::RtcwPlayerState& ps = r_->game.clients[size_t(slot)];
    ps.origin[0] = x, ps.origin[1] = y, ps.origin[2] = 24.125f;
    std::ranges::fill(ps.velocity, 0.0f);
    std::ranges::fill(ps.powerups, 0);
    std::ranges::fill(ps.view_angles, 0.0f);
    std::ranges::fill(ps.delta_angles, 0);
    sv::rtcw_show_player(*r_, slot, true);
  }

  gc::RtcwPlayerState& take(int32_t weapon, float body_y) {
    constexpr int32_t kSpare = 999, kSettleMs = 1000;
    place(0, 0, 0);
    place(1, kBodyAt, body_y);
    gc::RtcwPlayerState& ps = r_->game.clients[0];
    std::ranges::fill(ps.weapons, -1);
    std::ranges::fill(ps.ammo, kSpare);
    for (size_t n = 0; n < std::size(ps.ammo_clip); ++n)
      ps.ammo_clip[n] = match_ ? gc::rtcw_mp_weapon(int32_t(n)).clip_most
                               : gc::rtcw_sp_weapon(int32_t(n)).clip_most;
    ps.weapon = weapon;
    ps.weapon_state = 0, ps.weapon_time = 0;
    ps.weapon_heat = 0;
    ps.aim_spread = 0;
    for (const int32_t end = now_ + kSettleMs; now_ < end;) frame(weapon, false);
    return ps;
  }

  void frame(int32_t weapon, bool fires) {
    now_ += kFrameMs;
    for (int slot = 0; slot < 2; ++slot)
      for (int32_t at = now_ - kFrameMs + kCommandMs; at <= now_; at += kCommandMs) {
        gc::RtcwCommand cmd{};
        cmd.server_time = at;
        cmd.weapon = uint8_t(slot == 0 ? weapon : r_->game.clients[1].weapon);
        cmd.buttons = slot == 0 && fires ? gc::kRtcwButtonAttack : 0;
        sv::rtcw_rules_move(*r_, slot, cmd);
      }
    sv::rtcw_rules_frame(*r_, now_);
  }

  bool match_;
  std::string fault_;
  br::Map map_;
  std::unique_ptr<br::BrushTracer> tracer_;
  std::unique_ptr<sv::RtcwGameRules> r_ = std::make_unique<sv::RtcwGameRules>();
  int32_t now_ = 1000;
};

void run(lab::Lab& l) {
  constexpr int32_t kHoldMs = 4500, kWholeMs = 6000;
  struct Side {
    const char* name;
    std::span<const Gun> guns;
  };
  const Side sides[] = {{"campaign", kCampaign}, {"match", kMatch}};
  constexpr float kDot = 0.04f;  // pixels for each unit at 8192
  constexpr int kPanel = 180, kAcross = 7;
  const int rows = int((std::size(kCampaign) + kAcross - 1) / kAcross +
                       (std::size(kMatch) + kAcross - 1) / kAcross);
  lab::Picture sheet = lab::create_picture(kPanel * kAcross, kPanel * rows, {18, 20, 24});
  int row_from = 0;
  for (const Side& side : sides) {
    const bool match = &side == &sides[1];
    lab::LabTable table;
    table.title = side.name;
    table.columns = {"gun",      "rounds used",     "first shot ms", "gap ms (least/usual/most)",
                     "landed",   "furthest across", "furthest high", "rms across",
                     "rms high", "one takes"};
    for (size_t n = 0; n < side.guns.size(); ++n) {
      const Gun& gun = side.guns[n];
      Yard yard(match);
      if (!yard.fault().empty()) {
        l.fail(std::string("rtcw-weapons: ") + gun.name + ": " + yard.fault(),
               "read the level text the lab builds in Yard");
        return;
      }
      const Fired f = yard.hold(gun.number, kHoldMs, kWholeMs);
      const int32_t took = yard.takes(gun.number);
      table.rows.push_back({gun.name, std::to_string(f.used), std::to_string(f.first_ms),
                            std::to_string(f.least_gap) + "/" + std::to_string(f.usual_gap) + "/" +
                                std::to_string(f.most_gap),
                            std::to_string(f.struck), to_fixed(f.across, 0), to_fixed(f.high, 0),
                            to_fixed(f.across_rms, 0), to_fixed(f.high_rms, 0),
                            std::to_string(took)});
      const int x = int(n) % kAcross * kPanel, y = (row_from + int(n) / kAcross) * kPanel;
      for (const auto& [across, high] : f.places)
        lab::fill_disc(sheet, float(x) + kPanel / 2.0f - across * kDot,
                       float(y) + kPanel / 2.0f - high * kDot, 2, {250, 210, 120});
      lab::draw_text(sheet, x + 4, y + 4, std::string(side.name) + " " + gun.name, {230, 230, 230});
    }
    row_from += int((side.guns.size() + kAcross - 1) / kAcross);
    l.table(table);
  }
  l.shot(
      {"spread",
       "WHERE EACH GUN'S ROUNDS LAND",
       "Each gun held 4.5 s at a wall 1200 units off: a dot a round, a square 4500 units wide at "
       "8192.",
       "tight groups for pistols and rifles, wide ones for the MP40, the FG42 and the Venom",
       {}},
      sheet);
}

const lab::LabSpec kSpec{
    "rtcw-weapons",
    lab::LabKind::sim,
    "game:shooters_edge",
    "games/shooters_edge/rtcw/server/rtcw_game_arms and defs/rtcw_hands (the guns fired)",
    "shooter",
    "How fast does each gun fire, how wide do its rounds go and what does one take?",
    {},
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
