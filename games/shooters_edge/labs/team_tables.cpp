// THE PLAYERS, REPORTED (se-team, team_report.hpp): a team match's tables, a row a player: the
// match, the reactions, the hits by weapon and skill, the pickups, the teams, the items each knew,
// the buttons, the events heard, the traits and the features.
//
// ge:summary se-team's tables: each player's match, hits, pickups, items known, events, traits
// ge:keywords players-table hit-rates reactions item-knowledge buttons traits features se-team
// ge:skill shooter bots labs
// ge:test tests/shooters_edge_team_test.cpp
#include "shooters_edge/labs/team_report.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "bot/brain/features.hpp"
#include "bot/brain/fighter.hpp"
#include "bot/brain/knowledge.hpp"
#include "core/num_text.hpp"
#include "shooter/trace.hpp"
#include "shooters_edge/bots/bot_table.hpp"
#include "shooters_edge/bots/command_pace.hpp"

// The match it reports on is recorded by this module (se_team_lab.cpp).
// needs-module: shooters_edge/games/q1

namespace shooters_edge::labs::se_team {

namespace gl = ge::lab;
namespace sh = ge::shooter;
namespace sb = ge::shooterbots;
namespace cn = shooters_edge::net;
namespace bt = shooters_edge::bots;
using ge::core::num::to_fixed;

void report_tables(gl::Lab& lab, const cn::TeamMatchReport& r, const cn::TeamMatchOptions& o) {
  // The table.
  static const char* kWeapon[9] = {
      "", "blade", "scattergun", "double", "spiker", "heavy spiker", "grenades", "rockets", "arc"};
  gl::LabTable t{"each player over the match",
                 {"player", "team", "aim", "frags", "deaths", "shots", "held for a mate", "packs",
                  "hold", "rush", "carry", "push", "free", "held most"},
                 {}};
  for (const cn::TeamPlayer& p : r.players) {
    int64_t alive = 0;
    for (int k = 0; k < bt::kRoles; k++) alive += p.role_commands[k];
    const auto share = [&](int k) {
      return to_fixed(
          alive > 0 ? static_cast<double>(p.role_commands[k]) / static_cast<double>(alive) : 0, 2);
    };
    int most = 1;
    for (int w = 1; w <= 8; w++)
      if (p.weapon_commands[w] > p.weapon_commands[most]) most = w;
    t.rows.push_back({p.name, o.teams[p.team].name, sb::aim_skill_name(p.skill),
                      to_fixed(p.frags, 0), std::to_string(p.deaths), std::to_string(p.shots),
                      std::to_string(p.held_fire), std::to_string(p.packs), share(1), share(2),
                      share(3), share(4), share(0), kWeapon[most]});
    lab.metric("team." + p.name + ".frags", p.frags, "count");
    lab.metric("team." + p.name + ".deaths", p.deaths, "count");
  }
  lab.table(t);
  // The reactions drawn per sighting (shooterbots/aim.hpp `draw_reaction`).
  gl::LabTable rt{
      "each player's reactions", {"player", "reaction", "sightings", "mean ms", "pre-aimed"}, {}};
  int64_t sightings = 0;
  double react_s = 0;
  for (const cn::TeamPlayer& p : r.players) {
    const double n = static_cast<double>(p.reactions);
    rt.rows.push_back({p.name, std::to_string(p.traits[sb::Trait::reaction]),
                       std::to_string(p.reactions), to_fixed(n > 0 ? p.react_s / n * 1000 : 0, 0),
                       to_fixed(n > 0 ? static_cast<double>(p.pre_aimed) / n : 0, 2)});
    sightings += p.reactions;
    react_s += p.react_s;
  }
  lab.table(rt);
  // Hit rates by weapon (games/q1/net/qw_hits.hpp): each player's, and each skill's against the
  // bands players of the three divisions reach.
  {
    gl::LabTable ht{"each player's hit rates", {"player", "aim"}, {}};
    for (int w = 0; w < cn::kHitWeapons; w++)
      ht.columns.push_back(cn::hit_weapon_name(static_cast<cn::HitWeapon>(w)));
    std::array<std::array<cn::HitCount, cn::kHitWeapons>, 3> by_skill{};
    const auto rate = [](const cn::HitCount& c) {
      return c.fired > 0
                 ? to_fixed(100.0 * static_cast<double>(c.hit) / static_cast<double>(c.fired), 0) +
                       "% of " + std::to_string(c.fired)
                 : std::string("-");
    };
    for (const cn::TeamPlayer& p : r.players) {
      std::vector<std::string> row{p.name, sb::aim_skill_name(p.skill)};
      for (int w = 0; w < cn::kHitWeapons; w++) row.push_back(rate(p.hits[static_cast<size_t>(w)]));
      ht.rows.push_back(row);
      const int k = static_cast<int>(p.skill) - 1;  // novice, average, expert
      if (k >= 0 && k < 3)
        for (int w = 0; w < cn::kHitWeapons; w++) {
          by_skill[static_cast<size_t>(k)][static_cast<size_t>(w)].fired +=
              p.hits[static_cast<size_t>(w)].fired;
          by_skill[static_cast<size_t>(k)][static_cast<size_t>(w)].hit +=
              p.hits[static_cast<size_t>(w)].hit;
        }
    }
    lab.table(ht);
    static const char* kSkill[3] = {"novice", "average", "expert"};
    for (int k = 0; k < 3; k++)
      for (int w = 0; w < cn::kHitWeapons; w++) {
        const cn::HitCount& c = by_skill[static_cast<size_t>(k)][static_cast<size_t>(w)];
        if (c.fired == 0) continue;
        std::string key = std::string("team.hits.") + kSkill[k] + "." +
                          cn::hit_weapon_name(static_cast<cn::HitWeapon>(w));
        for (char& ch : key)
          if (ch == ' ') ch = '-';
        lab.metric(key, 100.0 * static_cast<double>(c.hit) / static_cast<double>(c.fired), "%");
      }
  }
  {
    // Where the hitscan shots passed a moving target along his motion, by skill: + led too much.
    static const char* kSkillName[3] = {"novice", "average", "expert"};
    double sum[3] = {}, abs_sum[3] = {};
    int64_t n[3] = {};
    for (const cn::TeamPlayer& p : r.players) {
      const int k = p.skill == sb::AimSkill::novice ? 0 : p.skill == sb::AimSkill::expert ? 2 : 1;
      sum[k] += p.lead_sum;
      abs_sum[k] += p.lead_abs;
      n[k] += p.lead_n;
    }
    for (int k = 0; k < 3; k++) {
      if (n[k] == 0) continue;
      lab.metric(std::string("team.lead-miss.") + kSkillName[k], sum[k] / static_cast<double>(n[k]),
                 "units");
      lab.metric(std::string("team.lead-miss-abs.") + kSkillName[k],
                 abs_sum[k] / static_cast<double>(n[k]), "units");
    }
  }
  {
    // Of the time an enemy is in plain view: seen (in the cone), aimed at, still reacting.
    int64_t v = 0, seen = 0, aim = 0, react = 0;
    for (const cn::TeamPlayer& p : r.players) {
      v += p.in_view;
      seen += p.in_view_seen;
      aim += p.in_view_aiming;
      react += p.in_view_reacting;
    }
    const auto of = [&](int64_t k) {
      return v > 0 ? static_cast<double>(k) / static_cast<double>(v) : 0;
    };
    lab.metric("team.in-view.seen", of(seen), "share");
    lab.metric("team.in-view.aiming", of(aim), "share");
    lab.metric("team.in-view.reacting", of(react), "share");
    int64_t checks = 0, far = 0, off = 0, shots = 0;
    for (const cn::TeamPlayer& p : r.players) {
      checks += p.trigger_checks;
      far += p.trigger_far;
      off += p.trigger_off;
      shots += p.shots;
    }
    const auto per = [&](int64_t k) {
      return checks > 0 ? static_cast<double>(k) / static_cast<double>(checks) : 0;
    };
    lab.metric("team.trigger.fired", per(shots), "share");
    lab.metric("team.trigger.out-of-range", per(far), "share");
    lab.metric("team.trigger.view-off", per(off), "share");
    lab.metric("team.trigger.per-in-view",
               v > 0 ? static_cast<double>(checks) / (4.0 * static_cast<double>(v)) : 0, "share");
  }
  lab.metric("team.sightings", static_cast<double>(sightings), "count");
  lab.metric("team.reaction-mean-ms",
             sightings > 0 ? react_s / static_cast<double>(sightings) * 1000 : 0, "ms");
  gl::LabTable pt{
      "each player's legs",
      {"player", "travelled", "plans", "stuck", "lost", "waits", "barred", "dives", "given up",
       "dive s", "off graph", "walk", "wait", "arrived", "idle", "air", "hop"},
      {}};
  for (const cn::TeamPlayer& p : r.players) {
    int64_t live = 0;
    for (int k = 0; k < sb::kPilotModes; k++) live += p.pilot_modes[k];
    const auto share = [&](int k) {
      return to_fixed(
          live > 0 ? static_cast<double>(p.pilot_modes[k]) / static_cast<double>(live) : 0, 2);
    };
    pt.rows.push_back(
        {p.name, to_fixed(p.travelled, 0), std::to_string(p.plans), std::to_string(p.stuck),
         std::to_string(p.lost), std::to_string(p.waits), std::to_string(p.barred),
         std::to_string(p.dives), std::to_string(p.dives_given_up), to_fixed(p.dive_wet_s, 0),
         std::to_string(p.off_graph), share(1), share(5), share(8), share(0), share(4), share(9)});
  }
  lab.table(pt);
  {
    // The pilots' stuck and waits over every player: how often the legs failed the plan.
    int64_t stuck = 0, waits = 0;
    for (const cn::TeamPlayer& p : r.players) {
      stuck += p.stuck;
      waits += p.waits;
    }
    lab.metric("team.stuck", static_cast<double>(stuck), "count");
    lab.metric("team.waits", static_cast<double>(waits), "count");
  }
  gl::LabTable tt{
      "each team",
      {"team", "frags", "deaths", "quads taken", "rushes", "shots held", "callouts", "messages"},
      {}};
  for (int k = 0; k < 2; k++) {
    const cn::TeamTotals& tm = r.teams[k];
    tt.rows.push_back({o.teams[k].name, to_fixed(tm.frags, 0), std::to_string(tm.deaths),
                       std::to_string(tm.quad_pickups), std::to_string(tm.rushes),
                       std::to_string(tm.held_shots), std::to_string(tm.callouts),
                       std::to_string(tm.messages)});
    const std::string key = "team." + o.teams[k].name;
    lab.metric(key + ".frags", tm.frags, "count");
    lab.metric(key + ".quads", static_cast<double>(tm.quad_pickups), "count");
    lab.metric(key + ".messages", static_cast<double>(tm.messages), "count");
  }
  lab.table(tt);
  // What each player knew of the map's items, at the start, at the half and at the end.
  gl::LabTable kt{"each player's map: items known (recalled from anywhere)",
                  {"player", "knows the map as", "start", "half", "end", "of", "messages"},
                  {}};
  for (const cn::TeamPlayer& p : r.players) {
    const auto at = [&](size_t k) {
      return p.known.empty() ? 0 : p.known[std::min(k, p.known.size() - 1)];
    };
    kt.rows.push_back({p.name, bt::map_sense_name(bt::map_sense_of(p.skill)), std::to_string(at(0)),
                       std::to_string(at(p.known.size() / 2)), std::to_string(at(p.known.size())),
                       std::to_string(r.item_at.size()), std::to_string(p.said)});
  }
  lab.table(kt);
  gl::LabTable bt_{
      "the map's buttons: where, how, what each opens, and its door errands (every "
      "player's: begun, the door open, its time up, no way but through the door, "
      "gone round instead: `errandworth`)",
      {"#", "button at (x y z)", "how", "doors", "opens", "used from (x y z)", "begun", "open",
       "time up", "no way", "round"},
      {}};
  const auto xyz = [](sh::Vec3f a) {
    return to_fixed(a.x, 0) + " " + to_fixed(a.y, 0) + " " + to_fixed(a.z, 0);
  };
  for (const cn::TeamButton& b : r.buttons) {
    std::string opens;
    for (const std::string& n : b.opens) opens += (opens.empty() ? "" : ", ") + n;
    const size_t n = bt_.rows.size();
    bt_.rows.push_back({std::to_string(n), xyz(b.at), b.shoot ? "shoot" : "touch",
                        std::to_string(b.doors.size()), opens.empty() ? "(a way through)" : opens,
                        xyz(b.from), std::to_string(b.errands[0]), std::to_string(b.errands[1]),
                        std::to_string(b.errands[2]), std::to_string(b.errands[3]),
                        std::to_string(b.errands[4])});
    // A set's means by button (`team.errand.b<n>.*`), for the buttons with an errand.
    if (b.errands[0] + b.errands[4] > 0) {
      static const char* const kKinds[5] = {"begun", "open", "time-up", "no-way", "round"};
      for (size_t j = 0; j < 5; j++)
        lab.metric("team.errand.b" + std::to_string(n) + "." + kKinds[j],
                   static_cast<double>(b.errands[j]), "count");
    }
  }
  lab.table(bt_);
  lab.metric("team.buttons", static_cast<double>(r.buttons.size()), "count");
  gl::LabTable et{
      "each player's ears and area play",
      {"player", "ears", "sounds", "taken in", "items heard taken", "spawns heard", "spam rockets"},
      {}};
  int64_t heard_taken = 0, spawns = 0, sounds = 0, heard = 0;
  for (const cn::TeamPlayer& p : r.players) {
    et.rows.push_back({p.name, bt::map_sense_name(bt::map_sense_of(p.skill)),
                       std::to_string(p.sounds), std::to_string(p.heard),
                       std::to_string(p.heard_taken), std::to_string(p.heard_spawns),
                       std::to_string(p.spam_shots)});
    heard_taken += p.heard_taken;
    spawns += p.heard_spawns;
    sounds += p.sounds;
    heard += p.heard;
  }
  lab.table(et);
  gl::LabTable tt_{
      "each player's temperament",
      {"player", "temperament", "aim", "frags", "deaths", "outmatched s", "after sounds s"},
      {}};
  for (const cn::TeamPlayer& p : r.players) {
    tt_.rows.push_back({p.name, sb::temper_name(p.temper), sb::aim_skill_name(p.skill),
                        to_fixed(p.frags, 0), std::to_string(p.deaths),
                        to_fixed(static_cast<double>(p.outmatched) * bt::kPilotMsec / 1000, 0),
                        to_fixed(static_cast<double>(p.sound_chases) * bt::kPilotMsec / 1000, 0)});
  }
  lab.table(tt_);
  gl::LabTable traits_table{
      "each player's traits (1 to 10; shooterbots/traits.hpp)", {"player"}, {}};
  for (size_t i = 0; i < sb::kTraits; i++)
    traits_table.columns.push_back(sb::trait_name(static_cast<sb::Trait>(i)));
  for (const cn::TeamPlayer& p : r.players) {
    std::vector<std::string> row{p.name};
    for (uint8_t v : p.traits.v) row.push_back(std::to_string(v));
    traits_table.rows.push_back(row);
  }
  lab.table(traits_table);
  // The features, when a player's are not his preset's (shooterbots/features.hpp).
  gl::LabTable feat_table{
      "each player's bot features (shooterbots/features.hpp)", {"player", "features"}, {}};
  for (const cn::TeamPlayer& p : r.players)
    if (p.features != sb::features_of(p.skill))
      feat_table.rows.push_back({p.name, sb::features_text(p.features)});
  if (!feat_table.rows.empty()) lab.table(feat_table);
  lab.metric("team.sounds-taken-in", static_cast<double>(heard), "count");
  lab.metric("team.sounds-missed", static_cast<double>(sounds - heard), "count");
  lab.metric("team.items-heard-taken", static_cast<double>(heard_taken), "count");
  lab.metric("team.spawns-heard", static_cast<double>(spawns), "count");
}

}  // namespace shooters_edge::labs::se_team
