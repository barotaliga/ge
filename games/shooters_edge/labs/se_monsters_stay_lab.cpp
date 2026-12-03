// LAB `se-monsters-stay`: do a campaign's monsters stay where the map puts them once play starts?
// Each map in `--maps` is started on the engine's own campaign rules at every skill in `--skills`
// and for every `cr_monsters` in `--monsters` (classic remix: `off` Quake's own, `q2` Quake II's in
// their places), and run for `--seconds`. Every monster is followed as it moves: one seen inside a
// wall or below the map, or taken out of the game while it lived, is named with its map, skill,
// class and spot. A spot inside a wall that Quake's own monster has too is the map's own (a wizard
// placed against a wall) and is only counted; one only the other game's has is the swap's fault.
//
// With the player unseen (`--unseen=1`, the default: notarget) the monsters stand still, and every
// one the map places for that skill is looked for at its spot: one that sank more than `--fall`
// units below it FELL, unless a door, lift or train is under the spot (a door made to start open
// carries them up when it closes). `--unseen=0 --fire=1` lets them hear his gun and hunt him
// instead; `--stand` puts him somewhere and `--watch` follows the monster nearest a spot.
//
// Needs the player's own installs (`--game=<folder>/id1`, `--remix=<folder holding baseq2>`); with
// none (the smoke run) it notes that and passes.
//
// ge:summary Lab: every campaign monster still at its spot after play starts, by map, skill, remix
// ge:keywords lab se-monsters-stay cr_monsters remix campaign monster-spot droptofloor fell gone
// ge:keywords spawn-order lift door monsters-placed skill-flags
// ge:skill shooter labs
// ge:test tests/shooters_edge_campaign_rules_test.cpp
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "brush/read.hpp"
#include "campaign_movers.hpp"
#include "lab/lab.hpp"
#include "shooter/trace.hpp"
#include "shooters_edge/client/listen.hpp"
#include "shooters_edge/client/remix.hpp"
#include "shooters_edge/profiles/remix_monsters.hpp"
#include "shooters_edge/q1/net/qw_game.hpp"
#include "shooters_edge/server/baseline_mod.hpp"
#include "shooters_edge/server/campaign.hpp"
#include "shooters_edge/server/qc_server.hpp"

namespace {

namespace gl = ge::lab;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;
namespace cl = shooters_edge::client;
namespace pf = shooters_edge::profiles;
namespace mv = shooters_edge::labs::mv;

std::vector<std::string> split(const std::string& text) {
  std::vector<std::string> out;
  size_t at = 0;
  while (at <= text.size()) {
    const size_t end = std::min(text.find(',', at), text.size());
    if (end > at) out.push_back(text.substr(at, end - at));
    at = end + 1;
  }
  return out;
}

// A monster the map places: its class, spot and whether it is sent on a path.
struct Placed {
  std::string cn;
  sh::Vec3f at{};
  bool walks = false;
};

// The monsters the map's entity text places at `skill` (the skill flags 256, 512 and 1024 leave
// one out on the easy, medium and hard skills; 2048 on none of them, a deathmatch-only one).
std::vector<Placed> placed(const std::string& text, int skill) {
  std::vector<Placed> out;
  std::vector<ge::brush::Entity> ents;
  std::string error;
  if (!ge::brush::parse_entities(text, &ents, &error)) return out;
  const int out_flag = skill <= 0 ? 256 : skill == 1 ? 512 : 1024;
  for (const ge::brush::Entity& e : ents) {
    const std::string& cn = e.get("classname");
    if (!pf::is_matched_monster(cn)) continue;
    const int flags = std::atoi(e.get("spawnflags").c_str());
    if ((flags & out_flag) != 0 || (flags & 2048) != 0) continue;
    Placed p;
    p.cn = cn;
    if (std::sscanf(e.get("origin").c_str(), "%f %f %f", &p.at.x, &p.at.y, &p.at.z) != 3) continue;
    p.walks = !e.get("target").empty();
    out.push_back(p);
  }
  return out;
}

struct Outcome {
  int placed = 0, standing = 0, fell = 0, gone = 0;
  std::vector<std::string> walls;  // the spots ("x y", by 16 units) of those seen inside a wall
  float deepest = 0;               // the most any monster sank below its spot
  std::vector<std::string> faults;
  std::vector<std::string> watch;  // the watched monster every half second
};

Outcome one_run(gl::Lab& lab, cl::SearchPath& files, cl::RemixFiles& remix,
                const ge::progs::Progs& progs, const std::string& map_name, int skill,
                const std::string& monsters) {
  Outcome o;
  std::string error;
  remix.monsters = monsters;
  cl::Listen l;
  cl::ListenOptions lo = shooters_edge::net::listen_options();
  lo.files = &files;
  lo.remix = &remix;
  lo.console.emplace_back("deathmatch 0");
  lo.console.emplace_back("coop 0");
  lo.console.emplace_back("skill " + std::to_string(skill));
  std::unique_ptr<cl::LoadedMap> map = cl::load_remixed_map(files, map_name, &remix, error);
  if (!map) {
    o.faults.push_back(map_name + ": " + error);
    return o;
  }
  const std::string text = map->spec.entities;
  if (!cl::listen_start(l, progs, std::move(map), lo, error)) {
    o.faults.push_back(map_name + ": " + error);
    return o;
  }
  sv::QcServer* s =
      l.campaign_host && l.campaign_host->server ? sv::qc_of(l.campaign_host->server) : nullptr;
  if (s == nullptr) {
    o.faults.push_back(map_name + ": no campaign rules run it");
    return o;
  }
  const ge::progs::Progs& running = l.progs != nullptr ? *l.progs : progs;
  mv::Fields f;
  f.classname = mv::field_of(running, "classname");
  const int flags = mv::field_of(running, "flags");
  const int frames = static_cast<int>(lab.arg_num("seconds") / sv::kCampaignStep);
  const bool unseen = lab.arg("unseen") == "1";
  sh::Vec3f stand{}, watch{};
  const bool stands =
      std::sscanf(lab.arg("stand").c_str(), "%f,%f,%f", &stand.x, &stand.y, &stand.z) == 3;
  const bool watches =
      std::sscanf(lab.arg("watch").c_str(), "%f,%f,%f", &watch.x, &watch.y, &watch.z) == 3;
  int watched = -1;
  const bool fires = lab.arg("fire") == "1";
  // Each monster followed as it moves: whether it was ever seen inside a wall or below the map,
  // and its last sight (a monster's edict freed while it lived is one taken out of the game).
  struct Seen {
    std::string cn;
    sh::Vec3f at{};
    bool alive = false, faulted = false;
  };
  std::vector<Seen> seen(size_t(s->sv.num_edicts) + 1024);
  // The world's lowest point (its first model's bounds; none read: no floor to fall below).
  const float floor_z =
      l.map && !l.map->bsp.map.models.empty() ? l.map->bsp.map.models[0].mins[2] : -1e9f;
  const std::string where_run = map_name + " skill " + std::to_string(skill) + " cr_monsters " +
                                (monsters.empty() ? "off" : monsters) + ": ";
  const auto follow = [&](double t) {
    for (int e = 2; e < s->sv.num_edicts && size_t(e) < seen.size(); e++) {
      const sh::Edict& ed = s->sv.edicts[size_t(e)];
      Seen& k = seen[size_t(e)];
      char b[200];
      if (ed.free) {
        if (k.alive && !k.faulted) {
          std::snprintf(b, sizeof b,
                        "%s last at (%.0f %.0f %.0f) was taken out of the game at %.1f s",
                        k.cn.c_str(), k.at.x, k.at.y, k.at.z, t);
          o.faults.push_back(where_run + b);
          o.gone++;
          k.faulted = true;
        }
        k.alive = false;
        continue;
      }
      const std::string cn = mv::string_at(*s, e, f.classname);
      if (!pf::is_matched_monster(cn)) {
        k.alive = false;
        continue;
      }
      k.cn = cn;
      k.at = {ed.origin.x, ed.origin.y, ed.origin.z};
      k.alive = ed.health > 0;
      if (!k.alive || k.faulted) continue;
      const bool below = ed.origin.z < floor_z;
      if (below || sh::test_entity_position(s->sv, e)) {
        std::snprintf(b, sizeof b, "%s at (%.0f %.0f %.0f) is %s at %.1f s", cn.c_str(),
                      ed.origin.x, ed.origin.y, ed.origin.z,
                      below ? "below the map" : "inside a wall", t);
        o.faults.push_back(where_run + b);
        if (below) {
          o.fell++;
        } else {
          std::snprintf(b, sizeof b, "%d %d", static_cast<int>(ed.origin.x) / 16,
                        static_cast<int>(ed.origin.y) / 16);
          o.walls.push_back(b);
        }
        k.faulted = true;
      }
    }
  };
  for (int i = 0; i < frames; i++) {
    if (unseen && flags >= 0) {  // the player unseen by them (FL_NOTARGET): none wakes
      auto* w = ge::progs::entity_field(s->q.vm, 1, flags);
      const auto bits = static_cast<int>(ge::progs::as_float(*w));
      *w = ge::progs::as_word(static_cast<float>(bits | 128));
    }
    if (stands && i == 0) {  // the player put where `--stand` says, once
      sh::Edict& me = s->sv.edicts[1];
      me.origin = {stand.x, stand.y, stand.z};
      me.velocity = {0, 0, 0};
      sh::link_edict(s->sv, 1, true);
    }
    if (watches && i == 0) {  // the monster nearest the watched spot as play starts
      float best = 1e9f;
      for (int e = 2; e < s->sv.num_edicts; e++) {
        const sh::Edict& ed = s->sv.edicts[size_t(e)];
        if (ed.free || !pf::is_matched_monster(mv::string_at(*s, e, f.classname))) continue;
        const float d = sh::length(sh::Vec3f{ed.origin.x, ed.origin.y, ed.origin.z} - watch);
        if (d < best) {
          best = d;
          watched = e;
        }
      }
    }
    if (watched > 0 && i % static_cast<int>(0.5 / sv::kCampaignStep) == 0) {
      const sh::Edict& ed = s->sv.edicts[size_t(watched)];
      char b[160];
      std::snprintf(b, sizeof b, "t=%.1f %s at (%.0f %.0f %.0f) health %.0f%s",
                    i * sv::kCampaignStep, mv::string_at(*s, watched, f.classname).c_str(),
                    ed.origin.x, ed.origin.y, ed.origin.z, ed.health, ed.free ? " FREED" : "");
      o.watch.push_back(b);
    }
    if (i % 18 == 1) follow(i * sv::kCampaignStep);
    sh::MoveCmd cmd;
    if (fires) cmd.buttons = sh::kButtonAttack;  // his gun heard all over the map
    cl::listen_frame(l, cmd);
    s = l.campaign_host && l.campaign_host->server ? sv::qc_of(l.campaign_host->server) : nullptr;
    if (s == nullptr) break;
  }
  if (s == nullptr) {
    o.faults.push_back(map_name + ": the campaign stopped while it ran");
    return o;
  }
  // The live monsters now.
  struct Live {
    std::string cn;
    sh::Vec3f at;
    bool on_mover = false;  // stands on a door, lift or train (the map's own rising floor)
    bool taken = false;
  };
  std::vector<Live> live;
  for (int e = 1; e < s->sv.num_edicts; e++) {
    const sh::Edict& ed = s->sv.edicts[size_t(e)];
    if (ed.free || ed.health <= 0) continue;
    const std::string cn = mv::string_at(*s, e, f.classname);
    if (pf::is_matched_monster(cn))
      live.push_back({cn, {ed.origin.x, ed.origin.y, ed.origin.z}, ed.groundentity > 0});
  }
  const std::vector<Placed> want = placed(text, skill);
  o.placed = static_cast<int>(want.size());
  o.standing = static_cast<int>(live.size());
  const auto spot = [&](const Placed& p) {
    char b[96];
    std::snprintf(b, sizeof b, "%s at (%.0f %.0f %.0f)", p.cn.c_str(), p.at.x, p.at.y, p.at.z);
    return std::string(b);
  };
  const std::string where = map_name + " skill " + std::to_string(skill) + " cr_monsters " +
                            (monsters.empty() ? "off" : monsters) + ": ";
  const float fall = static_cast<float>(lab.arg_num("fall"));
  const int model = mv::field_of(running, "model");
  for (const Placed& p : want) {
    if (p.walks || !unseen) continue;  // sent on a path, or free to hunt: followed, not placed
    // The class it stands as: the other game's in its place under cr_monsters.
    const std::string as = monsters.empty() ? p.cn : std::string(pf::monster_as(p.cn, monsters));
    Live* best = nullptr;
    float best_d = 0;
    for (Live& m : live) {
      if (m.taken || m.cn != as) continue;
      const float dx = m.at.x - p.at.x, dy = m.at.y - p.at.y;
      const float d = dx * dx + dy * dy;  // squared: compared only
      if (d < 256.0f * 256.0f && (best == nullptr || d < best_d)) {
        best = &m;
        best_d = d;
      }
    }
    if (best == nullptr) {  // awake and away (as many stand as were placed), or gone
      const bool away = o.standing >= o.placed;
      o.gone += away ? 0 : 1;
      o.faults.push_back(where + spot(p) +
                         (away ? " woke and walked off its spot (counted, not a fault)"
                               : " is GONE: no live one near its spot"));
      continue;
    }
    best->taken = true;
    const float sank = p.at.z - best->at.z;
    o.deepest = std::max(o.deepest, sank);
    // Over a door, lift or train (a brush model of its own): the map's own floor that moves, as a
    // door made to start open and rise with them (e1m3's zombies); it carries them, no fall.
    bool over_mover = best->on_mover;
    for (int e = 1; e < s->sv.num_edicts && !over_mover; e++) {
      const sh::Edict& ed = s->sv.edicts[size_t(e)];
      if (ed.free || mv::string_at(*s, e, model).rfind('*', 0) != 0 ||
          mv::string_at(*s, e, f.classname).rfind("trigger_", 0) == 0)
        continue;
      over_mover = p.at.x > ed.absmin.x && p.at.x < ed.absmax.x && p.at.y > ed.absmin.y &&
                   p.at.y < ed.absmax.y && ed.absmax.z <= p.at.z;
    }
    if (sank > fall && !over_mover) {
      o.fell++;
      o.faults.push_back(where + spot(p) + " FELL " + std::to_string(static_cast<int>(sank)) +
                         " units below it");
    }
  }
  if (unseen && o.standing < o.placed) {
    o.faults.push_back(where + std::to_string(o.placed) + " placed, " + std::to_string(o.standing) +
                       " standing");
    o.gone = std::max(o.gone, o.placed - o.standing);
  }
  return o;
}

void run(gl::Lab& lab) {
  const std::string game = lab.arg("game"), other = lab.arg("remix");
  if (game.empty() || other.empty()) {
    lab.note("no installs given (--game, --remix): nothing played; pass the player's own");
    lab.metric("monsters_stay.played", 0, "");
    return;
  }
  std::string error;
  cl::SearchPath files;
  const size_t cut = game.find_last_of('/');
  const std::string base = cut == std::string::npos ? "." : game.substr(0, cut);
  const std::string dir = cut == std::string::npos ? game : game.substr(cut + 1);
  if (!cl::open_game_dir(base, dir, files, error)) {
    lab.fail("se-monsters-stay: " + error, "next: pass --game=<folder>/id1");
    return;
  }
  cl::RemixState state;
  state.on = true;
  state.other = "q2";
  state.other_basedir = other;
  cl::RemixFiles remix;
  if (!cl::open_remix(remix, state, "q1", base, dir, error)) {
    lab.fail("se-monsters-stay: " + error, "next: pass --remix=<folder holding baseq2>");
    return;
  }
  ge::progs::Progs progs;
  if (!sv::own_mod("campaign", progs, error)) {
    lab.fail("se-monsters-stay: " + error, "next: run tests/shooters_edge_campaign_rules_test");
    return;
  }
  gl::LabTable t{
      "the monsters after play starts, by map, skill and cr_monsters",
      {"map", "skill", "cr_monsters", "placed", "standing", "fell", "gone", "walls", "deepest"},
      {}};
  int fell = 0, gone = 0, runs = 0, remix_walls = 0;
  // The spots Quake's own monsters stand inside a wall at (the map's own, kept as it is): one of
  // the other game's inside a wall at a spot not among them is the swap's fault (a bigger box).
  std::set<std::string> own_walls;
  std::vector<std::string> faults;
  for (const std::string& m : split(lab.arg("maps")))
    for (const std::string& sk : split(lab.arg("skills")))
      for (const std::string& mon : split(lab.arg("monsters"))) {
        Outcome o;
        try {
          o = one_run(lab, files, remix, progs, m, std::atoi(sk.c_str()), mon == "off" ? "" : mon);
        } catch (const std::exception& e) {
          o.faults.push_back(m + ": the game threw " + e.what());
        }
        runs++;
        fell += o.fell;
        gone += o.gone;
        int walls_here = 0;
        for (const std::string& w : o.walls) {
          std::string key = m;
          key += ' ';
          key += sk;
          key += ' ';
          key += w;
          if (mon == "off")
            own_walls.insert(key);
          else if (own_walls.count(key) == 0)
            walls_here++;
        }
        remix_walls += walls_here;
        std::string walls = std::to_string(o.walls.size());
        if (walls_here > 0) {
          walls += " (";
          walls += std::to_string(walls_here);
          walls += " new)";
        }
        t.rows.push_back({m, sk, mon, std::to_string(o.placed), std::to_string(o.standing),
                          std::to_string(o.fell), std::to_string(o.gone), walls,
                          std::to_string(static_cast<int>(o.deepest))});
        faults.insert(faults.end(), o.faults.begin(), o.faults.end());
        if (!o.watch.empty()) {
          std::string title = "the watched monster: ";
          title += m;
          title += " skill ";
          title += sk;
          title += " cr_monsters ";
          title += mon;
          gl::LabTable wt{title, {"when, where"}, {}};
          for (const std::string& w : o.watch) wt.rows.push_back({w});
          lab.table(wt);
        }
      }
  lab.table(t);
  gl::LabTable ft{"each monster not where the map put it", {"what"}, {}};
  for (const std::string& f : faults) ft.rows.push_back({f});
  if (!faults.empty()) lab.table(ft);
  lab.metric("monsters_stay.played", 1, "");
  lab.metric("monsters_stay.runs", runs, "count");
  lab.metric("monsters_stay.fell", fell, "count");
  lab.metric("monsters_stay.gone", gone, "count");
  lab.metric("monsters_stay.remix_walls", remix_walls, "count");
  if (fell + gone + remix_walls > 0)
    lab.fail("se-monsters-stay: " + std::to_string(fell) + " monster(s) fell, " +
                 std::to_string(gone) + " went missing and " + std::to_string(remix_walls) +
                 " of the other game's stand inside a wall where Quake's own do not (the second "
                 "table names each)",
             "next: read the first fault's map and spot in rules/campaign_ai.cpp's monster start");
}

const gl::LabSpec kSpec{
    "se-monsters-stay",
    gl::LabKind::scenario,
    "game:shooters_edge",
    "games/shooters_edge/rules (campaign_ai.cpp's monster start, campaign_q2_kinds.cpp)",
    "shooter",
    "Does every campaign monster stay at its spot once play starts, on every skill, with and "
    "without classic remix's monsters?",
    {
        {"game", "", "the played Quake's folder (<folder>/id1)"},
        {"remix", "", "the other full game's base folder (the one holding baseq2)"},
        {"maps", "e1m1,e1m2,e1m3,e1m4,e1m5,e1m6,e1m7,e2m1,e2m2,e2m3,e3m1,e4m1",
         "the maps, by comma"},
        {"skills", "0,1,2,3", "the skills, by comma"},
        {"monsters", "off,q2", "the cr_monsters values, by comma (off: Quake's own)"},
        {"seconds", "6", "how long each map runs before the monsters are looked for, s"},
        {"unseen", "1", "1: the player is unseen by the monsters (notarget); 0: seen"},
        {"stand", "", "where the player is put as play starts (x,y,z; empty: his start)"},
        {"watch", "", "a spot (x,y,z) whose nearest monster is followed every half second"},
        {"fire", "0", "1: the player holds his attack all along, his gun heard"},
        {"fall", "48", "units below its spot a monster may stand before it counts as fallen"},
    },
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
