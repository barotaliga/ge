// LAB `se-q3-mod-bots`: A MOD'S OWN BOTS IN ITS OWN MATCH. A mod's compiled rules (`--module`: a
// pack holding vm/qagame.qvm, or the file itself) play `--seconds` of free for all on `--map` from
// `--pack`, the game's files read from `--pack` and the packs `--files` lays over it, and the
// server's console asks the rules for each bot `--addbot` names (a comma between bots, as the
// console's `addbot` takes them: `sarge 3,doom 3`). The rules seat their bots themselves, and
// the bots play through the bots' library this server answers (games/q3/server/q3_mod_bots.hpp).
// The table is the scoreboard with each bot's distance run; the picture is the map from above with
// every bot's path and every death; the second table is what the bots said. Without `--module`
// the lab plays nothing and says so. Every number is deterministic.
//
// ge:summary Lab: a mod's own Quake III Arena bots in its own match, through the bots' library
// ge:keywords lab q3 mod-bots se-q3-mod-bots qagame addbot bots-library hosted-module q3dm17
// ge:keywords plan-view paths deaths bot-chat scoreboard
// ge:skill bots quakec labs
// ge:test tests/shooters_edge_q3_mod_host_test.cpp
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "core/num_text.hpp"
#include "gen3/text.hpp"
#include "lab/lab.hpp"
#include "lab/raster.hpp"
#include "shooters_edge/games/q3/labs/q3_lab_maps.hpp"
#include "shooters_edge/games/q3/server/q3_mod_host.hpp"
#include "shooters_edge/games/q3/server/q3_server.hpp"
#include "vfs/zip.hpp"

namespace {

namespace gc = ge::classic;
namespace gl = ge::lab;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;
namespace lb = shooters_edge::labs;

std::string fixed(double v, int places) { return ge::core::num::to_fixed(v, places); }

// The words of `list`, cut at its commas.
std::vector<std::string> cut(std::string_view list) {
  std::vector<std::string> out;
  while (!list.empty()) {
    const size_t comma = std::min(list.find(','), list.size());
    if (comma > 0) out.emplace_back(list.substr(0, comma));
    list.remove_prefix(std::min(comma + 1, list.size()));
  }
  return out;
}

// The mod's rules: a .qvm file, or the vm/qagame.qvm a pack holds; false with the lab failed.
bool module_of(gl::Lab& lab, const std::string& path, std::vector<uint8_t>& out) {
  std::vector<uint8_t> file;
  std::string error;
  if (!lb::read_whole(path, file)) {
    lab.fail("the module " + path + " does not read",
             "Pass --module=<a mod's pack or its vm/qagame.qvm>. Skill: quakec.");
    return false;
  }
  if (path.ends_with(".qvm")) {
    out = std::move(file);
    return true;
  }
  ge::vfs::Zip zip;
  if (ge::vfs::read_zip(file, &zip, &error))
    for (const ge::vfs::ZipEntry& entry : zip.entries)
      if (entry.name == "vm/qagame.qvm" && ge::vfs::zip_unpack(file, entry, &out, &error))
        return true;
  lab.fail("the pack " + path + " holds no vm/qagame.qvm that reads",
           "Pass --module=<a mod's pack or its vm/qagame.qvm>. Skill: quakec.");
  return false;
}

struct Watch {
  std::vector<sh::Vec3f> path, deaths_at;
  double run = 0;  // units moved while alive
  int deaths = 0;
  bool was_alive = false, seen = false;
  sh::Vec3f last;
  // The task the mod's brain reports for it (`bot_report 1`: its bot info string's action, the
  // words before a goal's name), sampled every 8 frames alive.
  std::map<std::string, int> tasks;
};

constexpr int32_t kBotInfoString = 25;  // the first player's bot info string

// The action of a bot info string (`l\<leader>\c\<carrying>\a\<action>`) without its goal.
std::string task_of(std::string_view info) {
  const size_t at = info.find("\\a\\");
  if (at == std::string_view::npos) return {};
  std::string_view action = info.substr(at + 3);
  for (const std::string_view kind :
       {"roaming", "defending", "accompanying", "helping", "getting item", "killing",
        "capturing flag", "rushing base", "returning flag", "camping", "patrolling"})
    if (action.starts_with(kind)) return std::string(kind);
  return std::string(action);
}

void run(gl::Lab& lab) {
  const std::string module_path = lab.arg("module");
  if (module_path.empty()) {
    lab.note("No --module given: no mod's rules to play, so no bots play.");
    return;
  }
  std::vector<uint8_t> module;
  if (!module_of(lab, module_path, module)) return;
  sv::MapSpec spec;
  if (!lb::match_map(lab, spec)) return;
  // The game's files: the last pack named first, the map's pack under them all.
  const auto read = lb::packs_reader(lab.arg("pack"), lab.arg("files"));

  sv::Q3ServerOptions opt;
  opt.seed = 11;
  opt.read = read;
  std::unique_ptr<sv::Q3Server> server = sv::make_q3_server(opt);
  sv::Q3Server& s = *server;
  sv::Q3ModHost host;
  host.cvars = &s.cvars;
  host.read = read;
  host.seat_bot = [&s] { return sv::q3_take_bot_slot(s); };
  host.free_bot = [&s](int32_t slot) { sv::q3_give_back_bot_slot(s, slot); };
  std::string error;
  if (!sv::q3_mod_take(s.game, module, std::move(host), error)) {
    lab.fail("the mod's rules do not load: " + error,
             "Pass --module=<a mod's pack or its vm/qagame.qvm>. Skill: quakec.");
    return;
  }
  sv::RulesRunner r = sv::q3_runner(std::move(server));
  r.console("fraglimit 0");
  r.console("timelimit 0");
  for (std::string_view rest = lab.arg("set"); !rest.empty();) {  // settings, a semicolon apart
    const size_t at = std::min(rest.find(';'), rest.size());
    r.console(std::string(rest.substr(0, at)));
    rest.remove_prefix(std::min(at + 1, rest.size()));
  }
  if (!r.start(spec, error)) {
    lab.fail("the mod's rules did not start " + spec.name + ": " + error,
             "Read the reason above. Skill: quakec.");
    return;
  }
  for (const std::string& words : cut(lab.arg("addbot"))) r.console("addbot " + words);

  const double seconds = lab.arg_num("seconds");
  const int32_t end_ms = s.time_ms + static_cast<int32_t>(seconds * 1000);
  std::vector<Watch> watch(sh::kMaxClients);
  std::vector<std::string> said;
  for (int frame = 0; s.time_ms < end_ms; ++frame) {
    r.frame(nullptr, 0);
    if (!s.stop_reason.empty()) {
      lab.fail("the mod's rules stopped: " + s.stop_reason,
               "Read the reason above, then games/q3/server/q3_mod_bots.cpp's call named in it. "
               "Skill: quakec.");
      return;
    }
    // A line said reaches every player one by one: it is counted as the first bot hears it.
    int hearer = -1;
    for (int slot = 0; slot < sh::kMaxClients && hearer < 0; ++slot)
      if (s.clients[slot].own_bot) hearer = slot;
    for (const sv::Q3ClientText& text : s.sent)
      if ((text.client == -1 || text.client == hearer) && text.text.starts_with("chat "))
        said.push_back(text.text.substr(5));
    s.sent.clear();
    for (int slot = 0; slot < sh::kMaxClients; ++slot) {
      if (!s.clients[slot].own_bot) continue;
      Watch& w = watch[static_cast<size_t>(slot)];
      const gc::Q3PlayerState& ps = s.game.clients[slot].ps;
      const sh::Vec3f at{ps.origin[0], ps.origin[1], ps.origin[2]};
      const bool alive = ps.stats[gc::kQ3StatHealth] > 0;
      if (w.was_alive && !alive) {
        w.deaths++;
        w.deaths_at.push_back(at);
      }
      if (alive && w.seen && w.was_alive) {
        const float dx = at.x - w.last.x, dy = at.y - w.last.y, dz = at.z - w.last.z;
        const double step = std::sqrt(dx * dx + dy * dy + dz * dz);
        if (step < 200) w.run += step;  // more is a teleport or a respawn
      }
      w.was_alive = alive;
      w.seen = true;
      w.last = at;
      if (alive && frame % 8 == 0) w.path.push_back(at);
      if (alive && frame % 8 == 0) {
        const std::string task = task_of(s.game.config[size_t(kBotInfoString + slot)]);
        if (!task.empty()) w.tasks[task]++;
      }
    }
  }

  gl::LabTable table{"the mod's bots after " + fixed(seconds, 0) + " s on " + spec.name,
                     {"slot", "bot", "score", "deaths", "units run"},
                     {}};
  int bots = 0, still = 0;
  double score = 0, run_all = 0;
  std::vector<int> seated;
  for (int slot = 0; slot < sh::kMaxClients; ++slot) {
    if (!s.clients[slot].own_bot) continue;
    seated.push_back(slot);
    const Watch& w = watch[static_cast<size_t>(slot)];
    const std::string name =
        ge::gen3::clean_text(ge::gen3::info_get(s.game.user_info[slot], "name"));
    const int points = s.game.clients[slot].ps.persistant[gc::kQ3PersScore];
    bots++;
    score += points;
    run_all += w.run;
    if (w.run < 200) still++;
    table.rows.push_back({std::to_string(slot), name, std::to_string(points),
                          std::to_string(w.deaths), fixed(w.run, 0)});
    lab.metric("bot." + name + ".score", points, "frags");
    lab.metric("bot." + name + ".deaths", w.deaths, "deaths");
    lab.metric("bot." + name + ".run", w.run, "units");
  }
  lab.table(table);
  std::map<std::string, int> kinds;  // what `bot_report 1` showed, for every bot
  for (const Watch& w : watch)
    for (const auto& [kind, n] : w.tasks) kinds[kind] += n;
  if (!kinds.empty()) {
    std::vector<std::string> cols{"bot"};
    for (const auto& [kind, n] : kinds) cols.push_back(kind);
    gl::LabTable tasks{"Each bot's time alive by the task its brain reports", cols, {}};
    for (int slot = 0; slot < sh::kMaxClients; ++slot) {
      const Watch& w = watch[static_cast<size_t>(slot)];
      int all = 0;
      for (const auto& [kind, n] : w.tasks) all += n;
      if (all == 0) continue;
      std::vector<std::string> row{
          ge::gen3::clean_text(ge::gen3::info_get(s.game.user_info[slot], "name"))};
      for (const auto& [kind, n] : kinds) {
        const auto it = w.tasks.find(kind);
        row.push_back(fixed(it != w.tasks.end() ? 100.0 * it->second / all : 0, 0) + "%");
      }
      tasks.rows.push_back(row);
    }
    lab.table(tasks);
  }
  lab.metric("bots", bots, "bots");
  lab.metric("score", score, "frags");
  lab.metric("run", run_all, "units");
  lab.metric("chat-lines", static_cast<double>(said.size()), "lines");
  // A team game's scores, as the rules hand them to every client (empty in free for all).
  const std::string& red = s.game.config[sv::kQ3CsScores1];
  const std::string& blue = s.game.config[sv::kQ3CsScores2];
  if (ge::gen3::info_get(s.game.config[sv::kQ3CsServerInfo], "g_gametype") != "0") {
    lab.metric("team.red", std::atoi(red.c_str()), "points");
    lab.metric("team.blue", std::atoi(blue.c_str()), "points");
  }
  gl::LabTable chat{"what the bots said, the first 12 lines", {"line"}, {}};
  for (size_t i = 0; i < said.size() && i < 12; ++i) chat.rows.push_back({said[i]});
  lab.table(chat);
  gl::LabTable console{"the server's console, the last 16 lines", {"line"}, {}};
  for (size_t i = s.console.size() > 16 ? s.console.size() - 16 : 0; i < s.console.size(); ++i)
    console.rows.push_back({s.console[i]});
  lab.table(console);

  // The map from above: each bot's path in its colour and a ring where it died.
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
            std::to_string(bots) + " OF THE MOD'S BOTS ON " + spec.name + ", FROM ABOVE",
            "Every bot the mod's rules seated, its place every eighth server frame on the map's "
            "floors (brighter is higher), and a ring where it died.",
            "trails over the map's floors and up its jump pads, not a bot standing where it "
            "spawned",
            {{"bots", std::to_string(bots)}, {"score", fixed(score, 0)}}},
           plan.picture);

  if (bots == 0)
    lab.fail(
        "the mod's rules seated no bot",
        "Read the server's console table above, then seat_bot in games/q3/server/q3_mod_host.cpp "
        "and q3_take_bot_slot in games/q3/server/q3_server.cpp. Skill: quakec.");
  else if (still > 0)
    lab.fail(std::to_string(still) + " of the mod's bots ran less than 200 units",
             "Read the move calls in games/q3/server/q3_mod_bots.cpp (move_to_goal) and the bot's "
             "command run as its think (bot_calls in q3_mod_host.cpp). Skill: bots.");
}

const gl::LabSpec kSpec{
    "se-q3-mod-bots",
    gl::LabKind::drive,
    "game:shooters_edge",
    "a mod's own Quake III Arena bots in its own match, through the bots' library",
    "bots",
    "Does a hosted mod's addbot seat a bot that moves, fights and talks in its match?",
    {{"seconds", "60", "seconds of the match"},
     {"module", "", "a mod's pack holding vm/qagame.qvm, or the file (none: nothing plays)"},
     {"pack", "", "a pack of the game's (pak0.pk3) to read --map and the game's files from"},
     {"files", "", "more packs read over --pack, a comma between them, the last first"},
     {"map", "q3dm17", "the map played"},
     {"addbot", "sarge 3,doom 3,xaero 3", "bots asked for, as addbot takes them"},
     {"set", "", "server settings set before the map starts, a semicolon apart (g_gametype 5)"}},
    "--seconds=5",
    run,
};
GE_LAB(kSpec);

}  // namespace
