// secli bots keys (bots_keys.hpp).
//
// ge:summary The bots keys command: games paired by name, keys rows a game, the keys trainer run
// ge:keywords secli bots-keys keys-rows pairing keys_games trainer report
// ge:skill agent-interface shooterbots bots
// ge:test tests/shooters_edge_mvd_keys_test.cpp
#include "shooters_edge/cli/bots_keys.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>

#include "core/json_write.hpp"
#include "core/num_text.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/mvd_keys.hpp"

namespace shooters_edge::cli {

namespace {

namespace fs = std::filesystem;
namespace gc = ge::gamecli;
namespace cl = shooters_edge::client;
namespace sh = ge::shooter;
using ge::core::json_arr;
using ge::core::json_num;
using ge::core::json_obj;
using ge::core::json_str;
using ge::core::num::to_fixed;

std::string lower(std::string s) {
  for (char& c : s)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return s;
}

bool read_bytes(const fs::path& f, std::vector<uint8_t>& out) {
  std::ifstream in(f, std::ios::binary | std::ios::ate);
  if (!in) return false;
  out.resize(static_cast<size_t>(in.tellg()));
  in.seekg(0);
  return static_cast<bool>(
      in.read(reinterpret_cast<char*>(out.data()), static_cast<std::streamsize>(out.size())));
}

std::string quoted(const std::string& s) {
  std::string out = "\"";
  for (char c : s) {
    if (c == '"' || c == '\\' || c == '$' || c == '`') out += '\\';
    out += c;
  }
  return out + "\"";
}

}  // namespace

std::vector<KeysGame> keys_games(const std::vector<std::string>& files) {
  std::map<std::string, KeysGame> games;                     // by the multiview's name
  std::vector<std::pair<std::string, std::string>> clients;  // (name, path)
  for (const std::string& f : files) {
    const fs::path p(f);
    const std::string ext = lower(p.extension().string());
    if (ext == ".mvd")
      games[p.stem().string()] = {p.stem().string(), f, {}};
    else if (ext == ".qwd")
      clients.emplace_back(p.stem().string(), f);
  }
  for (const auto& [name, path] : clients) {
    auto it = games.find(name);
    if (it == games.end()) {  // the longest multiview name it extends by `-<n>`
      size_t best = 0;
      for (auto g = games.begin(); g != games.end(); ++g) {
        const std::string& stem = g->first;
        if (stem.size() + 2 > name.size() || name.compare(0, stem.size(), stem) != 0 ||
            name[stem.size()] != '-')
          continue;
        const std::string rest = name.substr(stem.size() + 1);
        if (rest.find_first_not_of("0123456789") != std::string::npos) continue;
        if (stem.size() > best) {
          best = stem.size();
          it = g;
        }
      }
    }
    if (it != games.end()) it->second.qwds.push_back(path);
  }
  std::vector<KeysGame> out;
  for (auto& [name, g] : games)
    if (!g.qwds.empty()) {
      std::sort(g.qwds.begin(), g.qwds.end());
      out.push_back(std::move(g));
    }
  return out;
}

int run_bots_keys(gc::Ctx& ctx, const TrainMap& map, const std::string& trainer) {
  if (ctx.words.empty())
    return gc::refuse(ctx, 2, "bots keys takes folders of games recorded both ways",
                      "secli bots keys demos/paired --out=keys.genet");
  std::vector<std::string> files;
  for (const std::string& w : ctx.words) {
    std::error_code ec;
    if (fs::is_directory(w, ec)) {
      for (auto it = fs::recursive_directory_iterator(w, ec);
           !ec && it != fs::recursive_directory_iterator(); it.increment(ec))
        if (it->is_regular_file(ec)) files.push_back(it->path().string());
    } else if (fs::is_regular_file(w, ec)) {
      files.push_back(w);
    } else {
      return gc::refuse(ctx, 1, "there is no file or folder " + w,
                        "name a folder of .mvd recordings and the .qwd recordings of their games");
    }
  }
  std::sort(files.begin(), files.end());
  const std::vector<KeysGame> games = keys_games(files);
  if (games.empty())
    return gc::refuse(ctx, 1,
                      "no game has both a multiview recording and a client recording of it "
                      "(<name>.mvd beside <name>.qwd or <name>-<n>.qwd)",
                      "name the folder holding both, or rename a pair to share its name");
  const fs::path rows = ctx.flag("rows", "keys-rows");
  std::error_code ec;
  fs::create_directories(rows, ec);
  if (ec)
    return gc::refuse(ctx, 1, "the rows folder " + rows.string() + " cannot be made",
                      "pass --rows=<a folder you may write>");
  const int every = std::max(1, std::atoi(ctx.flag("every", "2").c_str()));
  const long long most = ctx.has("most") ? std::atoll(ctx.flag("most").c_str()) : -1;
  const sh::MoveSettings settings;

  int64_t read = 0, cached = 0, povs = 0, stretches = 0;
  std::vector<std::string> skipped;
  std::string skipped_text;
  const auto skip = [&](const std::string& file, const std::string& why) {
    skipped.push_back(json_obj({{"file", json_str(file)}, {"why", json_str(why)}}));
    if (skipped.size() <= 20) skipped_text += "  skipped " + file + ": " + why + "\n";
    std::fprintf(stderr, "  %s: skipped, %s\n", fs::path(file).filename().string().c_str(),
                 why.c_str());
  };
  size_t reached = 0;
  for (const KeysGame& g : games) {
    if (most >= 0 && read >= most) break;
    reached++;
    const fs::path out_file = rows / (g.name + ".gerows");
    if (!ctx.has("fresh") && fs::is_regular_file(out_file, ec)) {
      cached++;
      continue;
    }
    read++;
    const auto began = std::chrono::steady_clock::now();
    std::vector<uint8_t> bytes;
    std::string error;
    cl::Demo m;
    std::vector<cl::MvTrack> tracks;
    if (!read_bytes(g.mvd, bytes) || !cl::open_demo(std::move(bytes), m, error) ||
        !cl::mvd_tracks(m, tracks, error)) {
      skip(g.mvd, error.empty() ? "cannot be read" : error);
      continue;
    }
    cl::RowSet set;
    int paired = 0;
    for (const std::string& q : g.qwds) {
      cl::Demo d;
      cl::QwdTruth truth;
      cl::KeysPairing pairing;
      if (!read_bytes(q, bytes) || !cl::open_demo(std::move(bytes), d, error) ||
          !cl::qwd_truth(d, truth, error)) {
        skip(q, error.empty() ? "cannot be read" : error);
        continue;
      }
      if (!cl::pair_truth(tracks, truth, pairing)) {
        skip(q, "its player " + truth.name + " is not found in " +
                    fs::path(g.mvd).filename().string() + " (another game or level)");
        continue;
      }
      const sh::MoveWorld* world = map(truth.map, error);
      if (world == nullptr) {
        skip(q, "its map " + truth.map + ": " + error);
        continue;
      }
      const int64_t before = static_cast<int64_t>(set.picks.size()) / cl::kKeysHeads;
      cl::keys_rows(*world, settings, tracks[static_cast<size_t>(pairing.slot)], pairing, every,
                    set);
      stretches += static_cast<int64_t>(set.picks.size()) / cl::kKeysHeads - before;
      paired++;
      povs++;
    }
    // Written even when empty, so the game is not read again.
    std::vector<uint8_t> file = cl::keys_rows_header();
    cl::append_keys_rows(set, file);
    std::ofstream o(out_file, std::ios::binary | std::ios::trunc);
    o.write(reinterpret_cast<const char*>(file.data()), static_cast<std::streamsize>(file.size()));
    if (!o) return gc::refuse(ctx, 1, "cannot write " + out_file.string(), "free disk space");
    std::fprintf(
        stderr, "  [%zu/%zu] %s: %d of %zu players paired, %lld stretches (%s s)\n", reached,
        games.size(), g.name.c_str(), paired, g.qwds.size(),
        static_cast<long long>(set.picks.size() / cl::kKeysHeads),
        to_fixed(std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count(), 1)
            .c_str());
  }

  const fs::path out = ctx.flag("out", "keys.genet");
  const fs::path report = rows / "report.json";
  const bool train = !ctx.has("no-train");
  std::string report_json = "null";
  if (train) {
    if (trainer.empty())
      return gc::refuse(ctx, 1,
                        "the keys trainer (kits/shooterbots/train/keys_train.py) is not found "
                        "beside this program or the working folder; the rows are kept in " +
                            rows.string(),
                        "pass --trainer=<its path>, or run from the source tree");
    std::string command = quoted(ctx.flag("python", "python3")) + " " + quoted(trainer) + " " +
                          quoted(rows.string()) + " --out " + quoted(out.string()) + " --report " +
                          quoted(report.string());
    for (const char* f : {"held", "epochs", "width", "depth", "device", "batch", "lr"})
      if (ctx.has(f)) command += std::string(" --") + f + " " + quoted(ctx.flag(f));
    if (ctx.has("all")) command += " --all";
    std::fflush(stdout);
    std::fflush(stderr);
    if (std::system(command.c_str()) != 0 || !fs::is_regular_file(out, ec))
      return gc::refuse(ctx, 1, "the keys trainer failed (" + command + "); the rows are kept",
                        "read the trainer's lines above, fix it and run the same command again");
    std::ifstream in(report);
    std::stringstream text;
    text << in.rdbuf();
    if (!text.str().empty()) report_json = text.str();
  }
  std::string text = std::to_string(games.size()) +
                     " games recorded both ways: " + std::to_string(read) + " read now (" +
                     std::to_string(povs) + " players paired, " + std::to_string(stretches) +
                     " stretches), " + std::to_string(cached) + " read before\n" + skipped_text;
  if (skipped.size() > 20) text += "  (" + std::to_string(skipped.size() - 20) + " more skipped)\n";
  return gc::answer(
      ctx,
      json_obj({{"games", json_num(static_cast<long long>(games.size()))},
                {"read", json_num(read)},
                {"read_before", json_num(cached)},
                {"players_paired", json_num(povs)},
                {"stretches", json_num(stretches)},
                {"rows", json_str(rows.string())},
                {"trained", ge::core::json_bool(train)},
                {"model", json_str(train ? out.string() : std::string())},
                {"held_out", report_json},
                {"skipped", json_arr(skipped)}}),
      text,
      train ? "the keys model is " + out.string() + " (held-out numbers in " + report.string() + ")"
            : "keys rows written to " + rows.string() + "; not trained (--no-train)",
      train ? "secli bots train <folder of .mvd> --keys=" + out.string()
            : "secli bots keys " + ctx.words[0] + " --rows=" + rows.string());
}

}  // namespace shooters_edge::cli
