// LAB `se-said-places`: THE PLACES PLAYERS NAME WHERE THEY STAND (docs/goals/M82.md § M82h).
// Every recording under `--demos` (multiview and client recordings) read for the team lines that
// say where their speaker is ("water safe", "lost [0-1] water", a status bind's "[tele] 0/100
// rl:5", "took ra", "help [mound]"), each kept with the spot the speaker stood on
// (client/chat/said_places.hpp). Then, a map:
//
// 1. WHAT A NAME IS IN A KNOWN FILE: for each name players used that the map's known place-name
//    file (`--locs`) lacks, the known places nearest where they stood when they said it, by lines.
// 2. OUR OWN FILE: the names' spots as a place-name file's points (points of one name within
//    `--radius` merged at their middle, kept with `--least` lines of `--speakers` players,
//    dropped where the known file already has that name), written as `<map>.loc` under
//    `--write-locs` when one is named.
//
// `--said=<file>` writes the lines read as a table (map, speaker, name, x, y, z, t, line) and
// `--from=<file,file>` reads such tables instead of recordings, so a big folder is read in
// shards side by side and put together in one run. With neither `--demos` nor `--from`: a
// written match whose players say where they are. Deterministic: the digest holds the counts.
//
// ge:summary Lab se-said-places: places players name where they stand, off team lines; names
// ge:summary matched to a known place-name file; place-name files of our own built of them
// ge:keywords lab se-said-places said-places status-teamsay loc-file locs-store build_locs
// ge:keywords names_in_known team-lines place-names
// ge:skill shooterbots bots labs
// ge:test tests/shooters_edge_said_places_test.cpp
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "core/num_text.hpp"
#include "lab/lab.hpp"
#include "shooters_edge/classic/locs.hpp"
#include "shooters_edge/client/chat/said_places.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/games/q1/client/q1_demo_write.hpp"
#include "shooters_edge/labs/move_study.hpp"

namespace {

namespace gl = ge::lab;
namespace sh = ge::shooter;
namespace cl = shooters_edge::client;
namespace la = shooters_edge::labs;
using ge::core::num::to_fixed;

std::vector<std::string> split_list(const std::string& list) {
  std::vector<std::string> out;
  std::stringstream in(list);
  for (std::string part; std::getline(in, part, ',');)
    if (!part.empty()) out.push_back(part);
  return out;
}

// The written match: three players, their lines, one name the known file has.
std::vector<uint8_t> written_match() {
  cl::MatchScript m;
  m.frames = 80;
  const auto player = [](const std::string& name, sh::Vec3f at) {
    cl::MatchPlayer p;
    p.name = name;
    p.origins = {at};
    return p;
  };
  m.players = {player("alice", {100, 100, 24}), player("bob", {130, 90, 24}),
               player("carl", {900, 0, 24})};
  m.printed = {{10, "(alice): water safe\n"},       {20, "(bob): lost [0-1] water\n"},
               {30, "(carl): [tele] 0/100 rl:5\n"}, {40, "(carl): tele safe\n"},
               {50, "(alice): took ra\n"},          {60, "(bob): took ra\n"}};
  return cl::write_multiview_match(m);
}

bool read_table(const std::string& path, std::vector<cl::SaidPlace>& out) {
  std::ifstream in(path);
  if (!in) return false;
  for (std::string line; std::getline(in, line);) {
    std::vector<std::string> f;
    std::stringstream cells(line);
    for (std::string c; std::getline(cells, c, '\t');) f.push_back(c);
    if (f.size() < 7 || f[0] == "map") continue;
    out.push_back({f[0],
                   f[1],
                   f[2],
                   {std::stof(f[3]), std::stof(f[4]), std::stof(f[5])},
                   std::stod(f[6]),
                   f.size() > 7 ? f[7] : std::string()});
  }
  return true;
}

void run(gl::Lab& lab) {
  const std::string dir = lab.arg("demos"), out_dir = lab.arg("write-locs"),
                    locs_dir = lab.arg("locs");
  const float radius = static_cast<float>(lab.arg_num("radius"));
  const int least = static_cast<int>(lab.arg_num("least"));
  const int speakers_least = static_cast<int>(lab.arg_num("speakers"));
  const int part = static_cast<int>(lab.arg_num("part"));
  const int parts = std::max(1, static_cast<int>(lab.arg_num("parts")));
  std::vector<cl::SaidPlace> said;
  int read = 0, broken = 0;
  const std::vector<std::string> from = split_list(lab.arg("from"));
  for (const std::string& path : from)
    if (!read_table(path, said)) {
      lab.fail("se-said-places: the table " + path + " does not open",
               "next: pass --from=<tables an earlier run wrote with --said>");
      return;
    }
  std::vector<std::string> paths;
  if (!dir.empty()) {
    std::error_code ec;
    for (std::filesystem::recursive_directory_iterator it(dir, ec), end; !ec && it != end;
         it.increment(ec))
      if (it->is_regular_file()) paths.push_back(it->path().string());
    if (ec) {
      lab.fail("se-said-places: the folder " + dir + " does not list: " + ec.message(),
               "next: pass --demos=<a folder of recordings>");
      return;
    }
    std::sort(paths.begin(), paths.end());
  }
  const bool written = dir.empty() && from.empty();
  const size_t count = written ? 1 : paths.size();
  for (size_t i = 0; i < count; ++i) {
    if (!written && static_cast<int>(i % static_cast<size_t>(parts)) != part) continue;
    cl::Demo d;
    std::string error;
    const bool opened =
        cl::open_demo(written ? written_match() : la::read_whole(paths[i]), d, error);
    if (!opened || !cl::said_places(d, said, error)) {
      if (broken++ < 3) lab.note("skipped " + (written ? "the match" : paths[i]) + ": " + error);
      continue;
    }
    ++read;
  }

  const std::string said_path = lab.arg("said");
  if (!said_path.empty()) {
    std::ofstream table(said_path, std::ios::trunc);
    table << "map\tspeaker\tname\tx\ty\tz\tt\tline\n";
    for (const cl::SaidPlace& p : said)
      table << p.map << '\t' << p.speaker << '\t' << p.name << '\t' << to_fixed(p.at.x, 1) << '\t'
            << to_fixed(p.at.y, 1) << '\t' << to_fixed(p.at.z, 1) << '\t' << to_fixed(p.t, 2)
            << '\t' << p.line << '\n';
    if (!table) {
      lab.fail("se-said-places: the table " + said_path + " does not open for writing",
               "next: pass --said=<a path in a folder that exists>");
      return;
    }
  }

  std::map<std::string, int> by_map;
  std::set<std::string> speakers;
  for (const cl::SaidPlace& p : said) {
    ++by_map[p.map];
    speakers.insert(p.speaker);
  }
  gl::LabTable names{
      "names players used that the known file lacks, and the known places nearest "
      "where they stood (lines)",
      {"map", "name", "lines", "nearest known places"},
      {}};
  gl::LabTable maps{"a map's lines, names and the places of our own file",
                    {"map", "lines", "names", "known names", "our places", "our lines"},
                    {}};
  int built_places = 0, unknown_lines = 0;
  for (const auto& [map, lines] : by_map) {
    sh::Locs known;
    if (!locs_dir.empty()) {
      const std::vector<uint8_t> text =
          la::read_whole(std::string(locs_dir).append("/").append(map).append(".loc"));
      ge::classic::parse_locs(
          std::string_view(reinterpret_cast<const char*>(text.data()), text.size()), known);
    } else if (written) {
      ge::classic::parse_locs("800 800 192 water\n7200 0 192 tele\n", known);
    }
    std::set<std::string> folded, known_folded;
    for (const cl::SaidPlace& p : said)
      if (p.map == map) folded.insert(cl::fold_place(p.name));
    for (const std::string& f : folded)
      for (const sh::Loc& k : known.points)
        if (cl::fold_place(k.name) == f) {
          known_folded.insert(f);
          break;
        }
    int shown = 0;
    for (const cl::NameInKnown& n : cl::names_in_known(said, map, known)) {
      unknown_lines += n.lines;
      if (shown++ >= 12 || n.lines < 2) continue;
      std::string near;
      for (size_t k = 0; k < n.known.size() && k < 3; ++k)
        near += (k > 0 ? ", " : "") + (n.known[k].first.empty() ? "(none)" : n.known[k].first) +
                " " + std::to_string(n.known[k].second);
      names.rows.push_back({map, n.name, std::to_string(n.lines), near});
    }
    const std::vector<cl::BuiltPlace> built =
        cl::build_locs(said, map, known, radius, least, speakers_least);
    int built_lines = 0;
    sh::Locs ours;
    for (const cl::BuiltPlace& b : built) {
      built_lines += b.lines;
      ge::classic::add_loc(ours, b.loc.at, b.loc.raw);
    }
    built_places += static_cast<int>(built.size());
    maps.rows.push_back({map, std::to_string(lines), std::to_string(folded.size()),
                         std::to_string(known_folded.size()), std::to_string(built.size()),
                         std::to_string(built_lines)});
    if (!out_dir.empty() && !built.empty()) {
      const std::string path = std::string(out_dir).append("/").append(map).append(".loc");
      std::ofstream file(path, std::ios::trunc);
      file << ge::classic::locs_text(ours);
      if (!file) {
        lab.fail("se-said-places: " + path + " does not open for writing",
                 "next: pass --write-locs=<a folder that exists>");
        return;
      }
    }
  }
  lab.table(maps);
  lab.table(names);
  lab.metric("said.recordings", read, "count");
  lab.metric("said.lines", static_cast<double>(said.size()), "count");
  lab.metric("said.speakers", static_cast<double>(speakers.size()), "count");
  lab.metric("said.maps", static_cast<double>(by_map.size()), "count");
  lab.metric("said.unknown-lines", unknown_lines, "count");
  lab.metric("said.our-places", built_places, "count");
  if (broken > 0) lab.note(std::to_string(broken) + " recordings did not read");
}

const gl::LabSpec kSpec{
    "se-said-places",
    gl::LabKind::sim,
    "game:shooters_edge",
    "games/shooters_edge/client/chat/said_places.hpp "
    "(games/shooters_edge/labs/se_said_places_lab.cpp)",
    "bots",
    "Where do players stand when their team lines say where they are, what is each name they use "
    "in a known place-name file, and what place-name file of our own do their lines make?",
    {
        {"demos", "", "a folder of recordings (empty: a written match)"},
        {"from", "", "tables written by --said (comma-separated), read instead of recordings"},
        {"said", "", "a path: the lines read written as a table"},
        {"locs", "", "a folder of known <map>.loc files"},
        {"write-locs", "", "a folder: our own <map>.loc files written there"},
        {"radius", "256", "units: points of one name this near are one place"},
        {"least", "2", "lines a place of our own needs"},
        {"speakers", "2", "players a place of our own needs said it"},
        {"part", "0", "with --parts: read only the recordings whose number modulo it is this"},
        {"parts", "1", "read every this many recordings (side-by-side runs)"},
    },
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
