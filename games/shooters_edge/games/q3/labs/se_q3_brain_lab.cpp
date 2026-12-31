// LAB `se-q3-brain`: QUAKE III ARENA'S OWN BOTS ON THE GAME'S OWN RULES. The bots `--addbot` names
// (a comma between bots, as `addbot` takes them: `sarge 3,doom 3`) are seated as a server seats
// them (bots/bot_seats.hpp) and played by the game's own bot brain (games/q3/server/q3_brain.hpp)
// for
// `--seconds` of free for all on `--map` from `--pack`, the bot folder and the bot map read from
// the same pack. It is the yardstick's twin: `se-q3-mod-bots` plays the same bots on the same map
// through a mod's own rules. The table is the scoreboard with each bot's distance run, shots and
// the share of its thoughts in each mood; the pictures are the map from above with every bot's
// path and every death, and the moods' shares. Without `--pack` nothing plays and it says so.
// Every number is deterministic.
//
// ge:summary Lab: Quake III Arena's own bots on the game's own rules, played by its own bot brain
// ge:keywords lab q3 bot-brain se-q3-brain own-bots addbot q3dm17 moods plan-view paths deaths
// ge:skill bots shooter labs
// ge:test tests/shooters_edge_q3_brain_test.cpp
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "bot/runs/pilot_run.hpp"
#include "core/num_text.hpp"
#include "gen3/text.hpp"
#include "lab/lab.hpp"
#include "lab/raster.hpp"
#include "shooters_edge/bots/bot_seats.hpp"
#include "shooters_edge/games/q3/labs/q3_lab_maps.hpp"
#include "shooters_edge/games/q3/net/q3_packs.hpp"
#include "shooters_edge/games/q3/server/q3_brain_mind.hpp"
#include "shooters_edge/games/q3/server/q3_server.hpp"

namespace {

namespace gc = ge::classic;
namespace gl = ge::lab;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;
namespace bt = shooters_edge::bots;
namespace lb = shooters_edge::labs;

std::string fixed(double v, int places) { return ge::core::num::to_fixed(v, places); }

// The moods the table and the bars show, in the order a fight goes.
struct MoodRow {
  sv::Q3Mood mood;
  const char* name;
  gl::Rgba colour;
};
constexpr std::array<MoodRow, 8> kMoods{{
    {sv::Q3Mood::seeking, "seek", {90, 160, 230, 255}},
    {sv::Q3Mood::seeking_near, "near item", {120, 200, 160, 255}},
    {sv::Q3Mood::fighting, "fight", {230, 90, 80, 255}},
    {sv::Q3Mood::chasing, "chase", {240, 170, 60, 255}},
    {sv::Q3Mood::retreating, "retreat", {170, 120, 220, 255}},
    {sv::Q3Mood::grabbing, "grab", {200, 200, 90, 255}},
    {sv::Q3Mood::opening, "open door", {90, 210, 220, 255}},
    {sv::Q3Mood::standing, "type", {235, 235, 235, 255}},
}};

struct Watch {
  std::vector<sh::Vec3f> path, deaths_at;
  std::array<int, kMoods.size()> moods{};
  int frames = 0, firing = 0, deaths = 0;
  double run = 0;
  bool was_alive = false, seen = false;
  sh::Vec3f last;
  std::string way = "-";             // the last way it took out of a harmless area
  std::map<std::string, int> tasks;  // a team game's task, sampled every 8 frames alive
};

void run(gl::Lab& lab) {
  if (lab.arg("pack").empty()) {
    lab.note(
        "No --pack given: the bots' own brain needs the game's bot folder and the map's bot "
        "map, so no bot plays.");
    return;
  }
  sv::MapSpec spec;
  if (!lb::match_map(lab, spec)) return;
  sv::Q3ServerOptions opt;
  opt.seed = static_cast<uint32_t>(lab.arg_num("seed"));
  opt.clients_take_view = true;  // as the window's server holds a view
  opt.read = lb::packs_reader(lab.arg("pack"), lab.arg("files"));
  sv::RulesRunner r = sv::q3_runner(sv::make_q3_server(opt));
  // A mission pack's folder plays its game on these rules (Team Arena's items and game types).
  sv::q3_of(r)->game.set.team_arena = shooters_edge::net::q3_team_arena_folder(lab.arg("folder"));
  r.console("fraglimit 0");
  r.console("timelimit 0");
  for (std::string_view rest = lab.arg("set"); !rest.empty();) {  // settings, a semicolon apart
    const size_t cut = std::min(rest.find(';'), rest.size());
    r.console(std::string(rest.substr(0, cut)));
    rest.remove_prefix(std::min(cut + 1, rest.size()));
  }
  std::string error;
  if (!r.start(spec, error)) {
    lab.fail("Quake III Arena's rules did not start " + spec.name + ": " + error,
             "Read the reason above. Skill: shooter.");
    return;
  }
  sv::Q3Server& s = *sv::q3_of(r);
  bt::BotSeats seats;
  seats.seed = 7;
  std::vector<int> seated;
  for (std::string_view rest = lab.arg("addbot"); !rest.empty();) {
    const size_t comma = std::min(rest.find(','), rest.size());
    const std::string words(rest.substr(0, comma));
    rest.remove_prefix(std::min(comma + 1, rest.size()));
    bt::BotCall call;
    if (!bt::bot_seats_call(r, words, call, error)) {
      lab.fail(std::string("addbot ").append(words).append(" was refused: ").append(error),
               "Name a bot of the pack's scripts/bots.txt (botlist lists them). Skill: bots.");
      return;
    }
    const int slot = bt::bot_seats_add(seats, r, spec, call, 0, error);
    if (slot < 0) {
      lab.fail(std::string("addbot ").append(words).append(" was not seated: ").append(error),
               "Read bot_seats_add (bots/bot_seats.cpp) and brain in games/q3/bots/q3_module.cpp. "
               "Skill: bots.");
      return;
    }
    seated.push_back(slot);
  }

  const double seconds = lab.arg_num("seconds");
  const int frames = static_cast<int>(seconds * 1000 / bt::kPilotMsec);
  std::array<double, gc::kQ3WeaponCount> firing_with{};  // frames fired, by weapon number
  std::vector<Watch> watch(sh::kMaxClients);
  std::vector<std::vector<std::string>> died;  // a row a death: who, when, where, mood, way
  std::vector<std::string> said;  // the chat lines, as the first bot heard them, with the time
  // Every line once, however many players it went to (a whisper goes to two, a team line to the
  // team, the rest to all).
  const auto listen = [&]() {
    const size_t before = said.size();
    for (const sv::Q3ClientText& text : s.sent) {
      if (text.text.rfind("chat ", 0) != 0 && text.text.rfind("tchat ", 0) != 0) continue;
      const std::string line = fixed(s.time_ms * 0.001, 1) + " s  " +
                               ge::gen3::clean_text(ge::gen3::split_words(text.text).back());
      if (std::find(said.begin() + static_cast<std::ptrdiff_t>(before), said.end(), line) ==
          said.end())
        said.push_back(line);
    }
    s.sent.clear();
  };
  // Overload: the least health each side's obelisk fell to (red, blue; -1: none on the map).
  std::array<int32_t, 2> obelisk_least{-1, -1};
  const auto look_at_obelisks = [&]() {
    for (int32_t n = sh::kMaxClients; n < s.game.level.entity_count; ++n) {
      // The obelisk shot at is the one raised for the map's marker of its class.
      const sv::Q3Ent& e = s.game.ents[n];
      if (!e.in_use || !e.take_damage || e.activator <= 0 ||
          e.activator >= s.game.level.entity_count)
        continue;
      const std::string_view marker = s.game.ents[e.activator].class_name;
      const bool red = marker == "team_redobelisk", blue = marker == "team_blueobelisk";
      if (!red && !blue) continue;
      int32_t& least = obelisk_least[red ? 0 : 1];
      least = least < 0 ? e.health : std::min(least, e.health);
    }
  };
  for (int frame = 0; frame < frames; frame++) {
    std::vector<sh::Packet> packets;
    bt::bot_seats_packets(seats, r, bt::kPilotMsec, packets);
    r.frame(packets.data(), static_cast<int>(packets.size()));
    listen();
    for (const int slot : seated) {
      Watch& w = watch[static_cast<size_t>(slot)];
      const gc::Q3PlayerState& ps = s.game.clients[slot].ps;
      const sh::Vec3f at = gc::q3_vec(ps.origin);
      const bool alive = ps.stats[gc::kQ3StatHealth] > 0;
      if (w.was_alive && !alive) {
        w.deaths++;
        w.deaths_at.push_back(at);
        std::string mood = "-";
        if (s.brains && s.brains->minds[static_cast<size_t>(slot)])
          for (const MoodRow& row : kMoods)
            if (s.brains->minds[static_cast<size_t>(slot)]->mood == row.mood) mood = row.name;
        died.push_back({ge::gen3::clean_text(ge::gen3::info_get(s.game.user_info[slot], "name")),
                        fixed(s.time_ms * 0.001, 1),
                        fixed(at.x, 0) + " " + fixed(at.y, 0) + " " + fixed(at.z, 0), mood, w.way});
      }
      if (alive && w.seen && w.was_alive) {
        const double step = sh::length(at - w.last);
        if (step < 200) w.run += step;  // more is a teleport or a respawn
      }
      // The way it last took out of an area with no harm in it: kind, areas, where it began.
      if (alive && s.brains && s.brains->minds[static_cast<size_t>(slot)]) {
        const sv::Q3Mind& m = *s.brains->minds[static_cast<size_t>(slot)];
        const sv::Q3Aas& aas = *s.brains->lib.aas;
        const auto n = static_cast<size_t>(m.move.last_way);
        const auto from = static_cast<size_t>(m.move.last_area);
        if (n > 0 && n < aas.ways.size() && from > 0 && from < aas.settings.size() &&
            (aas.settings[from].contents & (sv::kQ3AasLava | sv::kQ3AasSlime)) == 0) {
          const sv::Q3AasWay& way = aas.ways[n];
          w.way = std::to_string(static_cast<int>(ge::gen3::travel_of(way))) + " " +
                  std::to_string(from) + ">" + std::to_string(way.area) + " at " +
                  fixed(way.start.x, 0) + " " + fixed(way.start.y, 0) + " " + fixed(way.start.z, 0);
        }
      }
      w.was_alive = alive;
      w.seen = true;
      w.last = at;
      if (!alive) continue;
      w.frames++;
      if ((s.game.ents[slot].s.flags & gc::kQ3EfFiring) != 0) {
        w.firing++;
        const int32_t held = s.game.ents[slot].s.weapon;
        if (held > 0 && held < gc::kQ3WeaponCount) firing_with[static_cast<size_t>(held)]++;
      }
      if (s.brains && s.brains->minds[static_cast<size_t>(slot)])
        for (size_t k = 0; k < kMoods.size(); ++k)
          if (s.brains->minds[static_cast<size_t>(slot)]->mood == kMoods[k].mood) w.moods[k]++;
      if (frame % 8 == 0) w.path.push_back(at);
      if (frame % 8 == 0 && s.game.set.game_type >= gc::kQ3GameTeam && s.brains &&
          s.brains->minds[static_cast<size_t>(slot)]) {
        std::string kind, word;
        sv::q3_brain_task_line(*s.brains, *s.brains->minds[static_cast<size_t>(slot)], kind, word);
        w.tasks[kind]++;
      }
    }
    if (s.game.set.game_type == gc::kQ3GameObelisk && frame % 8 == 0) look_at_obelisks();
  }

  std::vector<std::string> head{"bot", "score", "deaths", "units run", "firing"};
  for (const MoodRow& m : kMoods) head.emplace_back(m.name);
  const bool teams = s.game.set.game_type >= gc::kQ3GameTeam;
  head.emplace_back("task");
  gl::LabTable table{"Quake III Arena's own bots after " + fixed(seconds, 0) + " s of " +
                         (teams ? "a team game (type " + std::to_string(s.game.set.game_type) + ")"
                                : std::string("free for all")) +
                         " on " + spec.name,
                     head,
                     {}};
  int minds = 0, still = 0;
  double score = 0, firing = 0, fighting = 0, alive = 0, shots = 0, hits = 0;
  std::array<double, kMoods.size()> share{};
  for (const int slot : seated) {
    const Watch& w = watch[static_cast<size_t>(slot)];
    const std::string name =
        ge::gen3::clean_text(ge::gen3::info_get(s.game.user_info[slot], "name"));
    const int points = s.game.clients[slot].ps.persistant[gc::kQ3PersScore];
    minds += seats.bots[static_cast<size_t>(slot)]->brain ? 1 : 0;
    score += points;
    firing += w.firing;
    shots += s.game.clients[slot].accuracy_shots;
    hits += s.game.clients[slot].accuracy_hits;
    alive += w.frames;
    if (w.run < 200) still++;
    std::vector<std::string> row{name, std::to_string(points), std::to_string(w.deaths),
                                 fixed(w.run, 0), std::to_string(w.firing)};
    for (size_t k = 0; k < kMoods.size(); ++k) {
      const double part = w.frames > 0 ? 100.0 * w.moods[k] / w.frames : 0;
      row.push_back(fixed(part, 0) + "%");
      share[k] += w.moods[k];
    }
    fighting += w.moods[2] + w.moods[3] + w.moods[4];
    std::string task = "-";
    if (s.brains && s.brains->minds[static_cast<size_t>(slot)]) {
      sv::Q3Mind& m = *s.brains->minds[static_cast<size_t>(slot)];
      std::string word;
      sv::q3_brain_task_line(*s.brains, m, task, word);
      if (!word.empty()) task += " " + ge::gen3::clean_text(word);
      if (teams && m.leader == sv::q3_brain_shown_name(*s.brains, slot)) task += " (leads)";
    }
    row.push_back(task);
    table.rows.push_back(row);
    lab.metric("bot." + name + ".score", points, "frags");
    lab.metric("bot." + name + ".deaths", w.deaths, "deaths");
    lab.metric("bot." + name + ".run", w.run, "units");
    lab.metric("bot." + name + ".firing", w.firing, "frames");
  }
  lab.table(table);
  if (teams) {  // the share of its time alive each bot spent at each task
    std::map<std::string, int> kinds;
    for (const int slot : seated)
      for (const auto& [kind, n] : watch[static_cast<size_t>(slot)].tasks) kinds[kind] += n;
    std::vector<std::string> cols{"bot"};
    for (const auto& [kind, n] : kinds) cols.push_back(kind);
    gl::LabTable tasks{"Each bot's time alive by team task", cols, {}};
    for (const int slot : seated) {
      const Watch& w = watch[static_cast<size_t>(slot)];
      int all = 0;
      for (const auto& [kind, n] : w.tasks) all += n;
      std::vector<std::string> row{
          ge::gen3::clean_text(ge::gen3::info_get(s.game.user_info[slot], "name"))};
      for (const auto& [kind, n] : kinds) {
        const auto it = w.tasks.find(kind);
        row.push_back(fixed(all > 0 && it != w.tasks.end() ? 100.0 * it->second / all : 0, 0) +
                      "%");
      }
      tasks.rows.push_back(row);
    }
    lab.table(tasks);
  }
  lab.metric("bots", static_cast<double>(seated.size()), "bots");
  lab.metric("own-minds", minds, "bots");
  lab.metric("score", score, "frags");
  lab.metric("firing", firing, "frames");
  lab.metric("hit-share", shots > 0 ? hits / shots : 0, "share");
  for (int32_t n = 1; n < gc::kQ3WeaponCount; ++n)  // frames fired by weapon number
    if (firing_with[static_cast<size_t>(n)] > 0)
      lab.metric("firing.weapon" + std::to_string(n), firing_with[static_cast<size_t>(n)],
                 "frames");
  if (s.brains) {  // what the settings that teach them more came to (bot_walls and its fellows)
    const sv::Q3SharedTricks& t = s.brains->tricks;
    if (t.on.walls) {
      lab.metric("walls.watched", static_cast<double>(t.walls.all.size()), "doors");
      lab.metric("walls.opened-for", t.count.opened_for, "times");
      lab.metric("walls.shut", t.walls.shuts, "times");
    }
    if (t.on.grenades) {
      lab.metric("grenades.lobbed", t.count.lobbed, "thoughts");
      lab.metric("grenades.held-fire", t.count.held_fire, "looks");
      lab.metric("grenades.left-ground", t.count.left_ground, "thoughts");
      lab.metric("grenades.waited", t.count.waited, "thoughts");
    }
    if (t.on.unstick) {
      lab.metric("unstick.feet", t.count.feet, "times");
      lab.metric("unstick.another-way", t.count.other_ways, "times");
      lab.metric("unstick.another-item", t.count.other_goals, "times");
    }
  }
  lab.metric("in-battle", alive > 0 ? fighting / alive : 0, "share");
  // The match log's deaths by their cause (a frag, the bot's own blast, the map: a fall, lava,
  // the void) and its pickups: a bot map that leads bots astray shows here first.
  double frags = 0, own = 0, world = 0, pickups = 0;
  std::map<std::string, double> world_by;  // the map's deaths by how
  // The map's own ways to die, by the log's means number (the rest by number).
  const std::map<std::string, std::string> kHow{{"14", "drowned"}, {"15", "slime"}, {"16", "lava"},
                                                {"17", "crushed"}, {"19", "fall"},  {"22", "hurt"}};
  for (std::string_view rest = s.game.log; !rest.empty();) {
    const size_t end = std::min(rest.find('\n'), rest.size());
    const std::string_view line = rest.substr(0, end);
    rest.remove_prefix(std::min(end + 1, rest.size()));
    if (line.find(" Item: ") != std::string_view::npos) pickups++;
    const size_t at = line.find(" Kill: ");
    if (at == std::string_view::npos) continue;
    const std::vector<std::string_view> words = ge::gen3::split_words(line.substr(at + 7));
    if (words.size() < 2) continue;
    const int killer = std::atoi(std::string(words[0]).c_str());
    const int victim = std::atoi(std::string(words[1]).c_str());
    if (killer == gc::kQ3EntityWorld) {
      world++;
      if (words.size() > 2) {
        const std::string means(words[2].substr(0, words[2].find(':')));
        const auto how = kHow.find(means);
        world_by[how != kHow.end() ? how->second : "means" + means]++;
      }
    } else if (killer == victim)
      own++;
    else
      frags++;
  }
  lab.metric("deaths.frag", frags, "deaths");
  lab.metric("deaths.own", own, "deaths");
  lab.metric("deaths.world", world, "deaths");
  for (const auto& [how, count] : world_by) lab.metric("deaths.world." + how, count, "deaths");
  lab.metric("pickups", pickups, "items");
  lab.metric("chat-lines", static_cast<double>(said.size()), "lines");
  if (s.brains) {
    lab.metric("air-goals", s.brains->air_goals, "goals");
    lab.metric("crusher-shots", s.brains->crusher_shots, "frames");
  }
  if (teams) {
    lab.metric("team.red", s.game.level.team_scores[gc::kQ3TeamRed], "points");
    lab.metric("team.blue", s.game.level.team_scores[gc::kQ3TeamBlue], "points");
    if (obelisk_least[0] >= 0) lab.metric("obelisk.red.least", obelisk_least[0], "health");
    if (obelisk_least[1] >= 0) lab.metric("obelisk.blue.least", obelisk_least[1], "health");
  }
  lab.table({"where the bots died (the way: its kind, from area > to area, where it starts)",
             {"bot", "time (s)", "place", "mood", "the last way out of a harmless area"},
             died});
  gl::LabTable chat{"what the bots said", {"line"}, {}};
  for (const std::string& line : said) chat.rows.push_back({line});
  lab.table(chat);
  gl::LabTable console{"the server's console, the last 12 lines", {"line"}, {}};
  for (size_t i = s.console.size() > 12 ? s.console.size() - 12 : 0; i < s.console.size(); ++i)
    console.rows.push_back({s.console[i]});
  lab.table(console);

  // The moods' shares of the bots' live frames, a bar each.
  constexpr int kBarW = 520, kLabelW = 130, kRowH = 28;
  gl::Picture bars =
      gl::create_picture(kLabelW + kBarW + 90, 44 + kRowH * static_cast<int>(kMoods.size()),
                         gl::Rgba{16, 20, 28, 255});
  gl::draw_text(bars, 10, 10, "SHARE OF LIVE FRAMES IN EACH MOOD", gl::Rgba{230, 230, 230, 255}, 2);
  for (size_t k = 0; k < kMoods.size(); ++k) {
    const int y = 44 + static_cast<int>(k) * kRowH;
    const double part = alive > 0 ? share[k] / alive : 0;
    gl::draw_text(bars, 10, y + 6, kMoods[k].name, gl::Rgba{200, 200, 200, 255}, 1);
    gl::fill_rect(bars, kLabelW, y + 3, kBarW * part, kRowH - 8, kMoods[k].colour);
    gl::draw_text(bars, kLabelW + static_cast<int>(kBarW * part) + 6, y + 6,
                  fixed(100 * part, 0) + "%", gl::Rgba{200, 200, 200, 255}, 1);
  }
  lab.shot({"moods",
            "WHAT THE BOTS' MINDS WERE DOING",
            "The share of every bot's live frames spent in each mood of its brain.",
            "time split between seeking items and fighting, chasing and running off; not a bot "
            "seeking all match long",
            {{"in battle", fixed(alive > 0 ? 100 * fighting / alive : 0, 0) + "%"}}},
           bars);

  // What the bots said, a line each, when anything was said.
  if (!said.empty()) {
    constexpr int kLineH = 16;
    constexpr size_t kMostLines = 60;  // the rest are in the table
    const size_t shown = std::min(said.size(), kMostLines);
    gl::Picture lines =
        gl::create_picture(900, 44 + kLineH * static_cast<int>(shown), gl::Rgba{16, 20, 28, 255});
    gl::draw_text(lines, 10, 10, "WHAT THE BOTS SAID", gl::Rgba{230, 230, 230, 255}, 2);
    for (size_t i = 0; i < shown; ++i)
      gl::draw_text(lines, 10, 44 + static_cast<int>(i) * kLineH, said[i].substr(0, 108),
                    gl::Rgba{200, 220, 200, 255}, 1);
    lab.shot({"chat",
              "WHAT THE BOTS SAID",
              "Every chat line of the match with its time, from the characters' chat files.",
              "a line now and then: on a kill or a death, when hit; no line said again "
              "within 20 seconds",
              {{"lines", std::to_string(said.size())}}},
             lines);
  }

  lb::Plan plan = lb::plan_of(*spec.brushes);
  for (size_t i = 0; i < seated.size(); ++i) {
    const int slot = seated[i];
    const Watch& w = watch[static_cast<size_t>(slot)];
    const gl::Rgba colour = lb::kSeatColours[i % 8];
    for (size_t k = 1; k < w.path.size(); k++) {
      const sh::Vec3f a = w.path[k - 1], b = w.path[k];
      if (std::max(std::abs(a.x - b.x), std::abs(a.y - b.y)) > 400) continue;  // a teleport
      gl::draw_line(plan.picture, plan.px(a.x), plan.py(a.y), plan.px(b.x), plan.py(b.y), colour);
    }
    for (const sh::Vec3f d : w.deaths_at)
      gl::draw_ring(plan.picture, plan.px(d.x), plan.py(d.y), 5, colour);
    gl::draw_text(plan.picture, 8 + static_cast<int>(i) * 90, 6,
                  ge::gen3::clean_text(ge::gen3::info_get(s.game.user_info[slot], "name")), colour,
                  2);
  }
  lab.shot({"paths",
            std::to_string(seated.size()) + " OF QUAKE III ARENA'S OWN BOTS ON " + spec.name,
            "Every bot's place every eighth step of the match on the map's floors (brighter is "
            "higher), and a ring where it died.",
            "trails over the map's floors and up its jump pads, not a bot standing where it "
            "spawned",
            {{"score", fixed(score, 0)}, {"own minds", std::to_string(minds)}}},
           plan.picture);

  if (minds < static_cast<int>(seated.size()))
    lab.fail(std::to_string(static_cast<int>(seated.size()) - minds) +
                 " bots were seated without their own brain",
             "Read the server's console table above for why, then q3_brain_seat in "
             "games/q3/server/q3_brain.cpp. Skill: bots.");
  else if (still > 0)
    lab.fail(std::to_string(still) + " bots ran less than 200 units",
             "Read the moods in games/q3/server/q3_brain_moods.cpp and the hands in q3_brain.cpp. "
             "Skill: bots.");
  else if (firing == 0)
    lab.fail("no bot fired",
             "Read q3_brain_trigger in games/q3/server/q3_brain_fight.cpp. Skill: bots.");
}

const gl::LabSpec kSpec{
    "se-q3-brain",
    gl::LabKind::drive,
    "game:shooters_edge",
    "Quake III Arena's own bots on the game's own rules, played by its own bot brain",
    "bots",
    "Do the game's own bots walk to items, fight, chase and run off on its maps under our rules, "
    "as they do through a mod's rules?",
    {{"seconds", "60", "seconds of free for all"},
     {"pack", "", "a pack of the game's (pak0.pk3) to read --map and the bot folder from"},
     {"files", "", "the game's later packs over --pack, a comma apart, the last winning"},
     {"folder", "", "the game folder played (missionpack: Team Arena's game on these rules)"},
     {"map", "q3dm17", "the map played"},
     {"addbot", "sarge 3,doom 3,xaero 3", "bots asked for, as addbot takes them"},
     {"set", "", "server settings set first, a semicolon apart (bot_fastchat 1)"},
     {"seed", "11", "the match's seed"}},
    "--seconds=5",
    run,
};
GE_LAB(kSpec);

}  // namespace
