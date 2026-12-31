// LAB `se-q3-vmprofile`: WHERE A MOD'S RULES SPEND THEIR TIME. A mod's compiled rules (`--module`:
// a pack holding vm/qagame.qvm, or the file itself) play `--seconds` of free for all on `--map`
// from `--pack` with the bots `--addbot` names, between the server's two `vmprofile` words
// (kits/gen3/vm_words.hpp): the first starts the count, the second prints each function's share
// of the instructions run. A function is named from `--symbols` (the module's `qagame.map`, or a
// pack holding `vm/qagame.map`) when given. The tables are `vminfo` and `vmprofile` as the console
// prints them; the pictures are the shares as bars and the map from above with the bots' paths.
// Without `--module` the lab plays nothing and says so. Every number is deterministic.
//
// ge:summary Lab: a hosted Quake III Arena mod's time by function through vminfo and vmprofile
// ge:keywords lab q3 vmprofile vminfo se-q3-vmprofile qagame module-profile symbol-map q3dm17
// ge:skill quakec labs
// ge:test tests/gen3_vm_words_test.cpp
#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "core/num_text.hpp"
#include "gen3/text.hpp"
#include "gen3/vm_words.hpp"
#include "lab/lab.hpp"
#include "lab/raster.hpp"
#include "quakec/qvm.hpp"
#include "shooters_edge/games/q3/labs/q3_lab_maps.hpp"
#include "shooters_edge/games/q3/server/q3_mod_host.hpp"
#include "shooters_edge/games/q3/server/q3_server.hpp"
#include "vfs/zip.hpp"

namespace {

namespace gc = ge::classic;
namespace gl = ge::lab;
namespace gp = ge::quakec;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;
namespace lb = shooters_edge::labs;

std::string fixed(double v, int places) { return ge::core::num::to_fixed(v, places); }

std::vector<std::string> cut(std::string_view list) {
  std::vector<std::string> out;
  while (!list.empty()) {
    const size_t comma = std::min(list.find(','), list.size());
    if (comma > 0) out.emplace_back(list.substr(0, comma));
    list.remove_prefix(std::min(comma + 1, list.size()));
  }
  return out;
}

// `name` out of a file: the file itself when it ends `ending`, else the entry `name` of the pack.
bool file_of(const std::string& path, std::string_view ending, std::string_view name,
             std::vector<uint8_t>& out) {
  std::vector<uint8_t> file;
  if (!lb::read_whole(path, file)) return false;
  if (path.ends_with(ending)) {
    out = std::move(file);
    return true;
  }
  ge::vfs::Zip zip;
  std::string error;
  if (ge::vfs::read_zip(file, &zip, &error))
    for (const ge::vfs::ZipEntry& entry : zip.entries)
      if (entry.name == name && ge::vfs::zip_unpack(file, entry, &out, &error)) return true;
  return false;
}

// The shares as bars, the heaviest at the top, each named.
gl::Picture bars(const std::vector<gp::QvmProfileRow>& rows, uint64_t total,
                 const std::map<int32_t, std::string>& names, size_t most) {
  const int w = 960, row_h = 22, top = 44;
  const size_t shown = std::min(rows.size(), most);
  gl::Picture p = gl::create_picture(w, top + int(shown) * row_h + 16, {18, 20, 26, 255});
  gl::draw_text(p, 12, 12, "INSTRUCTIONS RUN BY FUNCTION, SHARE OF ALL", {220, 220, 220, 255}, 2);
  const double widest = shown > 0 ? double(rows[0].instructions) / double(total) : 1;
  const int bar_x = 300, bar_w = w - bar_x - 90;
  for (size_t i = 0; i < shown; ++i) {
    const double share = double(rows[i].instructions) / double(total);
    const int y = top + int(i) * row_h;
    const auto named = names.find(rows[i].fn);
    const std::string who =
        named != names.end() ? named->second : "function at " + std::to_string(rows[i].fn);
    gl::draw_text(p, 12, y + 4, who.substr(0, 34), {200, 200, 200, 255}, 1);
    gl::fill_rect(p, bar_x, y + 2, std::max(1.0, bar_w * share / widest), row_h - 6,
                  lb::kSeatColours[i % 8]);
    gl::draw_text(p, bar_x + bar_w * share / widest + 6, y + 4, fixed(100 * share, 1) + "%",
                  {220, 220, 220, 255}, 1);
  }
  return p;
}

void run(gl::Lab& lab) {
  const std::string module_path = lab.arg("module");
  if (module_path.empty()) {
    lab.note("No --module given: no mod's rules to play, so there is nothing to profile.");
    return;
  }
  std::vector<uint8_t> module;
  if (!file_of(module_path, ".qvm", "vm/qagame.qvm", module)) {
    lab.fail("the module " + module_path + " does not read as vm/qagame.qvm",
             "Pass --module=<a mod's pack or its vm/qagame.qvm>. Skill: quakec.");
    return;
  }
  std::string symbols;
  if (const std::string at = lab.arg("symbols"); !at.empty()) {
    std::vector<uint8_t> bytes;
    if (!file_of(at, ".map", "vm/qagame.map", bytes)) {
      lab.fail("the symbols " + at + " do not read as vm/qagame.map",
               "Pass --symbols=<qagame.map, or a pack holding vm/qagame.map>. Skill: quakec.");
      return;
    }
    symbols.assign(bytes.begin(), bytes.end());
  }
  sv::MapSpec spec;
  if (!lb::match_map(lab, spec)) return;
  const auto packs = lb::packs_reader(lab.arg("pack"), lab.arg("files"));
  // The module's symbol file is read where the server reads it: beside the module.
  const auto read = [packs, symbols](std::string_view path, std::string& bytes) {
    if (path == "vm/qagame.map" && !symbols.empty()) {
      bytes = symbols;
      return true;
    }
    return packs(path, bytes);
  };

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
  if (!r.start(spec, error)) {
    lab.fail("the mod's rules did not start " + spec.name + ": " + error,
             "Read the reason above. Skill: quakec.");
    return;
  }
  for (const std::string& words : cut(lab.arg("addbot"))) r.console("addbot " + words);
  sv::Q3ModuleCore* core = sv::q3_mod_core(s.game);
  if (core == nullptr) {
    lab.fail("the server holds no module after taking one",
             "Read q3_mod_core in games/q3/server/q3_mod_host.cpp. Skill: quakec.");
    return;
  }
  const std::vector<std::string> started = ge::gen3::vm_profile("qagame", core);

  const double seconds = lab.arg_num("seconds");
  const int32_t end_ms = s.time_ms + static_cast<int32_t>(seconds * 1000);
  std::vector<std::vector<sh::Vec3f>> paths(sh::kMaxClients);
  for (int frame = 0; s.time_ms < end_ms; ++frame) {
    r.frame(nullptr, 0);
    if (!s.stop_reason.empty()) {
      lab.fail("the mod's rules stopped: " + s.stop_reason,
               "Read the reason above. Skill: quakec.");
      return;
    }
    s.sent.clear();
    if (frame % 8 != 0) continue;
    for (int slot = 0; slot < sh::kMaxClients; ++slot) {
      const gc::Q3PlayerState& ps = s.game.clients[slot].ps;
      if (s.clients[slot].own_bot && ps.stats[gc::kQ3StatHealth] > 0)
        paths[size_t(slot)].push_back({ps.origin[0], ps.origin[1], ps.origin[2]});
    }
  }

  // The two words as the console prints them; the shares read again for the pictures.
  const std::vector<gp::QvmProfileRow> rows = gp::qvm_profile_rows(core->vm);
  uint64_t total = 0;
  for (const gp::QvmProfileRow& row : rows) total += row.instructions;
  const size_t most = size_t(lab.arg_num("rows"));
  gl::LabTable info{"vminfo", {"line"}, {}};
  for (const std::string& line : ge::gen3::vm_info("qagame", core)) info.rows.push_back({line});
  lab.table(info);
  gl::LabTable profile{
      "vmprofile, typed again after " + fixed(seconds, 0) + " s on " + spec.name, {"line"}, {}};
  for (const std::string& line : started) profile.rows.push_back({"(first) " + line});
  for (const std::string& line : ge::gen3::vm_profile("qagame", core, most))
    profile.rows.push_back({line});
  lab.table(profile);
  lab.metric("functions", static_cast<double>(rows.size()), "functions");
  lab.metric("instructions", static_cast<double>(total), "instructions");
  if (!rows.empty())
    lab.metric("heaviest-share", 100.0 * double(rows[0].instructions) / double(total), "%");

  const std::map<int32_t, std::string> names = ge::gen3::vm_symbols(symbols);
  lab.shot(
      {"shares",
       "THE MOD'S RULES BY FUNCTION ON " + spec.name,
       "Each function's share of the instructions the mod's compiled rules ran while profiled, "
       "the heaviest first; names from the module's symbol file when one was given.",
       "a few functions (the frame, the bots' thinking, traces) carrying most of the run, "
       "every bar named",
       {{"functions", std::to_string(rows.size())}, {"instructions", std::to_string(total)}}},
      bars(rows, std::max<uint64_t>(total, 1), names, most));

  lb::Plan plan = lb::plan_of(*spec.brushes);
  int bots = 0;
  for (int slot = 0; slot < sh::kMaxClients; ++slot) {
    if (!s.clients[slot].own_bot) continue;
    const gl::Rgba colour = lb::kSeatColours[size_t(bots) % 8];
    const std::vector<sh::Vec3f>& path = paths[size_t(slot)];
    for (size_t k = 1; k < path.size(); k++) {
      const sh::Vec3f a = path[k - 1], b = path[k];
      if (std::max(std::abs(a.x - b.x), std::abs(a.y - b.y)) > 400) continue;  // a teleport
      gl::draw_line(plan.picture, plan.px(a.x), plan.py(a.y), plan.px(b.x), plan.py(b.y), colour);
    }
    gl::draw_text(plan.picture, 8 + bots * 90, 6,
                  ge::gen3::clean_text(ge::gen3::info_get(s.game.user_info[slot], "name")), colour,
                  2);
    bots++;
  }
  lab.shot({"paths",
            "THE MATCH PROFILED ON " + spec.name + ", FROM ABOVE",
            "The bots the mod's rules seated, their places every eighth server frame while the "
            "profile counted.",
            "trails over the map's floors: the match the shares measure was played",
            {{"bots", std::to_string(bots)}}},
           plan.picture);

  if (rows.empty())
    lab.fail("vmprofile counted nothing while the mod's rules played",
             "Read qvm_profile in kits/quakec/qvm.cpp and vm_profile in "
             "kits/gen3/vm_words.cpp. Skill: quakec.");
}

const gl::LabSpec kSpec{
    "se-q3-vmprofile",
    gl::LabKind::scenario,
    "game:shooters_edge",
    "a hosted Quake III Arena mod's time by function, through vminfo and vmprofile",
    "quakec",
    "Where does a mod's compiled rules spend its instructions in a match with bots?",
    {{"seconds", "20", "seconds of free for all profiled"},
     {"module", "", "a mod's pack holding vm/qagame.qvm, or the file (none: nothing plays)"},
     {"symbols", "", "the module's qagame.map, or a pack holding vm/qagame.map (none: indices)"},
     {"pack", "", "a pack of the game's (pak0.pk3) to read --map and the game's files from"},
     {"files", "", "more packs read over --pack, a comma between them, the last first"},
     {"map", "q3dm17", "the map played"},
     {"rows", "20", "functions shown before the rest are summed"},
     {"addbot", "sarge 3,doom 3", "bots asked for, as addbot takes them"}},
    "--seconds=5",
    run,
};
GE_LAB(kSpec);

}  // namespace
