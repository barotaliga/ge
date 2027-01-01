// Classic enhance's commands in a game's player CLI (commands.hpp).
//
// ge:summary Classic enhance's content command: the install's packs, their release, the cache
// ge:keywords enhance gamecli content open_source pack-sha256 later-packs cache stages
// ge:skill enhance agent-interface
// ge:test tests/gamecli_cli_test.cpp
#include "shooters_edge/enhance/cli/commands.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>

#include "core/json_write.hpp"
#include "shooters_edge/classic/enhance/cache.hpp"
#include "shooters_edge/enhance/progress.hpp"
#include "shooters_edge/enhance/share.hpp"
#include "shooters_edge/enhance/source.hpp"

namespace ge::enhance::cli {

namespace {

using core::json_arr;
using core::json_bool;
using core::json_obj;
using core::json_str;

int cmd_content(gamecli::Ctx& ctx) {
  if (!gamecli::need_places(ctx)) return 1;
  const std::string folder = ctx.words.empty() ? ctx.places.install : ctx.words[0];
  Source src;
  std::string error;
  if (!open_source(folder, &src, &error))
    return gamecli::refuse(ctx, 1, "no classic packs open in " + folder + ": " + error,
                           "point the game at its install (LOAD GAME in the menu, or --basedir)");
  const std::string release = src.set != nullptr     ? src.set->what
                              : src.known != nullptr ? src.known->what
                                                     : "";
  std::vector<std::string> later;
  std::string later_text;
  for (const LaterPack& p : src.later) {
    later.push_back(json_obj({{"name", json_str(p.name)},
                              {"sha256", json_str(p.sha256)},
                              {"release", json_str(p.known ? p.known->what : "")}}));
    later_text += "  " + p.name + "  " + (p.known ? p.known->what : "the player's own copy") + "\n";
  }
  const std::filesystem::path root = classic::cache_root_for(src.path);
  const std::filesystem::path dir = root.empty() ? root : classic::pack_dir(root, src.set_sha256);
  std::vector<std::string> stages;
  std::string stage_text;
  for (const classic::StageRecord& r : classic::read_records(dir)) {
    stages.push_back(json_str(r.stage));
    stage_text += (stage_text.empty() ? "" : ", ") + r.stage;
  }
  const bool full = src.set != nullptr || !src.later.empty();
  return gamecli::answer(
      ctx,
      json_obj({{"game", json_str(src.profile->what)},
                {"profile", json_str(src.profile->id)},
                {"route", json_str(route_name(src.route))},
                {"path", json_str(src.path)},
                {"pack_sha256", json_str(src.pack_sha256)},
                {"release", json_str(release)},
                {"verified", json_bool(!release.empty())},
                {"full_game", json_bool(full)},
                {"later_packs", json_arr(later)},
                {"note", json_str(src.set_note)},
                {"cache", json_str(dir.string())},
                {"stages", json_arr(stages)}}),
      std::string(src.profile->what) + " from " + src.path + "\n  " +
          (release.empty() ? "the player's own copy (unverified)" : release) + "\n" + later_text +
          "  cache " + dir.string() + ": " +
          (stage_text.empty() ? "nothing enhanced yet" : stage_text),
      full ? "the full game" : "the first pack alone",
      stage_text.empty() ? "the game enhances the packs the first time it opens them" : "");
}

// How far the pipeline is, on stderr: a line a stage, and one now and then while it lasts.
class Told {
 public:
  void on(const Progress& p) {
    using Clock = std::chrono::steady_clock;
    const std::string words = busy_words(p.stage);
    switch (p.kind) {
      case Progress::Kind::started:
        total_ = p.total;
        if (p.stage != Stage::pack) std::fprintf(stderr, "%s\n", words.c_str());
        last_ = Clock::now();
        break;
      case Progress::Kind::item:
        if (total_ == 0 || Clock::now() - last_ < std::chrono::seconds(5)) break;
        last_ = Clock::now();
        std::fprintf(stderr, "  %u of %u\n", p.done, total_);
        break;
      case Progress::Kind::skipped:
        if (p.stage != Stage::pack) std::fprintf(stderr, "%s: done before\n", words.c_str());
        break;
      default:
        break;
    }
  }

 private:
  uint32_t total_ = 0;
  std::chrono::steady_clock::time_point last_;
};

int cmd_upscale(gamecli::Ctx& ctx) {
  constexpr const char* kUsage =
      "upscale quake --out=quake-upscaled.pak (or .pk3, or a folder's name)";
  std::string folder;
  if (!ctx.words.empty()) {
    for (const gamecli::GameWord& g : ctx.spec.game_words)
      if (ctx.words[0] == g.word) ctx.flags[g.flag] = g.value;
    const auto& all = ctx.spec.game_words;
    if (std::none_of(all.begin(), all.end(),
                     [&](const gamecli::GameWord& g) { return ctx.words[0] == g.word; }))
      folder = ctx.words[0];
  }
  if (ctx.flag("out").empty())
    return gamecli::refuse(ctx, 2, "say where the upscaled files go, with --out", kUsage);
  if (folder.empty() && !gamecli::need_places(ctx)) return 1;
  if (folder.empty()) folder = ctx.places.install;
  Source src;
  std::string error;
  if (!open_source(folder, &src, &error))
    return gamecli::refuse(ctx, 1, "no classic packs open in " + folder + ": " + error,
                           "name the game's own folder: upscale <folder> --out=<file>");
  ShareOptions o;
  o.out = ctx.flag("out");
  o.map = ctx.flag("map");
  o.replace = ctx.has("replace");
  o.sounds = !ctx.has("no-sounds");
  Told told;
  o.run.progress = [&told](const Progress& p) { told.on(p); };
  ShareReport report;
  if (!share_upscaled(src, ctx.flag("cache"), o, &report, &error))
    return gamecli::refuse(ctx, 1, error,
                           "run it again when that is put right: what is upscaled is kept");
  const std::string size = std::to_string((report.bytes + 500000) / 1000000) + " MB";
  const std::string next = share_words(*src.profile, o.out);
  return gamecli::answer(ctx,
                         json_obj({{"game", json_str(src.profile->what)},
                                   {"out", json_str(o.out.string())},
                                   {"files", std::to_string(report.files)},
                                   {"bytes", std::to_string(report.bytes)}}),
                         std::string(src.profile->what) + " upscaled into " + o.out.string() +
                             ": " + std::to_string(report.files) + " files, " + size,
                         size, next);
}

}  // namespace

std::vector<gamecli::CommandFlags> command_flags() {
  return {{"upscale",
           {{"out", "<folder|file>",
             "where the upscaled files go: a folder, or a file ending in .pak, .pk3, .pk4, .pkz or "
             ".zip"},
            {"map", "<name>", "only this map's textures (dm3)"},
            {"replace", "", "write over what is there"},
            {"no-sounds", "", "leave the sounds out (some leagues do not allow changed ones)"},
            {"cache", "<dir>", "where what is upscaled is kept (default: the game's own place)"}}}};
}

std::vector<gamecli::Command> commands() {
  return {
      {"content", "[<folder>]",
       "the classic packs the game plays: which game and release, the full game or not, and "
       "what the enhanced cache holds",
       "content --json", "enhance", cmd_content},
      {"upscale", "[<game>|<folder>]",
       "everything of a game, or one map's textures (--map=dm3), upscaled into one folder, .pak or "
       ".pk3, for ezQuake or a friend; it can be stopped and run again",
       "upscale quake --out=quake-upscaled.pak", "enhance", cmd_upscale}};
}

}  // namespace ge::enhance::cli
