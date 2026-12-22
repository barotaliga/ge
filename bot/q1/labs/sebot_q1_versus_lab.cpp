// LAB `sebot-q1-versus`: SEBOTS AGAINST A QUAKEWORLD MOD'S OWN BOTS. Our dedicated QuakeWorld
// server is opened on a simulated network on `--root`'s game folder with the mod folder `--mod`
// (its own `qwprogs.dat`, run as it is), its config lines read from `--cfg` in that folder and then
// from `--lines`, and the map loaded. A squad of sebots (`--sebots`, at `--skill`) joins as network
// clients, each over its own link of `--ping` ms there and back; the first of them presses the
// impulse that adds the mod's bots (`--add`) until `--rivals` of them are on the scoreboard, and
// the match is counted from there. The clock is stepped as fast as the machine allows.
//
// WHO IS WHO: a mod's bot is a scoreboard line the server's engine has no client for, so both
// sides' frags are read as a sebot's own client is sent them: every name but the squad's is a
// rival. `team.txt` beside the report is the squad's log: every obituary, and a line for each of
// the sebots' own deaths (where, its mode, its goal), so a lost match can be read back by cause.
//
// ge:summary Lab: sebots against a QuakeWorld mod's own bots on our server, headless and
// ge:summary faster than real time
// ge:keywords lab sebot q1 qw benchmark versus mod bots impulse addbot frags ping sebot-q1-versus
// ge:skill bots labs
// ge:test tests/shooters_edge_bot_team_test.cpp
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "ai/why.hpp"
#include "bot/brain/knowledge.hpp"
#include "bot/q1/squad_q1.hpp"
#include "bot/squad/team.hpp"
#include "core/libm/libm.hpp"
#include "core/num_text.hpp"
#include "lab/chart.hpp"
#include "lab/lab.hpp"
#include "net/sim_network.hpp"
#include "server/server.hpp"
#include "shooter/trace.hpp"
#include "shooters_edge/q1/net/qw_game.hpp"
#include "shooters_edge/q1/net/qw_game_internal.hpp"

namespace {

namespace fs = std::filesystem;
namespace gl = ge::lab;
namespace lm = ge::core::libm;
namespace gn = ge::net;
namespace gs = ge::server;
namespace cn = shooters_edge::net;
namespace sb = ge::shooterbots;
namespace sh = ge::shooter;

constexpr uint16_t kServerPort = 27500;
constexpr uint16_t kClientPort = 27001;

std::string fixed(double v, int places) { return ge::core::num::to_fixed(v, places); }

// A config's lines, comments and blank lines dropped.
std::vector<std::string> cfg_lines(const std::string& text, char by) {
  std::vector<std::string> out;
  for (size_t at = 0; at <= text.size();) {
    const size_t end = std::min(text.find(by, at), text.size());
    std::string line = text.substr(at, end - at);
    if (const size_t note = line.find("//"); note != std::string::npos) line.resize(note);
    while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t'))
      line.pop_back();
    if (const size_t first = line.find_first_not_of(" \t"); first != std::string::npos)
      out.push_back(line.substr(first));
    at = end + 1;
  }
  return out;
}

// The scoreboard as a sebot's client has it: the squad's frags, the rivals' frags and how many
// rivals there are.
struct Score {
  int ours = 0, theirs = 0, rivals = 0;
};
Score read_score(const cn::BotTeam& team) {
  Score s;
  if (team.seats.empty() || !team.seats[0]->c) return s;
  const cn::SquadClient& c = *team.seats[0]->c;
  for (int i = 0; i < 32; i++) {
    if (!c.present(i) || c.spectator(i)) continue;
    const bool ours = std::any_of(team.seats.begin(), team.seats.end(), [i](const auto& seat) {
      return seat->c && seat->c->slot() == i;
    });
    (ours ? s.ours : s.theirs) += c.frags(i);
    s.rivals += ours ? 0 : 1;
  }
  return s;
}

// THE FIGHT AS THE SERVER HAS IT, for a lost match to be read by: the first sebot and the first of
// the mod's bots, about eight times a second: places, health,
// armour, the weapon in hand, the trigger, whether a line runs between their eyes, how far off its
// aim each is, and the sebot's mode. And over the match: the time each had the other in line, the
// time it fired then, and what each side's body lost.
constexpr const char* kFinger[sb::kFingerWhys] = {
    "down", "other", "none",   "unseen",  "not aiming",   "reacting", "far",  "off",
    "mate", "burst", "rhythm", "turning", "weapon-fight", "weapon",   "empty"};
constexpr int kGuns = 0x7f;  // the items' bits of the weapons over the axe
struct Truth {
  std::string rows =
      "t\tme\tyaw\thealth\tarmour\tweapon\tfire\toff\trival\tyaw\thealth\tarmour\tweapon\tfire\toff"
      "\tdist\tlos\tmode\tfinger\tgoal\tknown\trival speed\tseen speed\tway\towns\trival owns\n";
  double line_s = 0, fire_s = 0, his_fire_s = 0, off_sum = 0;
  double lost[2] = {0, 0};  // the body the sebot lost, and its rival
  float was[2] = {0, 0};
  int his = 0;  // the rival's entity
  // The time in line by what the sebot's finger did (`FingerWhy`), and by the weapon it held.
  double finger_s[sb::kFingerWhys] = {};
};
struct Body {
  sh::Vec3f at, eye, view;
  float health = 0, armour = 0, body = 0;
  int weapon = 0, items = 0;
  bool fire = false;
};
Body body_of(const shooters_edge::server::QcServer& q, int e) {
  const sh::Edict& d = q.sv.edicts[static_cast<size_t>(e)];
  const auto number = [&q, e](int at) {
    return at < 0 ? 0.0f : ge::progs::as_float(*ge::progs::entity_field(q.q.vm, e, at));
  };
  Body b;
  b.at = d.origin, b.eye = d.origin + d.view_ofs, b.view = d.v_angle;
  b.health = std::max(0.0f, d.health), b.armour = number(q.world_fields.armorvalue);
  b.body = b.health + (b.health > 0 ? b.armour : 0);
  b.weapon = static_cast<int>(number(q.world_fields.weapon));
  if (const ge::progs::Def* items = ge::progs::find_field(*q.progs, "items"))
    b.items = static_cast<int>(number(items->offset));
  b.fire = d.button0 != 0;
  return b;
}
// How far `from`'s view is off the point `to`, degrees.
double off_aim(const Body& from, sh::Vec3f to) {
  const sh::Vec3f d = to - from.eye;
  const double k = 3.14159265358979 / 180, p = -from.view.x * k, y = from.view.y * k;
  const double n = std::sqrt(double(d.x) * d.x + double(d.y) * d.y + double(d.z) * d.z);
  if (n < 1) return 0;
  const double c =
      (lm::cos(p) * lm::cos(y) * d.x + lm::cos(p) * lm::sin(y) * d.y + lm::sin(p) * d.z) / n;
  return lm::acos(std::clamp(c, -1.0, 1.0)) / k;
}
// The way its pilot is on: the mode, the link under way and its two ends, the goal's node.
std::string way_of(const ge::shooterbots::Fighter* f) {
  if (f == nullptr || f->bot.pilot.pilot.g == nullptr) return "-";
  const sb::Pilot& p = f->bot.pilot.pilot;
  std::string way = sb::pilot_mode_name(p.mode);
  const auto node = [&p](int32_t n) {
    const sh::Vec3f at = p.g->nodes[static_cast<size_t>(n)].origin;
    return std::to_string(n) + "(" + fixed(at.x, 0) + " " + fixed(at.y, 0) + " " + fixed(at.z, 0) +
           ")";
  };
  if (p.k + 1 < p.route.size()) {
    const sb::NavNode& from = p.g->nodes[static_cast<size_t>(p.route[p.k])];
    for (int32_t i = 0; i < from.links; i++) {
      const sb::NavLink& l =
          p.g->links[static_cast<size_t>(from.first_link) + static_cast<size_t>(i)];
      if (l.to != p.route[p.k + 1]) continue;
      way += std::string(" ") + sb::nav_kind_name(l.kind);
      break;
    }
    way += " " + node(p.route[p.k]) + ">" + node(p.route[p.k + 1]);
  }
  way += " k" + std::to_string(p.k) + "/" + std::to_string(p.route.size());
  if (f->goal_node >= 0) way += " goal " + node(f->goal_node);
  if (f->bot.aiming) way += " aiming";
  return way;
}
void read_truth(Truth& tr, void* state, const cn::BotTeam& team, double t, double dt, bool row) {
  const auto* g = static_cast<const cn::detail::qw_game::Game*>(state);
  const auto* q = shooters_edge::server::qc_of(g->rules);
  if (q == nullptr || team.seats.empty() || !team.seats[0]->c) return;
  const int mine = team.seats[0]->c->slot() + 1;
  if (mine < 1) return;
  // A mod's bot is a thing of the mod's own with a player's figure, not a slot of the server's.
  const int figure = q->sv.edicts[static_cast<size_t>(mine)].modelindex;
  for (int e = 1; e < q->sv.num_edicts && tr.his == 0; e++) {
    const sh::Edict& d = q->sv.edicts[static_cast<size_t>(e)];
    if (e != mine && !d.free && d.modelindex == figure && d.solid == sh::kSolidSlidebox) tr.his = e;
  }
  const int his = tr.his;
  if (his == 0) return;
  const Body b[2] = {body_of(*q, mine), body_of(*q, his)};
  for (int i = 0; i < 2; i++) {
    tr.lost[i] += std::max(0.0f, tr.was[i] - b[i].body);
    tr.was[i] = b[i].body;
  }
  const bool live = b[0].health > 0 && b[1].health > 0;
  const bool line =
      live &&
      sh::trace_move(q->sv, b[0].eye, {}, {}, b[1].eye, sh::kTraceNoMonsters, mine).fraction >= 1;
  const double off = off_aim(b[0], b[1].at), his_off = off_aim(b[1], b[0].at);
  if (line) {
    tr.line_s += dt, tr.off_sum += off * dt;
    if (const auto& f = team.seats[0]->fighter; f && f->finger_now >= 0)
      tr.finger_s[f->finger_now] += dt;
    tr.fire_s += b[0].fire ? dt : 0, tr.his_fire_s += b[1].fire ? dt : 0;
  }
  if (!row) return;
  const sh::Vec3f d = b[1].at - b[0].at;
  const auto place = [](const Body& p) {
    return fixed(p.at.x, 0) + " " + fixed(p.at.y, 0) + " " + fixed(p.at.z, 0) + "\t" +
           fixed(p.view.y, 0) + "\t" + fixed(p.health, 0) + "\t" + fixed(p.armour, 0) + "\t" +
           std::to_string(p.weapon) + "\t" + (p.fire ? "1" : "0");
  };
  const auto& f = team.seats[0]->fighter;
  // The rival's speed as the server has it and as the sebot's world does.
  std::string seen = "-";
  const auto speed = [](sh::Vec3f v) {
    return fixed(v.x, 0) + " " + fixed(v.y, 0) + " " + fixed(v.z, 0);
  };
  if (team.seats[0]->mirror)
    for (int e = 1; e <= sh::kMaxClients; e++) {
      const sh::Edict& m = team.seats[0]->mirror->s.sv.edicts[static_cast<size_t>(e)];
      if (e != mine && !m.free && m.health > 0) seen = speed(m.velocity);
    }
  seen = speed(q->sv.edicts[static_cast<size_t>(his)].velocity) + "\t" + seen;
  std::string goal = "-";  // its role, the item it goes for and how far that lies in a line
  if (f && f->goal_item >= 0 && static_cast<size_t>(f->goal_item) < f->items.size()) {
    const auto& it = f->items[static_cast<size_t>(f->goal_item)];
    const sh::Vec3f go = it.at - b[0].at;
    goal = std::string(sb::role_name(f->role)) + " " + sb::item_call(it) + " " +
           fixed(std::sqrt(double(go.x) * go.x + double(go.y) * go.y + double(go.z) * go.z), 0);
  }
  std::string known = "- -";  // how long ago the sebot saw and heard its rival, s
  if (f)
    for (const sb::Contact& c : f->bot.senses.contacts) {
      const double now = team.seats[0]->mirror->s.sv.time;
      known = (ge::ai::known(c.seen) ? fixed(now - c.seen.at, 1) : std::string("-")) + " " +
              (ge::ai::known(c.heard) ? fixed(now - c.heard.at, 1) : std::string("-"));
    }
  tr.rows += fixed(t, 2) + "\t" + place(b[0]) + "\t" + fixed(off, 1) + "\t" + place(b[1]) + "\t" +
             fixed(his_off, 1) + "\t" +
             fixed(std::sqrt(double(d.x) * d.x + double(d.y) * d.y + double(d.z) * d.z), 0) + "\t" +
             (line ? "1" : "0") + "\t" + (f ? sb::fight_mode_name(f->mode) : "-") + "\t" +
             (f ? kFinger[std::clamp(f->finger_now, 0, sb::kFingerWhys - 1)] : "-") + "\t" + goal +
             "\t" + known + "\t" + seen + "\t" + way_of(f.get()) + "\t" +
             std::to_string(b[0].items & kGuns) + "\t" + std::to_string(b[1].items & kGuns) + "\n";
}

void run(gl::Lab& lab) {
  const fs::path root(lab.arg("root"));
  const std::string mod = lab.arg("mod");
  if (root.empty() || mod.empty()) {
    lab.fail("no --root or no --mod: this lab plays a mod's own bots, which ship with no game",
             "Pass --root=<folder holding id1 and the mod folder> --mod=<folder>. Skill: bots.");
    return;
  }
  gs::ServerConfig c;
  c.root = root.string();
  c.mod = mod;
  c.map = lab.arg("map");
  c.maxclients = 16;
  c.seed = static_cast<uint32_t>(lab.arg_num("seed"));
  // The mod reads its settings as the map starts, so the map is loaded again under them.
  std::vector<std::string> lines;
  if (const std::string cfg = lab.arg("cfg"); !cfg.empty()) {
    std::ifstream in(root / mod / cfg, std::ios::binary);
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    lines = cfg_lines(text, '\n');
    if (lines.empty()) lab.note("no lines in " + (root / mod / cfg).string());
  }
  for (const std::string& line : cfg_lines(lab.arg("lines"), ';')) lines.push_back(line);
  lines.push_back("timelimit 0");
  lines.push_back("fraglimit 0");
  // The match's rules as a server.cfg sets them, so every map load has them and clients are told.
  for (const std::string& line : lines)
    for (const char* rule : {"deathmatch", "teamplay", "samelevel", "timelimit", "fraglimit"})
      if (line.rfind(std::string(rule) + " ", 0) == 0)
        c.rules[rule] = line.substr(std::string(rule).size() + 1);
  const double ping_ms = lab.arg_num("ping");
  gn::SimNetwork net = gn::make_sim_network(1, {});
  gn::Transport port;
  gn::open_sim_transport(port, net, gn::sim_address(0, kServerPort));
  gs::Server server;
  std::string error;
  if (!gs::server_open(server, cn::qw_game(), c, &port, nullptr, error)) {
    lab.fail("our QuakeWorld server did not open " + c.map + " with " + mod + ": " + error,
             "Read the reason above, and q1/net/qw_game_open.cpp. Skill: net.");
    return;
  }
  lines.push_back("map " +
                  c.map);  // read again under them: the mod reads its settings at its start
  for (const std::string& line : lines) cn::qw_game().console(server.state, line);

  cn::BotTeamConfig bc;
  bc.game = &cn::squad_q1();
  bc.bots = static_cast<int>(lab.arg_num("sebots"));
  bc.team = "bots";
  bc.skills = {lab.arg("skill")};
  if (const std::string f = lab.arg("features"); !f.empty()) bc.features = {f};
  if (const std::string f = lab.arg("traits"); !f.empty()) bc.traits = {f};
  bc.basedir = root.string();
  bc.ready = false;
  bc.seed = c.seed;
  bc.address = gn::sim_address(0, kServerPort);
  bc.open = [&net, ping_ms](gn::Transport& t, int k, std::string&) {
    const uint32_t node = static_cast<uint32_t>(k + 1);
    gn::open_sim_transport(t, net, gn::sim_address(node, kClientPort));
    gn::LinkConditions half;
    half.latency_ms = ping_ms * 0.5;
    gn::sim_set_link(net, node, 0, half);
    gn::sim_set_link(net, 0, node, half);
    return true;
  };

  const int rivals = static_cast<int>(lab.arg_num("rivals"));
  const double seconds = lab.arg_num("minutes") * 60;
  cn::BotTeam team;
  std::vector<std::string> said;
  gl::Trace ours{"sebots", {}, {}}, theirs{"the mod's bots", {}, {}};
  Score at_start, now;
  double started = -1;
  bool joined = false;
  Truth truth;
  double pressed_at = 0, told_at = 0;
  // The first sebot's choices in words, as `ge why` prints them (`--why`).
  ge::ai::Why why;
  std::string chose;
  const bool asked = lab.arg_num("why") > 0;
  // Pressed before the bots are asked for, one at a time: the mod's own way to set their skill.
  std::vector<std::string> first = cfg_lines(lab.arg("press"), ',');
  const double every = lab.arg_num("every");
  // The mod reads its map a while before it takes a bot: a minute's wait at most.
  constexpr double kFirstFrames = 2, kPressFirst = 0.5, kPressEvery = 3, kGiveUp = 120;
  for (int64_t step = 0;; step++) {
    const double t = double(server.now_us) * 1e-6;
    if (started >= 0 ? t - started > seconds : t > kGiveUp) break;
    gn::sim_advance(net, server.now_us);
    if (!joined && t > kFirstFrames) {
      joined = true;
      if (!cn::bot_team_start(team, bc, error)) {
        lab.fail("the sebots did not start: " + error, "Read bot/squad/team.cpp. Skill: bots.");
        return;
      }
    }
    if (joined) cn::bot_team_tick(team, server.now_us);
    if (asked && joined && started >= 0 && !team.seats.empty() && team.seats[0]->fighter) {
      team.seats[0]->fighter->bot.pilot.why = &why;
      for (const ge::ai::Decision& d : why.decisions())
        chose += fixed(t - started, 2) + " " + ge::ai::decision_text(why, d) + "\n";
      why.clear();
    }
    gs::server_frame(server);
    if (started >= 0)
      read_truth(truth, server.state, team, t - started, double(server.now_us) * 1e-6 - t,
                 step % 10 == 0);
    if (!joined || step % 77 != 0) continue;
    now = read_score(team);
    if (started < 0) {
      if (now.rivals >= rivals) {
        started = t;
        if (!lab.arg("ask").empty())  // the mod's settings as it holds them, in team.txt
          for (const std::string& q : cfg_lines(lab.arg("ask"), ';'))
            cn::qw_game().console(server.state, q);
        at_start = now;
      } else if (t - pressed_at > (first.empty() ? kPressEvery : kPressFirst)) {
        pressed_at = t;
        cn::bot_team_command(team, "bot1 impulse " + (first.empty() ? lab.arg("add") : first[0]));
        if (!first.empty()) first.erase(first.begin());
      }
      continue;
    }
    if (every > 0 && t - told_at >= every) {
      told_at = t;
      cn::bot_team_command(team, "report");
    }
    ours.x.push_back(t - started), ours.y.push_back(now.ours - at_start.ours);
    theirs.x.push_back(t - started), theirs.y.push_back(now.theirs - at_start.theirs);
  }
  if (joined) now = read_score(team);
  cn::qw_game().console_lines(server.state, said);
  std::string log;
  for (const std::string& line : team.log) log += line + "\n";
  log += "== the server's console\n";
  for (const std::string& line : said) log += line + "\n";
  lab.attach("team.txt", std::vector<uint8_t>(log.begin(), log.end()), gl::Det::measured);
  lab.attach("fight.tsv", std::vector<uint8_t>(truth.rows.begin(), truth.rows.end()),
             gl::Det::measured);
  if (asked)
    lab.attach("why.txt", std::vector<uint8_t>(chose.begin(), chose.end()), gl::Det::measured);
  if (started < 0) {
    lab.fail(std::to_string(now.rivals) + " of " + std::to_string(rivals) +
                 " of the mod's bots joined in " + fixed(kGiveUp, 0) + " s",
             "Read team.txt beside the report for what the mod answered to the impulse (--add). "
             "Skill: bots.");
    return;
  }

  const int ours_frags = now.ours - at_start.ours, theirs_frags = now.theirs - at_start.theirs;
  int64_t deaths = 0;
  for (const auto& seat : team.seats) deaths += seat->deaths;
  const double minutes = seconds / 60;
  lab.metric("sebots.frags", ours_frags, "frags");
  lab.metric("rivals.frags", theirs_frags, "frags");
  lab.metric("sebots.deaths", double(deaths), "deaths");
  lab.metric("sebots.body_lost", truth.lost[0], "hp");
  lab.metric("rivals.body_lost", truth.lost[1], "hp");
  const double line = std::max(truth.line_s, 1e-6);
  lab.metric("line.share", truth.line_s / seconds * 100, "%");
  lab.metric("line.sebot_fires", truth.fire_s / line * 100, "%");
  lab.metric("line.rival_fires", truth.his_fire_s / line * 100, "%");
  std::string finger = "in line, the sebot's finger:";
  for (int i = 0; i < sb::kFingerWhys; i++)
    if (truth.finger_s[i] / line > 0.005)
      finger +=
          std::string(" ") + kFinger[i] + " " + fixed(truth.finger_s[i] / line * 100, 0) + "%,";
  finger.back() = '.';
  lab.note(finger);
  lab.metric("line.sebot_off", truth.off_sum / line, "deg");
  lab.metric("sebots.per_minute", ours_frags / minutes, "frags/min");
  lab.metric("rivals.per_minute", theirs_frags / minutes, "frags/min");
  lab.note(cn::bot_team_report(team));
  gl::LineChart ch;
  ch.frame = {"Frags on " + c.map,
              std::to_string(bc.bots) + " sebots (" + bc.skills[0] + ", ping " + fixed(ping_ms, 0) +
                  " ms) against " + std::to_string(rivals) + " of " + mod + "'s bots",
              "t (s)", "frags"};
  ch.spikes = false;
  ch.traces = {ours, theirs};
  lab.shot({"frags",
            "SEBOTS AGAINST A MOD'S OWN BOTS",
            "Each side's frags over the match on our server, the sebots joined as network clients "
            "over links of the ping set, the mod's own bots added by its impulse.",
            "two lines rising; the higher one is the better side",
            {{"sebots", std::to_string(ours_frags)}, {"rivals", std::to_string(theirs_frags)}}},
           gl::to_picture(gl::line_chart(ch).plot));
  if (!cn::bot_team_stop(team, error)) lab.note("the sebots' stop: " + error);
  gs::server_close(server);
}

const gl::LabSpec kSpec{
    "sebot-q1-versus",
    gl::LabKind::drive,
    "game:shooters_edge",
    "sebots against a QuakeWorld mod's own bots on our server",
    "bots",
    "How many frags do sebots score against a mod's own bots, on a map, at a skill and a ping?",
    {{"minutes", "5", "minutes of the match (game time; the run is faster)"},
     {"sebots", "1", "sebots joining"},
     {"skill", "expert", "the sebots' skill: novice, average, expert, perfect"},
     {"rivals", "1", "the mod's bots added before the match is counted"},
     {"features", "", "the sebots' features over their skill's (\"-duelhunt,+hotspam\")"},
     {"traits", "", "traits over the skill's (\"aim_rl=10,aggression=2\")"},
     {"ping", "40", "each sebot's round trip to the server, ms"},
     {"seed", "1", "the server's and the sebots' hands' seed"},
     {"root", "", "a folder holding id1 with its packs and the mod folder"},
     {"mod", "", "the mod folder under --root, holding its qwprogs.dat"},
     {"cfg", "", "the mod's config file in its folder, its lines run on the server's console"},
     {"lines", "", "console lines after it, `;` between them (the mod's skill, its rules)"},
     {"ask", "",
      "console lines as the match starts, `;` between them (\"localinfo\": what it holds)"},
     {"add", "25", "the impulse that adds one of the mod's bots"},
     {"press", "", "impulses pressed before it, `,` between them (the mod's skill up, ten times)"},
     {"every", "0", "the sebots' report written to team.txt this often, seconds (0: never)"},
     {"why", "0", "1: the first sebot's choices written to why.txt"},
     {"map", "dm4", "the map played"}},
    "off",  // it needs a mod's program, which this repository never holds
    run,
};
GE_LAB(kSpec);

}  // namespace
