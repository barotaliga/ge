// LAB `se-team`: does a team game of bots play like a team game? Two teams of four fighters
// (bot/q1/match.hpp: a client each over our server, the team's plan shooterbots/team.hpp) play the
// baseline mod with `teamplay 1` for `--minutes`, recorded as a multiview demo. By default on the
// fixture halls (kits/brush, a map written in code); `--basedir` with `--map` plays a map of a
// game folder's instead (the classic small team map is `e1m2` of the shareware pack).
//
// Pictured: the map from above (the nav graph's floor shaded by height) with every player's trail
// in his team's colour, the items and the two key areas; each player's role through the match as a
// strip (hold, rush, carry, free, dead); and each team's frags against time. The table gives each
// player's frags, deaths, shots, shots held for a teammate, backpacks, his share of time in each
// role and the weapon he held most; the teams' rows their totals, rushes and quads. The recording
// is attached (`match.mvd`); `--save` writes it to a path as well, packed as it is recorded when
// the path ends in `z` (`.mvdz`: q1/net/qw_record.hpp).
//
// ITEM CONTROL (`team.lying.<item>`): each key item's share of the time it lay on its spot, and of
// that time by what the bots made of it (bot/q1/match.hpp `kLyingWhy`): nobody alive believed it
// there, nobody wanted it, the one who wanted it was fighting, one on his way (far, within 400
// units, standing on it). People take the yellow armour within 4 s of its showing (se-people).
//
// THE SET (`--seeds=1-6`, `--variants=...`): the A/B a bot change is judged by, every variant on
// every seed in parallel and one table of means (team_set.cpp, `run_set`).
//
// ge:summary Lab: a recorded 4on4 of bots on teamplay: roles, key areas, frags by team, the MVD
// ge:keywords lab se-team team-game 4on4 teamplay roles hold rush carry quad key-area mvd record
// ge:keywords item-control lying untaken armour-control
// ge:skill shooter bots labs
// ge:test tests/shooters_edge_team_test.cpp
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "bot/brain/fighter.hpp"
#include "bot/brain/knowledge.hpp"
#include "bot/brain/team.hpp"
#include "bot/q1/match.hpp"
#include "bot/runs/pilot_run.hpp"
#include "brush/write.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "core/num_text.hpp"
#include "lab/lab.hpp"
#include "shooter/trace.hpp"
#include "shooterbots/hotspots.hpp"
#include "shooterbots/nav.hpp"
#include "shooterbots/where.hpp"
#include "shooters_edge/bots/bot_table.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/client/files.hpp"
#include "shooters_edge/client/game_adapter.hpp"
#include "shooters_edge/client/listen.hpp"
#include "shooters_edge/labs/move_study.hpp"
#include "shooters_edge/labs/team_report.hpp"
#include "shooters_edge/labs/team_set.hpp"
#include "shooters_edge/labs/team_watch.hpp"
#include "shooters_edge/labs/why_log.hpp"
#include "shooters_edge/q1/client/qw_adapter.hpp"
#include "shooters_edge/server/rules_runner.hpp"

namespace {

namespace gl = ge::lab;
namespace sh = ge::shooter;
namespace sb = ge::shooterbots;
namespace cn = shooters_edge::net;
namespace bt = shooters_edge::bots;
namespace cl = shooters_edge::client;
using ge::core::num::to_fixed;
using namespace shooters_edge::labs::se_team;

// A file this run writes (--trace, --why, --save) gets its folder made first: a set's paths name a
// folder a variant (`{variant}`) that nothing else creates.
void make_folder_for(const std::string& path) {
  std::error_code ec;
  const auto dir = std::filesystem::path(path).parent_path();
  if (!dir.empty()) std::filesystem::create_directories(dir, ec);
}

// The decision log written (`--why`): the bots' names, the deaths as entries beside the rest.
void write_why(gl::Lab& lab, shooters_edge::labs::WhyLog& log, const cn::TeamMatchReport& r) {
  for (size_t k = 0; k < r.players.size() && k < log.names.size(); k++)
    log.names[k] = r.players[k].name;
  std::vector<shooters_edge::labs::WhyEntry> deaths;
  for (const std::string& l : r.deaths) {
    // t, player, at, liquid, mode, link, ... (qw_team.cpp)
    std::vector<std::string> f;
    for (size_t i = 0, j; i <= l.size() && f.size() < 6; i = j + 1) {
      j = std::min(l.find('\t', i), l.size());
      f.push_back(l.substr(i, j - i));
    }
    if (f.size() < 6) continue;
    deaths.push_back({std::strtod(f[0].c_str(), nullptr), f[1], "death", "died", f[3], f[4],
                      std::nan(""), "at=" + f[2] + " link=" + f[5]});
  }
  make_folder_for(lab.arg("why"));
  if (!shooters_edge::labs::write_why_log(lab.arg("why"), log, deaths)) {
    lab.fail("se-team: cannot write --why=" + lab.arg("why"),
             "next: pass a path this user may write");
    return;
  }
  lab.note("se-team: the decision log is " + lab.arg("why") + " (" +
           std::to_string(log.entries.size() + deaths.size()) +
           " entries); read it with: labs se-why --file=" + lab.arg("why") +
           " --bot=<name> --at=<m:ss>");
}

void run(gl::Lab& lab) {
  const auto seed = static_cast<uint32_t>(lab.arg_num("seed"));
  const double minutes = lab.arg_num("minutes");
  const std::string basedir = lab.arg("basedir"), map_name = lab.arg("map");
  if (minutes <= 0) {
    lab.fail("se-team: --minutes must be over 0", "next: make lab LAB=se-team ARGS=--help");
    return;
  }
  std::string error;
  std::vector<uint8_t> bytes;
  std::string name = "halls";
  // A file read whole; false (the lab failed with the next step) when it does not open.
  const auto read_arg = [&](const std::string& path, const char* next, std::string& text) {
    std::FILE* in = std::fopen(path.c_str(), "rb");
    if (!in) lab.fail("se-team: cannot read " + path, std::string("next: pass ") + next);
    char buf[4096];
    for (size_t got = 0; in && (got = std::fread(buf, 1, sizeof buf, in)) > 0;)
      text.append(buf, got);
    if (in) std::fclose(in);
    return in != nullptr;
  };
  std::string text;
  ge::classic::Locs locs;  // the place names: --locs's file, else the game's (its adapter's)
  if (!lab.arg("locs").empty()) {
    if (!read_arg(lab.arg("locs"), "--locs=<a .loc file that exists>, or none", text)) return;
    if (ge::classic::parse_locs(text, locs) > 0) locs.from = lab.arg("locs");
  }
  ge::shooterbots::ViewBook view_book;  // where people look (--viewbook: the `viewbook` feature's)
  if (text.clear(); !lab.arg("viewbook").empty()) {
    if (!read_arg(lab.arg("viewbook"), "--viewbook=<a view book that exists>, or none", text))
      return;
    if (ge::shooterbots::parse_view_book(text, view_book) > 0) view_book.from = lab.arg("viewbook");
  }
  if (!basedir.empty()) {
    cl::SearchPath files;
    if (!cl::open_game_dir(basedir, lab.arg("game"), files, error)) {
      lab.fail(error, "Pass --basedir=<the folder that holds the game folder>. Skill: shooter.");
      return;
    }
    name = map_name.empty() ? "e1m2" : map_name;
    std::vector<uint8_t> store;
    const std::span<const uint8_t> f = cl::find_file(files, "maps/" + name + ".bsp", store);
    if (f.empty()) {
      lab.fail("se-team: no maps/" + name + ".bsp in the game folder",
               "Name a map the game folder holds (--map). Skill: shooter.");
      return;
    }
    bytes.assign(f.begin(), f.end());
    // The map's place names, when the game's files hold them (Quake's locs/<map>.loc).
    const cl::GameAdapter& game = cl::qw_adapter();
    if (locs.points.empty()) game.open_locations(game, files, name, locs);
  } else if (!ge::brush::write_bsp(ge::brush::sample_fixture(), ge::brush::Family::v29, &bytes,
                                   &error)) {
    lab.fail("se-team: the fixture halls: " + error, "next: run tests/brush_write_test.cpp");
    return;
  }
  ge::progs::Progs progs;
  if (!cl::baseline_progs(progs, error)) {
    lab.fail("se-team: the baseline mod: " + error,
             "next: run tests/shooters_edge_baseline_mod_test.cpp");
    return;
  }
  cn::TeamMatchOptions o;  // (--hotspots: a .hot file, or a folder of <map>.hot) the server's
  if (std::string hot = lab.arg("hotspots"); text.clear(), !hot.empty()) {
    if (std::filesystem::is_directory(hot)) hot += "/" + name + ".hot";
    if (!read_arg(hot, "--hotspots=<a .hot file or a folder holding <map>.hot>", text)) return;
    if (!ge::shooterbots::read_hotspots(text, o.hot, error))
      return lab.fail("se-team: " + hot + ": " + error, "next: secli hotspots build");
  }
  const In in = {{"map", name}, {"minutes", lab.arg("minutes")}, {"seed", lab.arg("seed")}};
  o.map = bytes;
  o.map_name = name;
  if (basedir.empty()) o.entities = cn::kTeamHallsEntities;
  o.locs = std::move(locs);
  o.view_book = std::move(view_book);
  o.progs = &progs;
  o.seed = seed;
  o.client_fed = lab.arg_num("client-fed") != 0;
  o.latency_ms = lab.arg_num("latency");
  o.antilag = lab.arg_num("antilag") != 0;
  o.deathmatch = static_cast<int>(lab.arg_num("deathmatch"));
  // A game's own map under Quake's own rules, as a server on its data plays it (the weapons stay in
  // mode 3; the arena's rules take them away for a time).
  if (!basedir.empty()) o.settings.emplace_back("localinfo rules q1");
  o.lead_lag = lab.arg_num("lead") != 0;
  {
    // A weapon drill: its name in the hit table, the mod's bit for it (qw_hits.hpp's order).
    const std::string drill = lab.arg("drill");
    const char* names[] = {"scattergun", "double", "spiker", "heavy", "grenades", "rockets", "arc"};
    for (int k = 0; k < 7; k++)
      if (drill == names[k]) o.drill = 1 << k;
    if (!drill.empty() && o.drill == 0) {
      lab.fail("se-team: no weapon " + drill + " to drill",
               "next: --drill=scattergun, double, spiker, heavy, grenades, rockets or arc.");
      return;
    }
  }
  // The players a side (`--size`): a 2on2 measured against people's 2on2 recordings, the first
  // so many of the side's skills.
  {
    const int size = static_cast<int>(lab.arg_num("size"));
    if (size < 1 || size > 4) {
      lab.fail("se-team: --size=" + lab.arg("size") + " is no team's size",
               "next: 1 to 4 players a side (4: a 4on4)");
      return;
    }
    for (cn::TeamSide& side : o.teams) side.skills.resize(static_cast<size_t>(size));
  }
  // The skills (`--skills`): one word for every player ("expert": people's level today, most
  // players being experts), or one a player, red's then blue's, comma separated.
  {
    const std::string list = lab.arg("skills");
    std::vector<sb::AimSkill> got;
    size_t at = 0;
    while (!list.empty() && at <= list.size()) {
      const size_t end = std::min(list.find(',', at), list.size());
      const std::string w = list.substr(at, end - at);
      bool found = false;
      for (const sb::AimSkill k : {sb::AimSkill::novice, sb::AimSkill::average,
                                   sb::AimSkill::expert, sb::AimSkill::perfect})
        if (w == sb::aim_skill_name(k)) got.push_back(k), found = true;
      if (!found) {
        lab.fail("se-team: --skills: '" + w + "' is no skill",
                 "next: novice, average, expert or perfect; one for all, or one a player");
        return;
      }
      at = end + 1;
    }
    if (got.size() == 1 || got.size() == o.teams[0].skills.size() + o.teams[1].skills.size()) {
      size_t k = 0;
      for (cn::TeamSide& side : o.teams)
        for (sb::AimSkill& sk : side.skills) sk = got.size() == 1 ? got[0] : got[k++];
    } else if (!got.empty()) {
      lab.fail("se-team: --skills names " + std::to_string(got.size()) + " skills",
               "next: one for every player, or one a player (red's then blue's)");
      return;
    }
  }
  // The temperaments, red's then blue's, a letter or a word each (a, b, c), comma separated.
  {
    const std::string list = lab.arg("tempers");
    size_t at = 0, k = 0;
    while (!list.empty() && at <= list.size()) {
      const size_t end = std::min(list.find(',', at), list.size());
      sb::Temper tp;
      if (!sb::temper_of(std::string_view(list).substr(at, end - at), tp)) {
        lab.fail("se-team: --tempers: '" + list.substr(at, end - at) + "' is no temperament",
                 "next: aggressive, balanced or coward (a, b or c), one a player, red's first");
        return;
      }
      cn::TeamSide& side = o.teams[k < o.teams[0].skills.size() ? 0 : 1];
      side.tempers.push_back(tp);
      k++;
      at = end + 1;
    }
  }
  // The traits over each player's preset, red's then blue's, comma separated, each its changes
  // joined by '/' ("aim_rl=9/timing=3"; empty: the preset).
  {
    const std::string& list = lab.arg("traits");
    size_t at = 0, k = 0;
    while (!list.empty() && at <= list.size()) {
      const size_t end = std::min(list.find(',', at), list.size());
      cn::TeamSide& side = o.teams[k < o.teams[0].skills.size() ? 0 : 1];
      side.traits.push_back(list.substr(at, end - at));
      k++;
      at = end + 1;
    }
  }
  // The bots' features (shooterbots/features.hpp): every player's, then red's and blue's over them.
  for (int k = 0; k < 2; k++) {
    o.teams[k].features = lab.arg("features");
    const std::string& own = lab.arg(k == 0 ? "features-red" : "features-blue");
    if (!own.empty()) o.teams[k].features += "," + own;
  }
  // A trained where head for a side (`--where-red`, `--where-blue`; shooterbots/where.hpp).
  for (int k = 0; k < 2; k++)
    if (const std::string path = lab.arg(k == 0 ? "where-red" : "where-blue"); !path.empty()) {
      std::string why;
      o.teams[k].where = sb::where_net_load(path, why);
      if (!o.teams[k].where) {
        lab.fail("se-team: " + why, "next: pass a .genet that train/where_train.py wrote");
        return;
      }
    }
  const std::string save = lab.arg("save");
  o.packed = save.ends_with("z");  // a `.mvdz`: recorded packed as it goes
  // EVERY COMMAND OF EVERY BOT, watched: the hop measured by skill (below, `team.hop.*`), and THE
  // TRACE (`--trace=<file>`): a TSV row per bot every `--trace-every` commands: where it is, how
  // fast, what it means to do and what its pilot did and why, the view and what turned it (the
  // calm view's `glance` and `sound` swipes named apart), the keys sent and the velocity, the
  // heading the pilot's wish runs along (`walk`) and the calm view's target (`look`), and what the
  // feet did with the aim (`press`: footwork.hpp's note), and the heading the air steers for
  // (`way`: a hop's aim, a walk's target in the air), which piece of the fighter last changed the
  // move's keys (`keys`: fighter.hpp `keys_by`), whether the launcher is in hand and ready
  // (`rl`) and the side the hop's pilot holds (`hside`: 1 the right key, turning clockwise; -1
  // the left; 0 none) and why it last swapped (`hswap`: aim, swing, wall, land; pilot.hpp
  // `side_why`), why the hop last ended (`hend`: end, slow, room, restretch, plan, off;
  // `hop_end_why`; "end/goal": what the stretch ended at, `hop_end_at`), and how much tighter than
  // the air can turn the hop's way ahead runs (`tight`: past 1 too tight; pilot.hpp `hop_tight`),
  // what the hop's wall check saw (`arcm`, `arco`: the held and the other side's arcs clear, s),
  // and
  // the key spot offered to the calm view to glance at (`iglance`: its label; `itemglance`), the
  // weapon up and the finger with the launcher carried (`weapon`, `finger`; 18b).
  // Both this run's own: a set (--seeds) runs several matches at once.
  std::ofstream trace;
  Watch watch;
  watch.doing_on = !lab.arg("flights").empty();
  if (watch.doing_on) make_folder_for(lab.arg("flights"));
  if (!lab.arg("trace").empty()) {
    make_folder_for(lab.arg("trace"));
    trace.open(lab.arg("trace"));
    if (!trace) {
      lab.fail("se-team: cannot write --trace=" + lab.arg("trace"),
               "next: pass a path this user may write");
      return;
    }
    trace << "t\tbot\tx\ty\tz\tspeed\thealth\tmode\tgoal\tgoal_node\tunlocking\tpilot\tlink"
             "\tscript_"
             "step\tbecause\tyaw\tpitch\tview\tforward\tside\tvx\tvy\twalk\tlook\tpress\tk\tnext_"
             "x\tnext_y\twish_f\twish_s\tkey_set\tlink2\tnext_wet\trecipe\tground\tjump\tway"
             "\ttarget\ttx\tty\ttvx\ttvy\tface\tvis\tgoal_seen\tgoal_real\tarmour\tfetch\tmover_up"
             "\twater\tliquid\tbrink\ttrap\tmate0\tkeys\trl\thside\thswap\thend\ttight\tarcm\tarco"
             "\trole\tclaim\tcdue\tcreal\tcdist\tglabel\tpdue\tpreal\tptimed\tiglance"
             "\tweapon\tfinger\n";
    watch.out = &trace;
    watch.every = std::max(1, static_cast<int>(lab.arg_num("trace-every")));
  }
  // THE DECISION LOG (`--why=<file>`, labs/why_log.hpp): every fighter's decisions recorded, kept
  // when they change, with the speed lost to walls and players and the deaths, on the
  // recording's clock; written at the match's end, read with the se-why lab.
  shooters_edge::labs::WhyLog why_log;
  if (!lab.arg("why").empty()) {
    o.why = &why_log.why;
    watch.log = &why_log;
  }
  o.on_command_ctx = &watch;
  o.on_command = [](void* ctx, int k, const shooters_edge::bots::Fighter& f,
                    const ge::shooterbots::BotView& w, const sh::MoveCmd& cmd) {
    Watch& tr = *static_cast<Watch*>(ctx);
    if (k < 0 || k >= 64) return;
    // The fighter's own entity is its slot's (not the client's player number).
    const auto& e = w.world.entities[static_cast<size_t>(f.slot) + 1];
    const sb::Pilot& p = f.bot.pilot.pilot;
    const float sp = std::sqrt(e.velocity.x * e.velocity.x + e.velocity.y * e.velocity.y);
    watch_hop(tr, k, f.skill, e.health > 0, p.mode == sb::PilotMode::hop, p.because, sp);
    watch_still(tr, f, p, sp, e.origin.x, e.origin.y, e.origin.z - 24);
    const auto i = static_cast<size_t>(k);
    const bool bumped = e.health > 0 && tr.moved[i] && tr.last_speed[i] - sp >= 120;
    const char* by = !bumped ? ""
                     : e.health < tr.last_health[i]
                         ? "hit"
                         : bump_by(w.sv, f.slot + 1, e.origin, tr.last_vel[i]);
    if (tr.log != nullptr)
      tr.log->take(k, w.sv.time, sp, sb::pilot_mode_name(p.mode), link_of(p), e.origin.x,
                   e.origin.y, e.origin.z - 24, by);
    // A look's view by who set it (watch, held, unlock, poke, lob, spam, spamshow).
    const bool by_look = f.bot.view_by != nullptr && f.bot.look_by != nullptr &&
                         std::string_view(f.bot.view_by) == "look";
    watch_view(tr, k, w.sv.time, cmd.angles, by_look ? f.bot.look_by : f.bot.view_by, e.velocity,
               e.health > 0);
    if (e.health > 0 && f.team != nullptr && (tr.count[static_cast<size_t>(k)] & 3) == 0) {
      // se-people's FACING rule, on the server's truth.
      const sh::Vec3f eye{e.origin.x, e.origin.y, e.origin.z + 22};
      const sh::ViewAxes ax = sh::angle_vectors({cmd.angles.x, cmd.angles.y, 0});
      const sh::Vec3f wide = sh::angle_vectors({0, 60.f, 0}).forward;
      const sh::Vec3f high = sh::angle_vectors({0, 44.25f, 0}).forward;
      bool seen = false, faced = false;
      uint64_t clear_now = 0;
      float near_d2 = 1e30f;
      std::string near_key;
      for (size_t j = 1; j < w.world.entities.size() && j <= 32; j++) {
        const int sl = static_cast<int>(j) - 1;
        if (sl == f.slot || !w.world.clients[static_cast<size_t>(sl)].active ||
            (f.team->friends >> sl & 1u) != 0)
          continue;
        const auto& foe = w.world.entities[j];
        if (foe.health <= 0) continue;
        const sh::Vec3f head{foe.origin.x, foe.origin.y, foe.origin.z + 22};
        const sh::Vec3f h = head - eye;
        if (sh::dot(h, h) > 4096.f * 4096.f) continue;
        const auto clear = [&](sh::Vec3f to) {
          return sh::trace_move(w.sv, eye, {}, {}, to, sh::kTraceNoMonsters, -1).fraction >= 1;
        };
        if (!clear(head) && !clear(foe.origin)) continue;
        seen = true;
        clear_now |= uint64_t{1} << sl;
        const float ahead = sh::dot(ax.forward, h);
        const bool on = ahead > 0 && std::fabs(sh::dot(ax.right, h)) * wide.x <= ahead * wide.y &&
                        std::fabs(sh::dot(ax.up, h)) * high.x <= ahead * high.y;
        if ((tr.clear_was[static_cast<size_t>(k)] >> sl & 1u) == 0) {
          auto& row = tr.appear[std::string(shooters_edge::bots::fight_mode_name(f.mode)) + "." +
                                f.bot.view_by];
          row[0]++;
          row[1] += on ? 1 : 0;
          // Roaming: where he appears against the way the bot moves (at a walk or more).
          const float vs = std::sqrt(e.velocity.x * e.velocity.x + e.velocity.y * e.velocity.y);
          const float hf = std::sqrt(h.x * h.x + h.y * h.y);
          if (f.mode == shooters_edge::bots::FightMode::roam && vs > 100 && hf > 1) {
            const float c = (e.velocity.x * h.x + e.velocity.y * h.y) / (vs * hf);
            const char* by_way = c > 0.5f ? "ahead" : c > -0.5f ? "beside" : "behind";
            // Steep: more than 40 degrees over or under the eye; else, the view's yaw off the
            // velocity's (under 30 degrees: "on").
            const float vy = static_cast<float>(ge::core::libm::atan2(e.velocity.y, e.velocity.x) *
                                                (180.0 / ge::core::kPi));
            float off = cmd.angles.y - vy;
            while (off > 180) off -= 360;
            while (off < -180) off += 360;
            const char* how = std::fabs(h.z) > 0.84f * hf ? ".steep"
                              : std::fabs(off) < 30       ? ".view-on-way"
                                                          : ".view-off-way";
            auto& wrow = tr.appear_way[std::string("way.") + by_way + "." + f.bot.view_by + how];
            wrow[0]++;
            wrow[1] += on ? 1 : 0;
          }
        }
        faced = faced || on;
        if (on) continue;
        if (!faced && sh::dot(h, h) < near_d2) {
          near_d2 = sh::dot(h, h);
          const float flat = std::sqrt(h.x * h.x + h.y * h.y);
          const float cosf_ = flat > 1 ? (ax.forward.x * h.x + ax.forward.y * h.y) /
                                             (flat * std::sqrt(ax.forward.x * ax.forward.x +
                                                               ax.forward.y * ax.forward.y))
                                       : 1.f;
          const char* where = cosf_ > 0.5f ? "over-under" : cosf_ > -0.5f ? "beside" : "behind";
          const float d = std::sqrt(sh::dot(h, h));
          const char* far = d < 500 ? "near" : d < 1500 ? "mid" : "far";
          const sh::ViewAxes his = sh::angle_vectors({foe.view_angles.x, foe.view_angles.y, 0});
          const sh::Vec3f back = eye - head;
          const float his_ahead = sh::dot(his.forward, back);
          const bool at_me =
              his_ahead > 0 && std::fabs(sh::dot(his.right, back)) * wide.x <= his_ahead * wide.y;
          // What the bot knows of him: seen within 2 s, heard within 1 s, or nothing.
          const char* known = ".unknown";
          for (const sb::Contact& ct : f.bot.senses.contacts) {
            if (ct.ent != static_cast<int32_t>(j)) continue;
            if (ge::ai::known(ct.seen) && ge::ai::age(ct.seen, w.sv.time) <= 2)
              known = ".seen";
            else if (ge::ai::known(ct.heard) && ge::ai::age(ct.heard, w.sv.time) <= 1)
              known = ".heard";
          }
          near_key = std::string(where) + "." + far + (at_me ? ".coming" : ".unaware") + known;
        }
      }
      tr.clear_was[static_cast<size_t>(k)] = clear_now;
      if (seen && !faced && !near_key.empty()) tr.facing_off[near_key]++;
      if (seen) {
        auto& row = tr.facing[std::string(shooters_edge::bots::fight_mode_name(f.mode)) + "." +
                              f.bot.view_by];
        row[0]++;
        row[1] += faced ? 1 : 0;
      }
    }
    if (e.health > 0) {
      tr.alive_commands++;
      const size_t side = f.team != nullptr && f.team->name == "blue" ? 1 : 0;
      tr.side_alive[side]++;
      if (bumped && std::string_view(by) == "wall") tr.side_wall[side]++;
      if (bumped && std::string_view(by) == "player") tr.side_player[side]++;
      if (bumped) {
        tr.bumps++;
        if (sp < 100) tr.hard_bumps++;
        tr.bumps_by_mode[sb::pilot_mode_name(p.mode)]++;
        tr.bumps_by[by]++;
        const auto cell = [](float v, int g) {
          return static_cast<int>(std::lround(v / static_cast<float>(g))) * g;
        };
        tr.bump_spots[{cell(e.origin.x, 64), cell(e.origin.y, 64), cell(e.origin.z - 24, 32), by,
                       sb::pilot_mode_name(p.mode)}]++;
      }
    }
    const bool ground = (e.flags & sh::kFlagOnGround) != 0;
    if (e.health > 0 && ground && tr.turn_ground[i] && sp >= 200 && tr.last_speed[i] >= 200) {
      const double dt = w.sv.time - tr.turn_t[i];
      const auto deg = [](double y, double x) {
        return ge::core::libm::atan2(y, x) * (180.0 / ge::core::kPi);
      };
      const auto wrap180 = [](double a) {
        while (a > 180) a -= 360;
        while (a < -180) a += 360;
        return a;
      };
      const double hd = deg(e.velocity.y, e.velocity.x);
      const double off = wrap180(cmd.angles.y - hd);
      tr.run_frames++;
      tr.run_on += std::fabs(off) < 15 ? 1 : 0;
      if (dt > 0 && dt <= 0.12) {
        const double turn = wrap180(hd - deg(tr.last_vel[i].y, tr.last_vel[i].x)) / dt;
        if (std::fabs(turn) > 90) {
          const double lead = turn > 0 ? off : -off;
          tr.turn_lead.push_back(static_cast<float>(lead));
          auto& row = tr.turn_by[f.bot.view_by != nullptr ? f.bot.view_by : "none"];
          row[0]++;
          row[1] += lead < -40 ? 1 : 0;
        }
      }
    }
    tr.turn_t[i] = w.sv.time;
    tr.turn_ground[i] = e.health > 0 && ground;
    tr.last_speed[i] = sp;
    tr.last_vel[i] = {e.velocity.x, e.velocity.y, 0};
    tr.last_health[i] = e.health;
    tr.moved[i] = e.health > 0;
    auto& ml = tr.modes[static_cast<size_t>(k)];
    const char* mode = sb::pilot_mode_name(p.mode);
    if (ml.empty() || ml.back().second != mode) ml.push_back({w.sv.time, mode});
    if (tr.doing_on) {
      auto& dl = tr.doing[static_cast<size_t>(k)];
      const Watch::Doing d{
          w.sv.time,
          link_of(p),
          p.because,
          f.goal_item >= 0 && static_cast<size_t>(f.goal_item) < f.items.size()
              ? shooters_edge::bots::item_call(f.items[static_cast<size_t>(f.goal_item)])
              : "-",
          f.press_note,
          p.hop_tight <= 0  ? "-"
          : p.hop_tight > 1 ? "tight"
                            : "ok",
          p.hop_end_why,
          p.hop_end_at};
      if (dl.empty() || dl.back().link != d.link || dl.back().because != d.because ||
          dl.back().goal != d.goal || dl.back().press != d.press || dl.back().tight != d.tight ||
          dl.back().hend != d.hend || dl.back().hend_at != d.hend_at)
        dl.push_back(d);
    }
    tr.t_last = std::max(tr.t_last, w.sv.time);
    if (tr.out == nullptr || (tr.count[static_cast<size_t>(k)]++ % tr.every) != 0) return;
    std::ofstream& out = *tr.out;
    const char* link = link_of(p);
    const char* goal =
        f.goal_item >= 0 && static_cast<size_t>(f.goal_item) < f.items.size()
            ? shooters_edge::bots::item_call(f.items[static_cast<size_t>(f.goal_item)])
            : "-";
    out << to_fixed(w.sv.time, 2) << '\t' << k << '\t' << to_fixed(e.origin.x, 0) << '\t'
        << to_fixed(e.origin.y, 0) << '\t' << to_fixed(e.origin.z - 24, 0) << '\t'
        << to_fixed(sp, 0) << '\t' << to_fixed(e.health, 0) << '\t'
        << shooters_edge::bots::fight_mode_name(f.mode) << '\t' << goal << '\t' << f.goal_node
        << '\t' << (f.unlocking ? 1 : 0) << '\t' << sb::pilot_mode_name(p.mode) << '\t' << link
        << (link_brink(p) != 0 ? std::string(1, link_brink(p)) : std::string()) << '\t'
        << p.script_step << '\t' << p.because << '\t' << to_fixed(cmd.angles.y, 2) << '\t'
        << to_fixed(cmd.angles.x, 2) << '\t' << f.bot.view_by << '\t' << cmd.forward << '\t'
        << cmd.side << '\t' << to_fixed(e.velocity.x, 0) << '\t' << to_fixed(e.velocity.y, 0)
        << '\t' << to_fixed(f.bot.walk_yaw, 1) << '\t' << to_fixed(f.bot.look_yaw, 1) << '\t'
        << f.press_note << '\t' << p.k << '\t';
    // The route's next node (where the pilot heads), '-' with no route.
    if (p.g != nullptr && p.k + 1 < p.route.size()) {
      const sh::Vec3f nx = p.g->nodes[static_cast<size_t>(p.route[p.k + 1])].origin;
      out << to_fixed(nx.x, 0) << '\t' << to_fixed(nx.y, 0) << '\t';
    } else {
      out << "-\t-\t";
    }
    out << to_fixed(f.keys.wish_forward, 0) << '\t' << to_fixed(f.keys.wish_side, 0) << '\t'
        << f.keys.set << '\t' << link2_of(p) << '\t'
        << (p.g != nullptr && p.k + 1 < p.route.size() &&
                    p.g->nodes[static_cast<size_t>(p.route[p.k + 1])].wet
                ? 1
                : 0)
        << '\t' << p.recipe_note << '\t' << ((e.flags & sh::kFlagOnGround) != 0 ? 1 : 0) << '\t'
        << ((cmd.buttons & sh::kButtonJump) != 0 ? 1 : 0) << '\t';
    // The heading the air steers for: a hop's aim, a walk's target in the air (`airwalk`).
    if (p.mode == sb::PilotMode::hop)
      out << to_fixed(p.hop_aim_yaw, 1) << '\t';
    else if (p.walk_air)
      out << to_fixed(p.walk_air_yaw, 1) << '\t';
    else
      out << "-\t";
    // Who the aim is on, where he is and how he moves ('-' with no aim): a fight's way read
    // against him (is he chasing?).
    const int32_t tg = f.bot.aiming ? f.bot.target : -1;
    if (tg >= 1 && static_cast<size_t>(tg) < w.world.entities.size()) {
      const auto& te = w.world.entities[static_cast<size_t>(tg)];
      out << tg << '\t' << to_fixed(te.origin.x, 0) << '\t' << to_fixed(te.origin.y, 0) << '\t'
          << to_fixed(te.velocity.x, 0) << '\t' << to_fixed(te.velocity.y, 0) << '\t';
    } else {
      out << "-\t-\t-\t-\t-\t";
    }
    // (`fightway`) the route's back key let go: stood and dodged
    out << (std::string_view(f.press_note) == "stand" ? 1 : 0) << '\t';
    int vis = -1;  // the aimed contact in sight (1), lost (0); -1 with no aim
    for (const sb::Contact& ct : f.bot.senses.contacts)
      if (tg >= 1 && ct.ent == tg) vis = ct.visible ? 1 : 0;
    out << vis << '\t';
    // The goal item there as the fighter believes it, and as it is (-1: no item goal).
    if (f.goal_item >= 0 && static_cast<size_t>(f.goal_item) < f.items.size()) {
      const auto& it = f.items[static_cast<size_t>(f.goal_item)];
      const sh::Edict* ie = it.ent >= 0 ? &w.sv.edicts[static_cast<size_t>(it.ent)] : nullptr;
      const bool real =
          ie != nullptr && !ie->free && ie->modelindex > 0 && ie->solid != sh::kSolidNot;
      out << (it.present ? 1 : 0) << '\t' << (real ? 1 : 0) << '\t';
    } else {
      out << "-1\t-1\t";
    }
    // Its armour's protection (type times value), the rules' numbers.
    const auto& num = w.world.clients[static_cast<size_t>(f.slot)].numbers;
    out << to_fixed(num.armour_type * num.armour, 0) << '\t' << f.mind.fetch << '\t';
    // The ridden mover of the link walked or the next (its height off its rest, as last seen;
    // '-' with none): a wait read against the lift's place.
    {
      float up = 1e9f;
      for (size_t q = p.k; p.g != nullptr && q + 1 < p.route.size() && q < p.k + 2; q++) {
        const sb::NavNode& na = p.g->nodes[static_cast<size_t>(p.route[q])];
        for (int32_t j = 0; j < na.links && up > 1e8f; j++) {
          const sb::NavLink& l =
              p.g->links[static_cast<size_t>(na.first_link) + static_cast<size_t>(j)];
          if (l.to != p.route[q + 1] || l.mover < 0) continue;
          for (const sb::NavMover& m : p.g->movers)
            if (m.ent == l.mover)
              for (const auto& v : p.movers_seen)
                if (v.ent == l.mover) up = v.z - m.absmin.z;
        }
      }
      if (up > 1e8f)
        out << "-";
      else
        out << to_fixed(up, 0);
    }
    // How deep it stands in a liquid (0 dry .. 3 under) and which (the contents number: -3
    // water, -4 slime, -5 lava; 0 dry): a death in lava told from one in a fight.
    // (the map's contents a little above the feet: the server keeps no liquid's kind for a player)
    const int liquid =
        e.waterlevel > 0 ? sh::world_contents(w.sv, {e.origin.x, e.origin.y, e.origin.z - 23}) : 0;
    // The floor trap: the one being pressed (-1 none), whether a trap's floor is away (`/1`), and
    // `/f<node>` while running off its floor to that node (`trapflee`).
    bool away = false;
    for (const auto& ft : f.floor_traps) away = away || ft.away;
    out << '\t' << e.waterlevel << '\t' << liquid << '\t' << f.brink_note << '\t' << f.trap_press
        << (away ? "/1" : "/0");
    if (f.trap_flee >= 0) out << "/f" << f.trap_exit;
    out << '\t' << ((f.bot.senses.friends & 1u) != 0 || f.slot == 0 ? 1 : 0) << '\t' << f.keys_by
        << '\t'                                // who wrote the move's keys (fighter.hpp `keys_by`)
        << (f.bot.pilot.rocket_ready ? 1 : 0)  // the rocket launcher in hand
        << '\t' << static_cast<int>(p.strafe_side)                // the hop's side (+1 right turn)
        << '\t' << (p.side_why[0] != 0 ? p.side_why : "-")        // why it last swapped
        << '\t' << (p.hop_end_why[0] != 0 ? p.hop_end_why : "-")  // why the hop last ended
        << (p.hop_end_at[0] != 0 ? "/" : "") << p.hop_end_at      // and at what
        << '\t' << (p.mode == sb::PilotMode::hop ? p.hop_tight : 0.f)  // too tight past 1
        << '\t' << p.arc_mine << '\t' << p.arc_other;                  // the wall check's arcs, s
    // Its role, the key item whose area it claimed (`claim`: its call, '-' none), the seconds
    // until that item is back as the fighter believes it (`cdue`, 0 there) and as the server
    // holds it (`creal`), and how far off it stands (`cdist`): a fight read against an item due.
    // Then the goal item's spot label (`glabel`).
    out << '\t' << shooters_edge::bots::role_name(f.role) << '\t';
    if (f.mind.claim >= 0 && static_cast<size_t>(f.mind.claim) < f.items.size()) {
      const auto& it = f.items[static_cast<size_t>(f.mind.claim)];
      const double due = it.present ? 0.0 : std::max(0.0, it.back_at - w.sv.time);
      double real = -1;
      if (it.ent >= 0) {
        const sh::Edict& ie = w.sv.edicts[static_cast<size_t>(it.ent)];
        const bool there = !ie.free && ie.modelindex > 0 && ie.solid != sh::kSolidNot;
        real = there ? 0.0 : std::max(0.0, static_cast<double>(ie.nextthink) - w.sv.time);
      }
      const float dx = it.at.x - e.origin.x, dy = it.at.y - e.origin.y;
      out << (it.call[0] != 0 ? it.call : it.name.c_str()) << '\t' << to_fixed(due, 1) << '\t'
          << to_fixed(real, 1) << '\t' << to_fixed(std::sqrt(dx * dx + dy * dy), 0) << '\t';
    } else {
      out << "-\t-\t-\t-\t";
    }
    // The goal item by its spot (`glabel`: a map with two of a kind told apart), '-' none.
    out << (f.goal_item >= 0 && static_cast<size_t>(f.goal_item) < f.items.size()
                ? f.items[static_cast<size_t>(f.goal_item)].label
                : std::string("-"))
        << '\t';
    // The map's first powerup (the quad, else the shield): the seconds until it is back as the
    // fighter believes it (`pdue`, 0 there; '-' never known) and as the server holds it (`preal`),
    // and whether the fighter's time for it is a timing (`ptimed` 1) or a guess (0).
    {
      const shooters_edge::bots::ItemSpot* pw = nullptr;
      for (const auto& it : f.items)
        if (pw == nullptr && (it.kind == shooters_edge::bots::ItemKind::quad ||
                              it.kind == shooters_edge::bots::ItemKind::pent))
          pw = &it;
      if (pw == nullptr) {
        out << "-\t-\t-\t";
      } else {
        double real = -1;
        if (pw->ent >= 0) {
          const sh::Edict& ie = w.sv.edicts[static_cast<size_t>(pw->ent)];
          const bool there = !ie.free && ie.modelindex > 0 && ie.solid != sh::kSolidNot;
          real = there ? 0.0 : std::max(0.0, static_cast<double>(ie.nextthink) - w.sv.time);
        }
        if (!pw->known && !pw->in_sight)
          out << "-";
        else
          out << to_fixed(pw->present ? 0.0 : pw->back_at - w.sv.time, 1);
        out << '\t' << to_fixed(real, 1) << '\t' << (pw->timed ? 1 : 0) << '\t';
      }
    }
    // (`itemglance`) the key spot offered to the calm view to glance at (its label), '-' none.
    {
      const shooters_edge::bots::ItemSpot* og = nullptr;
      if (f.bot.item_glance)
        for (const auto& it : f.items)
          if (og == nullptr && it.at.x == f.bot.item_glance_at.x &&
              it.at.y == f.bot.item_glance_at.y)
            og = &it;
      out << (og != nullptr ? og->label : std::string("-")) << '\t';
    }
    // (18b) the weapon up (`weapon`, its number) and the finger with the launcher carried
    // (`finger`: bots::kFingerWhyNames, '-' without it).
    {
      const int32_t fw = f.finger_last;
      out << f.held_number << '\t'
          << (fw >= 0 && fw < shooters_edge::bots::kFingerWhys
                  ? shooters_edge::bots::kFingerWhyNames[fw]
                  : "-")
          << '\n';
    }
  };
  o.frames = static_cast<int>(std::lround(minutes * 60 * 1000 / shooters_edge::bots::kPilotMsec));
  const cn::TeamMatchReport r = cn::run_team_match(o);
  if (!r.ok) {
    lab.fail("se-team: " + r.error, "next: run tests/shooters_edge_team_test.cpp");
    return;
  }
  hop_metrics(lab, watch);
  still_view_metrics(lab, watch);
  facing_metrics(lab, watch);
  flights_by_mode(lab, watch, r, basedir, lab.arg("game"), name, o.packed, lab.arg("flights"));
  if (watch.log != nullptr) write_why(lab, why_log, r);

  report_tables(lab, r, o);
  report_counts(lab, r, r.seconds);
  report_pictures(lab, r, o, name, in);

  if (!r.mvd.empty()) {
    lab.attach(o.packed ? "match.mvdz" : "match.mvd", r.mvd, gl::Det::deterministic);
    const std::string& out = save;
    if (!out.empty()) {
      make_folder_for(out);
      std::ofstream f(out, std::ios::binary);
      f.write(reinterpret_cast<const char*>(r.mvd.data()),
              static_cast<std::streamsize>(r.mvd.size()));
      lab.note(f ? "wrote " + out : "could not write " + out);
    }
  }
}

// One match, or a set when `--seeds`, `--variants` or `--judge` asks for one.
void run_entry(gl::Lab& lab) {
  if (!lab.arg("seeds").empty() || !lab.arg("variants").empty() || !lab.arg("judge").empty())
    run_set(lab, run);
  else
    run(lab);
}

const gl::LabSpec kSpec{
    "se-team",
    gl::LabKind::scenario,
    "game:shooters_edge",
    "bot/brain/team.hpp (the roles, the key areas, the quad's timer) through "
    "bot/q1/match.hpp: fighters on clients of our server, teamplay on the baseline mod",
    "bots",
    "Does a team game of bots play like a team game: does each team hold its key area, take the "
    "quad on its timer, leave items to the teammate who needs them and hold its fire for its "
    "own, and does the recording play back?",
    {
        {"minutes", "10", "the match's length"},
        {"seed", "1", "the mod's and the fighters' seed"},
        {"seeds", "",
         "a set: a match a seed (1-6, 1,3,5), in parallel, their means and the A/B table; empty: "
         "one match on --seed"},
        {"variants", "",
         "a set's variants, name:flags apart by ';' (\"on:--sides=1;off:--features=-hop\"): every "
         "seed played by each; {seed} and {variant} in a flag's value are replaced per run"},
        {"judge", "",
         "a bot change (+trial, as --features takes) judged over --seeds on each map of --map"},
        {"jobs", "0", "a set's matches at once (0: one a hardware thread)"},
        {"basedir", "", "a folder holding a game folder: play one of its maps"},
        {"game", ge::classic::content::kProfiles[0].base_dir.data(),
         "the game folder under --basedir"},
        {"map", "", "with --basedir: the map (e1m2 when empty)"},
        {"save", "", "also write the recording to this path (ending in z, .mvdz: packed)"},
        {"viewbook", "",
         "where people look on the map (shooterbots/view_book.hpp), for the `viewbook` feature"},
        {"hotspots", "", "the server's hot file (or a folder of <map>.hot) for `hotspam`"},
        {"locs", "",
         "the map's place names (a .loc file); else the game folder's locs/<map>.loc, else the "
         "items'"},
        {"tempers", "",
         "each player's temperament, red's then blue's, comma separated: aggressive, balanced or "
         "coward (a, b, c); missing: balanced"},
        {"traits", "",
         "each player's traits over his preset, red's then blue's, comma separated, each "
         "name=value joined by / (aim_rl=9/timing=3); empty: the preset"},
        {"features", "",
         "every bot's features over its skill's preset (shooterbots/features.hpp): +name, -name, "
         "all, none (plain), comma separated (-swimaim,+shortgoals); empty: the preset"},
        {"size", "4", "the players a side, 1 to 4 (2: a 2on2, as people's dm2 recordings)"},
        {"skills", "",
         "every player's skill (one word: expert, as most people are today) or one a player, red's "
         "then blue's (empty: each side expert, average, average, novice)"},
        {"features-red", "", "red's features over --features (the A/B by team: one side without)"},
        {"features-blue", "", "blue's features over --features"},
        {"trace", "",
         "a TSV of every bot's state each --trace-every commands (the bot plan's scripts)"},
        {"why", "",
         "write the bots' decision log here (labs/why_log.hpp; read it with the se-why lab)"},
        {"flights", "",
         "write every flight off the match's recording taking off at 380-460 u/s here (TSV: the "
         "bot, the takeoff's spot, heading and view, the gain, the crash's cause and spot, the "
         "pilot's mode, the view's writer, link, reason, goal and press note at the takeoff; "
         "in the air, the mode's first change with why a hop ended, and the view's writer)"},
        {"trace-every", "4", "--trace's row every this many commands of a bot (77 a second)"},
        {"where-red", "", "a trained where head (.genet) red's players claim key areas with"},
        {"where-blue", "", "the same for blue"},
        {"sides", "0",
         "1: each side's fight apart (damage, accuracy, sightings, what it did not see), as when "
         "the sides' features differ"},
        {"items", "key",
         "the items noted with the nearest a player came: key (the held armour, the quad) or all"},
        {"client-fed", "0",
         "1: every fighter reads only what its own client was sent (bot/q1/mirror.hpp), as "
         "it must on a server it cannot read"},
        {"latency", "0",
         "ms one way between every client and the server, jitter a tenth of it (50: a round trip "
         "of about 100 ms, a server across an ocean); 0: a LAN"},
        {"lead", "1", "0: the fighters do not lead their shots on the round trip (as on a LAN)"},
        {"antilag", "0", "1: the server rewinds hitscan to what the shooter saw, as KTX does"},
        {"deathmatch", "1", "the mode: 1 weapons go and come back, 3 they stay (a duel's)"},
        {"drill", "",
         "a weapon drill: every player holds only this weapon, its ammunition topped up "
         "(scattergun, double, spiker, heavy, grenades, rockets, arc); empty: a normal match"},
    },
    "--minutes=0.5",
    run_entry,
};
GE_LAB(kSpec);

}  // namespace
