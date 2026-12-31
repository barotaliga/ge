// `secli bots refine` (bots_refine.hpp): recordings, folders and web addresses through the
// server's where-head refinement, one recording at a time, in the order given.
//
// ge:summary secli bots refine's command: each recording refined into a nets folder's where head
// ge:keywords secli bots-refine where-head nets-folder refine_where urls m82o
// ge:skill agent-interface shooterbots
// ge:test tests/shooters_edge_net_refine_test.cpp

#include "shooters_edge/cli/bots_refine.hpp"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <utility>

#include "core/json_write.hpp"
#include "core/num_text.hpp"
#include "shooters_edge/cli/archive_source.hpp"
#include "shooters_edge/cli/spec.hpp"
#include "shooters_edge/client/demos/net_refine.hpp"

namespace shooters_edge::cli {

namespace {

namespace fs = std::filesystem;
namespace gc = ge::gamecli;
namespace cl = shooters_edge::client;
using ge::core::json_arr;
using ge::core::json_bool;
using ge::core::json_num;
using ge::core::json_obj;
using ge::core::json_str;
using ge::core::num::to_fixed;

constexpr size_t kRefineMost = size_t{1} << 30;  // the most bytes one web address is read for

bool is_web(const std::string& word) {
  return word.rfind("https://", 0) == 0 || word.rfind("http://", 0) == 0;
}

// Every file a word names, in name order: the file itself, or a folder's files at any depth.
// False with the word that names nothing.
bool files_of(const std::string& word, std::vector<fs::path>& out) {
  std::error_code ec;
  if (fs::is_regular_file(word, ec)) {
    out.emplace_back(word);
    return true;
  }
  if (!fs::is_directory(word, ec)) return false;
  std::vector<fs::path> found;
  for (auto it = fs::recursive_directory_iterator(word, ec);
       !ec && it != fs::recursive_directory_iterator(); it.increment(ec))
    if (it->is_regular_file(ec)) found.push_back(it->path());
  std::sort(found.begin(), found.end());
  out.insert(out.end(), found.begin(), found.end());
  return true;
}

std::string pct(double v) {
  char b[16];
  std::snprintf(b, sizeof b, "%.1f%%", 100 * v);
  return b;
}

int cmd_refine(gc::Ctx& ctx) {
  if (ctx.words.empty())
    return gc::refuse(ctx, 2, "bots refine takes recordings, folders of them or their addresses",
                      "secli bots refine demos/duels --nets=nets");
  ge::classic::content::SearchPath files;
  std::string error;
  if (!game_files(ctx, "q1", files, error))
    return gc::refuse(ctx, 1, "the game's files do not open: " + error,
                      "pass --fs_basedir_q1=<the Quake folder>");
  const fs::path dir = ctx.flag("nets", cl::kNetsFolder);
  const ArchiveNet net = archive_net(ctx.flag("proxy"));
  const int most = std::max(0, std::atoi(ctx.flag("most", "0").c_str()));

  std::string text;
  std::vector<std::string> results, skipped;
  int read = 0, kept = 0;
  const auto one = [&](const std::string& name, std::vector<uint8_t> bytes) {
    std::vector<ArchiveRecording> found;
    std::string why;
    if (!recordings_in(name, std::move(bytes), found, why)) {
      skipped.push_back(json_str(name + ": " + why));
      return;
    }
    for (ArchiveRecording& r : found) {
      if (most > 0 && read >= most) return;
      cl::NetRefine got;
      if (!cl::refine_where(std::move(r.bytes), r.name, files, dir, got, why)) {
        skipped.push_back(json_str(why));
        text += "  skipped " + why + "\n";
        continue;
      }
      ++read;
      kept += got.kept ? 1 : 0;
      std::string line = "  " + r.name + ": ";
      if (got.read_before)
        line += "read before";
      else if (got.rows == 0)
        line += "no rows (no key areas, or no one held one)";
      else if (got.recordings < 2)
        line += std::to_string(got.rows) + " rows of " + got.map + ", the store started";
      else
        line += std::to_string(got.rows) + " rows of " + got.map + ", right on them " +
                pct(got.before.right) + " -> " + pct(got.after.right) +
                (got.kept ? ", the head refined" : ", the head kept as it was");
      text += line + "\n";
      results.push_back(json_obj({{"name", json_str(r.name)},
                                  {"map", json_str(got.map)},
                                  {"rows", json_num(got.rows)},
                                  {"trained_rows", json_num(got.trained_rows)},
                                  {"right_before", to_fixed(got.before.right, 4)},
                                  {"right_after", to_fixed(got.after.right, 4)},
                                  {"loss_before", to_fixed(got.before.loss, 4)},
                                  {"loss_after", to_fixed(got.after.loss, 4)},
                                  {"kept", json_bool(got.kept)}}));
    }
  };
  for (const std::string& word : ctx.words) {
    if (most > 0 && read >= most) break;
    if (is_web(word)) {
      std::vector<uint8_t> bytes;
      std::string why;
      if (!archive_fetch(word, net, kRefineMost, bytes, why)) {
        why.insert(0, word + ": ");
        skipped.push_back(json_str(why));
        text += "  skipped " + why + "\n";
        continue;
      }
      one(word, std::move(bytes));
      continue;
    }
    std::vector<fs::path> paths;
    if (!files_of(word, paths))
      return gc::refuse(ctx, 1, "there is no file or folder " + word,
                        "pass recordings, folders of them or https:// addresses");
    for (const fs::path& p : paths) {
      std::ifstream in(p, std::ios::binary);
      std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)),
                                 std::istreambuf_iterator<char>());
      one(p.string(), std::move(bytes));
    }
  }
  const std::string head = (dir / "where.genet").string();
  const std::string summary = std::to_string(read) + " recordings read, the head refined " +
                              std::to_string(kept) + " times (" + head + ")";
  return gc::answer(ctx,
                    json_obj({{"nets", json_str(dir.string())},
                              {"net", json_str(head)},
                              {"read", json_num(read)},
                              {"refined", json_num(kept)},
                              {"recordings", json_arr(results)},
                              {"skipped", json_arr(skipped)}}),
                    text, summary,
                    fs::exists(head) ? "run sebot --where=" + head + " (the bots hold areas by it)"
                                     : "more recordings: the head is written once one does "
                                       "better than the shipped one on the newest");
}

}  // namespace

std::vector<gc::Command> bots_refine_commands() {
  return {{"bots refine", "<recording|folder|url>...",
           "recordings refine the bots' where head the way a server's own matches do with "
           "sv_botnets: each one's rows kept, the head trained on the older ones and kept only "
           "when it does better on the newest",
           "bots refine demos/4on4 --nets=nets", "shooters_edge", cmd_refine}};
}

std::vector<gc::CommandFlags> bots_refine_flags() {
  return {{"bots refine",
           {{"nets", "<dir>",
             "the folder of the head and its store (default: nets; a server's is nets/ in its "
             "game folder)"},
            {"most", "<n>", "read at most this many recordings"},
            {"proxy", "<host:port>", "the web proxy for addresses (default: https_proxy)"}}}};
}

}  // namespace shooters_edge::cli
