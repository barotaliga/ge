// LAB: a multiplayer match of Return to Castle Wolfenstein played by bots
// (games/rtcw/server/rtcw_match_bots.hpp), headless and the same every time. On a small ground of
// its own always: the Allies blow the vault's wall, carry the papers off and send them from the
// radio at the other end, and the Axis stand in the way. With --content on the game's own maps
// (mp_beach unless --maps names others), over a bot map built from each once. Each match
// reports how it went (the time each announcement was made, the winner, deaths, how often each bot
// got where it was going or gave up on it) and is drawn from above: every bot's path by its side.
//
// ge:summary Lab: a Return to Castle Wolfenstein multiplayer match played by bots, objectives and
// ge:summary all
// ge:keywords rtcw match bots lab se-rtcw-match objective announcements bot-map paths multiplayer
// ge:skill labs bots shooter
#include <algorithm>
#include <array>
#include <limits>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "ai/why.hpp"
#include "bsp/map.hpp"
#include "bsp/read.hpp"
#include "bsp/trace.hpp"
#include "bsp/write.hpp"
#include "core/num_text.hpp"
#include "gen3/aas_route.hpp"
#include "gen3/botmap.hpp"
#include "gen3/botmap_movers.hpp"
#include "lab/chart.hpp"
#include "lab/lab.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_classes.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_items.hpp"
#include "shooters_edge/games/rtcw/labs/rtcw_lab_files.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_match_remix.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_serve_level.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_bot_map.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_bots.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_grounds.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_script.hpp"

namespace {

namespace br = ge::bsp;
namespace content = ge::classic::content;
namespace gc = ge::classic;
namespace gl = ge::lab;
namespace g3 = ge::gen3;
namespace sv = shooters_edge::server;
using ge::core::num::to_fixed;

constexpr int32_t kStepMs = 50, kStartMs = 1000;

struct Ground {
  std::string name;
  const br::Map* map = nullptr;
  std::string script;
  int32_t game_type = gc::kRtcwGameObjective;
  const content::SearchPath* files = nullptr;   // where the game's maps are read from
  std::string kept;                             // the folder its bot map is kept in; empty: none
  const std::vector<uint8_t>* other = nullptr;  // the file of another game's map
};

// What of another game the players are lent.
struct Lent {
  std::string wear, physics, body;
};

struct News {
  double at_s = 0;
  std::string words;
};

struct Played {
  std::string fault;
  std::vector<News> news;
  bool ended = false;
  int32_t winner = -1;
  double seconds = 0;
  int32_t areas = 0;
  std::array<int32_t, 2> scores{}, deaths{};
  int32_t reached = 0, gave_up = 0;
  std::array<double, 2> walked{};
  std::array<int, 14> deeds{};      // how often each deed was gone for, by RtcwBotDeed
  std::array<int32_t, 4> blasts{};  // thrown, called down, guns manned, levers pulled
  std::vector<gl::Trace> paths;
  std::vector<std::string> stuck;  // each way given up on: who, for what, from where
  std::vector<std::string> ways;   // how far each thing fought over is from each side's first spot
  std::vector<std::string> watched;  // what the bot watched did
  int32_t laid = 0;                  // sticks of dynamite
  std::vector<std::string> armed;    // where each lay when it was armed
  int32_t astray = 0;                // of those, how many in no ground of the enemy's
};

// The words of a line told to everyone, without the command round them.
std::string plain(const std::string& line) {
  const size_t from = line.find('"'), to = line.rfind('"');
  if (from == std::string::npos || to <= from) return {};
  std::string words = line.substr(from + 1, to - from - 1);
  while (!words.empty() && (words.back() == '\n' || words.back() == ' ')) words.pop_back();
  std::erase(words, '\n');
  return words;
}

std::string place(ge::shooter::Vec3f at) {
  return to_fixed(double(at.x), 0) + " " + to_fixed(double(at.y), 0) + " " +
         to_fixed(double(at.z), 0);
}

// The dynamite that lies about, unarmed and burning, as it was last looked at.
struct Dynamite {
  std::vector<int32_t> unarmed, burning;
};

// Dynamite laid and armed since then: where it lies, and whether that is by anything of the
// enemy's.
void tell_dynamite(const sv::RtcwGameRules& r, double at_s, Dynamite& was, Played& out) {
  Dynamite is;
  for (const sv::RtcwMissileInAir& m : r.missiles) {
    if (!m.charge->laid || m.burst_at >= 0) continue;
    if (m.unarmed) {
      is.unarmed.push_back(m.entity);
      if (std::ranges::find(was.unarmed, m.entity) == was.unarmed.end()) ++out.laid;
      continue;
    }
    is.burning.push_back(m.entity);
    if (std::ranges::find(was.burning, m.entity) != was.burning.end()) continue;
    const sv::RtcwEnt& e = r.game.ents[size_t(m.entity)];
    std::string by;
    for (const size_t i : sv::rtcw_grounds_in(r, e.r.origin + e.r.mins, e.r.origin + e.r.maxs))
      if (const sv::RtcwGround& g = r.match.grounds[i]; g.side != e.s.team)
        by.append(by.empty() ? "in " : ", ").append(g.name);
    out.astray += by.empty() ? 1 : 0;
    out.armed.push_back(to_fixed(at_s, 1) + " s: by " + std::to_string(m.shooter) + " at " +
                        place(e.r.origin) + ", " + (by.empty() ? "in no ground" : by));
  }
  was = std::move(is);
}

// The leg of the way to `to` a bot would take next: what the bot map calls it, and its ends.
std::string next_leg(const sv::RtcwGameRules& r, sv::RtcwMatchBots& bots,
                     const gc::RtcwPlayerState& ps, int32_t to) {
  const ge::shooter::Vec3f at{ps.origin[0], ps.origin[1], ps.origin[2]};
  const int32_t area = sv::rtcw_bot_ground(*bots.aas, at).area;
  int32_t time = 0, way = 0;
  if (area == 0) return ", which the bot map does not know";
  if (!g3::aas_route(bots.lib->routes, area, &at, to, sv::rtcw_match_ways(r), time, way) ||
      way == 0)
    return ", with no way on";
  const g3::AasWay& leg = bots.aas->ways[size_t(way)];
  return ", before a way of kind " + std::to_string(leg.kind) + " from " + place(leg.start) +
         " to " + place(leg.end);
}

// The ground's bot map: one of the game's own is kept in `kept` once it is built.
std::unique_ptr<g3::Aas> bot_map_of(const Ground& ground, std::string& error) {
  auto aas = std::make_unique<g3::Aas>();
  if (ground.kept.empty()) {
    if (!sv::rtcw_bot_map_build(*ground.map, *aas, error)) return nullptr;
    return aas;
  }
  const auto read = [&](const std::string& path, std::string& out) {
    if (ground.other && path.ends_with(".bsp")) {
      out.assign(ground.other->begin(), ground.other->end());
      return true;
    }
    std::vector<uint8_t> store;
    const auto file = content::find_file(*ground.files, path, store);
    out.assign(file.begin(), file.end());
    return !file.empty();
  };
  std::vector<std::string> said;
  const g3::BotMapFrom from = sv::rtcw_bot_map_for(ground.name, read, ground.kept, *aas, said,
                                                   error, nullptr, ground.other != nullptr);
  if (from == g3::BotMapFrom::none) return nullptr;
  return aas;
}

// `per_side` bots a side: every class among them, engineers first for the attackers' sake.
void let_in(sv::RtcwGameRules& r, sv::RtcwMatchBots& bots, int32_t per_side) {
  static constexpr int32_t kClasses[] = {gc::kRtcwMpEngineer, gc::kRtcwMpMedic, gc::kRtcwMpSoldier,
                                         gc::kRtcwMpLieutenant};
  for (int32_t n = 0; n < per_side * 2; ++n) {
    sv::RtcwBotJoin how;
    how.side = n % 2 == 0 ? "r" : "b";
    how.name = std::string(n % 2 == 0 ? "Axis " : "Ally ") + std::to_string(n / 2 + 1);
    how.play_as = kClasses[n / 2 % 4];
    how.gun = gc::kRtcwMpGunMp40;
    how.skill = 1 + n / 2 % 3;
    sv::rtcw_match_bot_joins(r, bots, n, how);
  }
}

// How long the way is to each thing the match is fought over, from where each side first stands.
std::vector<std::string> ways_of(const br::Map& map, const sv::RtcwGameRules& r,
                                 sv::RtcwMatchBots& bots) {
  std::vector<std::string> out;
  const auto tell = [&](const std::string& what, int32_t entity) {
    std::string line = what + " (" + std::to_string(entity) + ")";
    for (const auto& [side, spot] :
         {std::pair{"Axis", "team_CTF_redplayer"}, std::pair{"Allies", "team_CTF_blueplayer"}}) {
      for (const br::Entity& e : map.entities) {
        if (e.get("classname") != spot) continue;
        const int32_t way = sv::rtcw_bot_way(r, bots, g3::botmap_point(e.get("origin")), entity);
        line += std::string(", ").append(side) + ": " +
                (way < 0 ? "no way" : to_fixed(way / 100.0, 1) + " s");
        break;
      }
    }
    out.push_back(line);
  };
  const auto shut = std::ranges::count(bots.ground.filled, 1);
  out.push_back("walls that may go: " + std::to_string(bots.walls.size()) + ", areas cut out: " +
                std::to_string(bots.ground.areas.size()) + ", shut: " + std::to_string(shut));
  for (const sv::RtcwGround& g : r.match.grounds)
    if (g.side != 0)
      tell("ground " + g.name + (g.side == 1 ? ", the Axis's" : ", the Allies'"), g.entity);
  for (const sv::RtcwItemOut& i : r.items.all)
    if (gc::rtcw_mp_items()[size_t(i.item)].kind == gc::kRtcwItemTeam) tell("objective", i.entity);
  for (const sv::RtcwFlag& f : r.match.flags) tell("flag", f.entity);
  for (size_t i = 0; i < r.game.sp.size(); ++i)
    if (r.game.sp[i].spawn == sv::kRtcwSpawnTriggerFlagonly) tell("field", int32_t(i));
  return out;
}

Played play(const Ground& ground, double seconds, int32_t per_side, int32_t watch,
            const Lent& lent) {
  Played out;
  auto bots = std::make_unique<sv::RtcwMatchBots>();
  std::unique_ptr<g3::Aas> aas = bot_map_of(ground, out.fault);
  if (!aas) return out;
  out.areas = int32_t(aas->areas.size());
  sv::rtcw_match_bots_level(*bots, std::move(aas));

  br::BrushTracer tracer(*ground.map, br::TraceRules::q3);
  auto rules = std::make_unique<sv::RtcwGameRules>();
  sv::RtcwGameRules& r = *rules;
  r.set.release = gc::RtcwRelease::kMulti;
  r.set.game_type = ground.game_type;
  r.set.map_name = ground.name;
  r.set.entity_script = ground.script;
  r.set.foreign = ground.other != nullptr;
  r.set.max_clients = per_side * 2;
  r.set.wave_ms = {10000, 10000};
  r.set.wear = lent.wear;
  r.set.physics = lent.physics;
  r.set.body = lent.body;
  if (!sv::rtcw_rules_start(r, ground.map->entity_text, sv::rtcw_brush_collide(tracer), kStartMs,
                            7)) {
    out.fault = r.fault;
    return out;
  }
  let_in(r, *bots, per_side);
  std::string doing;
  out.paths.resize(2);
  out.paths[0].label = "Axis";
  out.paths[1].label = "Allies";
  std::vector<gl::Trace> each(size_t(per_side) * 2);  // broken wherever a bot is put elsewhere
  constexpr double kBreak = std::numeric_limits<double>::quiet_NaN();
  std::vector<ge::shooter::Vec3f> last(size_t(per_side) * 2);
  std::vector<sv::RtcwBotGoal> goals(last.size());
  std::vector<int32_t> tried(last.size());
  Dynamite dynamite;
  std::vector<sv::RtcwBotCommand> commands;
  int32_t now = kStartMs;
  const int32_t until = now + int32_t(seconds * 1000);
  while (now < until && !out.ended) {
    now += kStepMs;
    sv::rtcw_rules_frame(r, now);
    if (now == kStartMs + 1000) out.ways = ways_of(*ground.map, r, *bots);
    commands.clear();
    sv::rtcw_match_bots_think(r, *bots, commands);
    for (const sv::RtcwBotCommand& c : commands) sv::rtcw_rules_move(r, c.slot, c.command);
    for (const sv::RtcwClientText& t : r.out) {
      if (t.client != -1 || t.text.rfind("cp ", 0) != 0) continue;
      out.news.push_back({double(now - kStartMs) / 1000, plain(t.text)});
    }
    r.out.clear();
    tell_dynamite(r, double(now - kStartMs) / 1000, dynamite, out);
    out.ended = r.match.round.shown_ms != 0;
    if (watch >= 0 && size_t(watch) < last.size()) {
      const sv::RtcwBot& b = bots->all[size_t(watch)];
      const gc::RtcwPlayerState& ps = r.game.clients[size_t(watch)];
      std::string does = std::string(sv::rtcw_bot_deed_name(b.goal.deed)) + " " +
                         std::to_string(b.goal.entity) + ", weapon " + std::to_string(ps.weapon) +
                         ", enemy " + std::to_string(b.enemy);
      if (does != doing || now % 5000 == 0)
        out.watched.push_back(to_fixed(double(now - kStartMs) / 1000, 1) + " s: " + does +
                              ", health " + std::to_string(ps.stats[gc::kRtcwStatHealth]) + " at " +
                              place({ps.origin[0], ps.origin[1], ps.origin[2]}) + ", for " +
                              place(b.goal.at));
      doing = std::move(does);
    }
    for (size_t slot = 0; slot < last.size(); ++slot) {
      const sv::RtcwBotGoal& goal = bots->all[slot].goal;
      if (bots->all[slot].gave_up != tried[slot]) {
        tried[slot] = bots->all[slot].gave_up;
        const sv::RtcwBotGoal& was = goals[slot];
        out.stuck.push_back(to_fixed(double(now - kStartMs) / 1000, 1) +
                            " s: " + (slot % 2 == 0 ? "Axis" : "Ally") + " to " +
                            std::string(sv::rtcw_bot_deed_name(was.deed)) + " " +
                            std::to_string(was.entity) + " at " + place(was.at) + ", held up at " +
                            place({r.game.clients[slot].origin[0], r.game.clients[slot].origin[1],
                                   r.game.clients[slot].origin[2]}) +
                            next_leg(r, *bots, r.game.clients[slot], was.area));
      }
      if (goal.deed != sv::RtcwBotDeed::kNone &&
          (goal.deed != goals[slot].deed || goal.entity != goals[slot].entity))
        ++out.deeds[size_t(goal.deed)];
      goals[slot] = goal;
      const float(&o)[3] = r.game.clients[slot].origin;
      const ge::shooter::Vec3f at{o[0], o[1], o[2]};
      const float step = ge::shooter::length(at - last[slot]);
      constexpr float kLeap = 64;  // further in a step, it was put there
      if (step < kLeap) out.walked[slot % 2] += double(step);
      last[slot] = at;
      if (((now / kStepMs) % 5 != 0 || step == 0) && step < kLeap) continue;
      each[slot].x.push_back(double(at.x));
      each[slot].y.push_back(step < kLeap ? double(at.y) : kBreak);
    }
  }
  for (std::string& line : ways_of(*ground.map, r, *bots))
    out.ways.push_back("(at the end) " + std::move(line));
  constexpr size_t kDeaths = 8;
  out.seconds = double(now - kStartMs) / 1000;
  out.winner = sv::rtcw_match_winner(r);
  out.scores = r.match.scores;
  for (size_t slot = 0; slot < last.size(); ++slot) {
    gl::Trace& side = out.paths[slot % 2];
    side.x.insert(side.x.end(), each[slot].x.begin(), each[slot].x.end());
    side.y.insert(side.y.end(), each[slot].y.begin(), each[slot].y.end());
    side.x.push_back(0);
    side.y.push_back(kBreak);
    out.deaths[slot % 2] += r.game.clients[slot].persistant[kDeaths];
    out.reached += bots->all[slot].reached;
    out.gave_up += bots->all[slot].gave_up;
    const sv::RtcwBot& b = bots->all[slot];
    const std::array<int32_t, 4> did{b.tossed, b.called, b.manned, b.pulled};
    for (size_t i = 0; i < did.size(); ++i) out.blasts[i] += did[i];
  }
  return out;
}

// The lab's own ground: the Axis's vault at the east end behind a wall that only dynamite opens,
// the Allies' radio at the west, and a few crates between.
br::Map vault_map() {
  br::BrushWorld world;
  world.models.resize(4);
  const auto box = [&](size_t model, std::array<float, 3> lo, std::array<float, 3> hi) {
    world.models[model].push_back(br::box_brush(lo.data(), hi.data()));
  };
  box(0, {-912, -616, -16}, {912, 616, 0});
  box(0, {-912, -616, 256}, {912, 616, 272});
  box(0, {-912, -616, 0}, {-896, 616, 256});
  box(0, {896, -616, 0}, {912, 616, 256});
  box(0, {-896, -616, 0}, {896, -600, 256});
  box(0, {-896, 600, 0}, {896, 616, 256});
  box(0, {500, -600, 0}, {516, -64, 256});
  box(0, {500, 64, 0}, {516, 600, 256});
  box(0, {500, -64, 128}, {516, 64, 256});
  box(0, {-60, -220, 0}, {20, -80, 80});
  box(0, {-100, 120, 0}, {0, 260, 80});
  box(1, {500, -64, 0}, {516, 64, 128});      // the vault's wall
  box(2, {420, -120, 0}, {560, 120, 120});    // the ground before it
  box(3, {-896, -120, 0}, {-780, 120, 120});  // the radio's
  const auto block = [&](std::vector<std::pair<std::string, std::string>> pairs) {
    br::Entity e;
    e.pairs = std::move(pairs);
    world.entities.push_back(std::move(e));
  };
  block({{"classname", "info_player_intermission"}, {"origin", "0 0 200"}});
  for (const char* y : {"-450", "-300", "300", "450"}) {
    for (const auto& [side, x] : {std::pair{"red", "250 "}, std::pair{"blue", "-650 "}}) {
      const std::string at = std::string(x) + y + " 24", name = std::string("team_CTF_") + side;
      block({{"classname", name + "player"}, {"origin", at}});
      block({{"classname", name + "spawn"}, {"spawnflags", "2"}, {"origin", at}});
    }
  }
  block({{"classname", "func_explosive"},
         {"model", "*1"},
         {"targetname", "wall"},
         {"health", "100000"}});
  block({{"classname", "trigger_objective_info"},
         {"model", "*2"},
         {"spawnflags", "1"},
         {"track", "the vault"},
         {"score", "10"},
         {"target", "wall"}});
  block({{"classname", "team_CTF_redflag"}, {"origin", "720 0 20"}, {"message", "the papers"}});
  block({{"classname", "trigger_flagonly"},
         {"model", "*3"},
         {"spawnflags", "1"},
         {"scriptname", "radio"},
         {"score", "20"}});
  std::vector<uint8_t> bytes;
  std::string why;
  br::Map map;
  br::write_brush_world(world, &bytes, &why, br::Family::v46);
  br::read_bsp(bytes, &map, &why);
  return map;
}

constexpr const char* kVaultScript = R"(
game_manager
{
  spawn
  {
    wm_axis_respawntime 10
    wm_allied_respawntime 10
    wm_set_round_timelimit 5
    wm_set_defending_team 0
    wm_setwinner 0
  }
  trigger sent
  {
    wm_announce "The Allies have sent the papers!"
    wm_setwinner 1
    wm_endround
  }
}
radio
{
  death
  {
    trigger game_manager sent
  }
}
)";

void report(gl::Lab& lab, gl::LabTable& table, const Ground& ground, const Played& p) {
  const std::string& name = ground.name;
  if (!p.fault.empty()) {
    lab.fail("se-rtcw-match: " + name + ": " + p.fault,
             "next: read the map with `ge map info` and the bot map's builder's reason above");
    return;
  }
  for (const News& n : p.news)
    lab.note("se-rtcw-match: " + name + ": " + to_fixed(n.at_s, 1) + " s: " + n.words);
  for (const std::string& s : p.stuck)
    lab.note(std::string("se-rtcw-match: ").append(name).append(": given up, ").append(s));
  for (const std::string& s : p.armed)
    lab.note(std::string("se-rtcw-match: ").append(name).append(": dynamite, ").append(s));
  for (const std::string& s : p.ways)
    lab.note(std::string("se-rtcw-match: ").append(name).append(": way to ").append(s));
  for (const std::string& s : p.watched)
    lab.note(std::string("se-rtcw-match: ").append(name).append(": watched, ").append(s));
  std::string deeds;
  for (size_t i = 1; i < p.deeds.size(); ++i) {
    if (p.deeds[i] == 0) continue;
    if (!deeds.empty()) deeds += ", ";
    deeds.append(sv::rtcw_bot_deed_name(sv::RtcwBotDeed(i))).append(" ");
    deeds += std::to_string(p.deeds[i]);
  }
  lab.note("se-rtcw-match: " + name + ": gone for: " + deeds);
  static constexpr const char* kBlasts[] = {"thrown", "called", "manned", "pulled"};
  std::string did;
  for (size_t i = 0; i < p.blasts.size(); ++i) {
    did.append(did.empty() ? "" : ", ").append(kBlasts[i]).append(" ");
    did += std::to_string(p.blasts[i]);
    lab.metric(name + "." + kBlasts[i], p.blasts[i], "count");
  }
  lab.note("se-rtcw-match: " + name + ": gone off: " + did);
  static constexpr const char* kSides[] = {"Axis", "Allies"};
  const std::string winner = p.winner == 0 || p.winner == 1 ? kSides[p.winner] : "nobody";
  table.rows.push_back(
      {name, std::to_string(p.areas), to_fixed(p.seconds, 1), p.ended ? winner : winner + " so far",
       std::to_string(p.scores[0]) + " / " + std::to_string(p.scores[1]),
       std::to_string(p.deaths[0]) + " / " + std::to_string(p.deaths[1]), std::to_string(p.reached),
       std::to_string(p.gave_up), to_fixed(p.walked[0], 0) + " / " + to_fixed(p.walked[1], 0)});
  lab.metric(name + ".ended", p.ended ? 1 : 0, "bool");
  lab.metric(name + ".seconds", p.seconds, "s");
  lab.metric(name + ".news", double(p.news.size()), "count");
  lab.metric(name + ".deaths", p.deaths[0] + p.deaths[1], "count");
  lab.metric(name + ".laid", p.laid, "count");
  lab.metric(name + ".armed", double(p.armed.size()), "count");
  lab.metric(name + ".astray", p.astray, "count");
  lab.metric(name + ".gave_up", p.gave_up, "count");
  lab.metric(name + ".walked", p.walked[0] + p.walked[1], "u");
  gl::LineChart c;
  c.frame = {"RTCW MATCH: " + name + " FROM ABOVE", "where every bot went, by its side", "x (u)",
             "y (u)"};
  c.spikes = false;
  c.traces = p.paths;
  lab.shot({"match-" + name,
            c.frame.title,
            "Bots of all four classes play " + name + "'s match for " + to_fixed(p.seconds, 0) +
                " s; where they went, seen from above, the Axis and the Allies apart.",
            "both sides leave their spots and meet round the objectives; no path through a wall",
            {}},
           gl::to_picture(gl::line_chart(c).plot));
}

void run(gl::Lab& lab) {
  const double seconds = std::max(1.0, std::atof(lab.arg("seconds").c_str()));
  const int32_t per_side = std::clamp(std::atoi(lab.arg("bots").c_str()), 1, 16);
  const int32_t watch = lab.arg("watch").empty() ? -1 : std::atoi(lab.arg("watch").c_str());
  const Lent lent{lab.arg("wear"), lab.arg("physics"), lab.arg("body")};
  gl::LabTable table{"Matches played by " + std::to_string(per_side) + " bots a side",
                     {"map", "areas", "lasted (s)", "winner", "score A / B", "deaths A / B",
                      "posts reached", "ways given up", "walked A / B (u)"},
                     {}};
  const br::Map vault = vault_map();
  const Ground own{"vault", &vault, kVaultScript, gc::kRtcwGameObjective, nullptr, {}};
  report(lab, table, own, play(own, seconds, per_side, -1, lent));

  const std::string root = lab.arg("content");
  content::SearchPath files;
  std::string error;
  if (!root.empty() && !shooters_edge::labs::rtcw_lab_files(root, true, files, error))
    lab.fail("se-rtcw-match: " + error, "next: point --content at the folder that holds main/");
  shooters_edge::net::RtcwOtherMaps others{.on = true};
  for (size_t i = 0; i < others.installs.size(); ++i)
    others.installs[i] = lab.arg(shooters_edge::net::RtcwOtherMaps::kGames[i]);
  const std::string maps = root.empty() || !error.empty() ? "" : lab.arg("maps");
  const int32_t game_type = std::atoi(lab.arg("game-type").c_str());
  for (size_t at = 0; at < maps.size();) {
    const size_t end = std::min(maps.find(',', at), maps.size());
    const std::string name = maps.substr(at, end - at);
    at = end + 1;
    std::vector<uint8_t> store;
    if (std::vector<uint8_t> file; shooters_edge::net::rtcw_other_map(others, name, file)) {
      const auto level = shooters_edge::net::rtcw_read_foreign_level(file, name, error);
      if (!level) {
        lab.fail("se-rtcw-match: " + error, "next: read the map with `ge map info`");
        continue;
      }
      const Ground ground{name,   &level->map,         level->script, gc::kRtcwGameObjective,
                          &files, lab.arg("bot-maps"), &file};
      report(lab, table, ground, play(ground, seconds, per_side, watch, lent));
      continue;
    }
    const auto bytes = content::find_file(files, "maps/" + name + ".bsp", store);
    br::Map map;
    if (bytes.empty() || !br::read_bsp(bytes, &map, &error)) {
      lab.note(std::string("se-rtcw-match: ").append(name).append(" did not read: ").append(error));
      continue;
    }
    std::vector<uint8_t> kept;
    const auto script =
        content::find_file(files, sv::rtcw_match_script_file(name, game_type), kept);
    const Ground ground{name,      &map,   {script.begin(), script.end()},
                        game_type, &files, lab.arg("bot-maps")};
    report(lab, table, ground, play(ground, seconds, per_side, watch, lent));
  }
  lab.table(table);
}

const gl::LabSpec kSpec{
    "se-rtcw-match",
    gl::LabKind::sim,
    "game:shooters_edge",
    "games/shooters_edge/games/rtcw/server/rtcw_match_bots.hpp (the bots), rtcw_match_script.hpp, "
    "rtcw_match_round.hpp",
    "bots",
    "Do bots of Return to Castle Wolfenstein's four classes play a multiplayer match for its "
    "objectives: blow up, carry off, deliver, capture and guard, to an end?",
    {
        {"seconds", "300", "how long a match may last"},
        {"bots", "4", "how many a side"},
        {"content", "", "the folder that holds the game's main/ (the maps); empty: its own alone"},
        {"maps", "mp_beach", "a comma list of the game's maps to play"},
        {"bot-maps", "build/botmaps-rtcw", "where the game's maps' bot maps are kept once built"},
        {"watch", "", "a bot's slot, whose every change of mind on the game's maps is told"},
        {"wear", "", "whose weapons the players' fire as: q1, q2 or q3; empty: their own"},
        {"q1", "", "Quake's install, whose maps --maps may name too"},
        {"q2", "", "Quake II's install, the same"},
        {"q3", "", "Quake III Arena's install, the same"},
        {"physics", "", "whose movement they have: q1, q2 or q3; empty: their own"},
        {"body", "", "whose box they have: q1, q2 or q3; empty: their own"},
        {"game-type", "5", "5 objective, 6 stopwatch, 7 checkpoint, 8 capture and hold"},
    },
    "--seconds=150",
    run,
};
GE_LAB(kSpec);

}  // namespace
