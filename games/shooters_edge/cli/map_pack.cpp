// `secli map pack`'s body: the plans, the packs written, the loose files removed, the answer.
//
// ge:summary secli map pack: plans printed as a table, packs written, loose files removed
// ge:keywords secli map-pack map-pak repack remove-loose dry-run run_map_pack
// ge:skill agent-interface classic vfs
// ge:test tests/shooters_edge_cli_map_pack_test.cpp
#include "shooters_edge/cli/map_pack.hpp"

#include <filesystem>
#include <set>
#include <system_error>
#include <vector>

#include "core/json_write.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/map_pack_build.hpp"
#include "vfs/map_pack.hpp"

namespace shooters_edge::cli {
namespace {

namespace cc = ge::classic::content;
namespace fs = std::filesystem;
namespace gc = ge::gamecli;
using ge::core::json_arr;
using ge::core::json_bool;
using ge::core::json_num;
using ge::core::json_obj;
using ge::core::json_str;

std::string kib(uint64_t bytes) { return std::to_string((bytes + 512) / 1024) + " KiB"; }

const char* state_word(cc::NeedState s) {
  return s == cc::NeedState::packed      ? "packed"
         : s == cc::NeedState::installed ? "installed"
                                         : "missing";
}

}  // namespace

int run_map_pack(gc::Ctx& ctx, const std::string& basedir, const std::string& game,
                 const cc::Profile& content) {
  const bool all = ctx.has("all"), dry = ctx.has("dry-run"), remove = ctx.has("remove-loose");
  if (all ? !ctx.words.empty() : ctx.words.size() != 1)
    return gc::refuse(ctx, 2, "map pack takes one map's name, or --all for every loose map",
                      "secli map pack <name> --dry-run");
  cc::SearchPath files;
  std::string error;
  if (!cc::open_game_dir(basedir, game, files, error, content))
    return gc::refuse(ctx, 1, error, "secli where (shows the folders read)");
  std::vector<std::string> maps;
  if (all) {
    maps = cc::loose_maps(files, content);
  } else {
    std::string name = ctx.words[0];
    if (const std::string_view n = cc::asset_name(content.maps, name); !n.empty()) name = n;
    maps.push_back(std::move(name));
  }
  std::vector<std::string> rows, taken;
  std::string text;
  uint64_t loose_bytes = 0, pack_bytes = 0;
  size_t written = 0, failed = 0, missing = 0;
  for (const std::string& map : maps) {
    cc::MapPackPlan plan;
    if (!cc::plan_map_pack(files, content, map, plan, error)) {
      if (!all) return gc::refuse(ctx, 1, error, "secli map pack --all --dry-run");
      ++failed;
      rows.push_back(json_obj({{"map", json_str(map)}, {"error", json_str(error)}}));
      text.append(map).append(": ").append(error).append("\n");
      continue;
    }
    ge::vfs::MapPackWritten w;
    if (!dry && !ge::vfs::write_map_pack(plan.folder, plan.files, plan.map_file, &w, &error)) {
      if (!all) return gc::refuse(ctx, 1, error, "check the game folder is writable");
      ++failed;
      rows.push_back(json_obj({{"map", json_str(map)}, {"error", json_str(error)}}));
      text.append(map).append(": ").append(error).append("\n");
      continue;
    }
    ++written;
    missing += plan.missing;
    loose_bytes += plan.bytes;
    pack_bytes += w.bytes;
    std::vector<std::string> lines;
    std::string missing_text;
    for (const cc::MapPackLine& l : plan.lines) {
      lines.push_back(json_obj({{"path", json_str(l.path)},
                                {"kind", json_str(l.kind)},
                                {"from", json_str(l.from)},
                                {"state", json_str(state_word(l.state))},
                                {"optional", json_bool(l.optional)},
                                {"bytes", json_num(static_cast<long long>(l.size))}}));
      if (!all)
        text += std::string("  ") + state_word(l.state) + "  " + l.path +
                (l.from.empty() ? "" : "  (" + l.from + ")") + "\n";
      if (l.state == cc::NeedState::missing && !l.optional) missing_text += " " + l.path;
    }
    rows.push_back(json_obj({{"map", json_str(map)},
                             {"pack", json_str(w.on_disk)},
                             {"packed", json_num(plan.packed)},
                             {"installed", json_num(plan.installed)},
                             {"missing", json_num(plan.missing)},
                             {"files_bytes", json_num(static_cast<long long>(plan.bytes))},
                             {"pack_bytes", json_num(static_cast<long long>(w.bytes))},
                             {"files", json_arr(lines)}}));
    text += map + ": " + std::to_string(plan.packed) + " packed (" + kib(plan.bytes) + "), " +
            std::to_string(plan.installed) + " installed, " + std::to_string(plan.missing) +
            " missing" + (dry ? "" : "  " + w.on_disk) + "\n";
    if (!missing_text.empty() && all) text += "  missing:" + missing_text + "\n";
    const size_t take = all ? plan.loose.size() : plan.own_loose;
    taken.insert(taken.end(), plan.loose.begin(), plan.loose.begin() + ptrdiff_t(take));
  }
  // The loose files the packs took, once every pack is written.
  size_t removed = 0;
  if (remove && !dry && failed == 0) {
    const std::set<std::string> once(taken.begin(), taken.end());
    for (const std::string& file : once) {
      std::error_code ec;
      if (fs::remove(file, ec)) ++removed;
    }
  } else if (remove && failed != 0) {
    text += "No loose file was removed: " + std::to_string(failed) + " maps did not pack.\n";
  }
  const std::string summary =
      std::to_string(written) + (dry ? " maps planned" : " map packs written") +
      (failed != 0 ? ", " + std::to_string(failed) + " failed" : "") +
      (missing != 0 ? ", " + std::to_string(missing) + " files missing" : "") +
      (removed != 0 ? ", " + std::to_string(removed) + " loose files removed" : "");
  return gc::answer(
      ctx,
      json_obj({{"maps", json_arr(rows)},
                {"written", json_num(static_cast<long long>(dry ? 0 : written))},
                {"failed", json_num(static_cast<long long>(failed))},
                {"missing", json_num(static_cast<long long>(missing))},
                {"removed", json_num(static_cast<long long>(removed))},
                {"files_bytes", json_num(static_cast<long long>(loose_bytes))},
                {"pack_bytes", json_num(static_cast<long long>(pack_bytes))}}),
      text, summary,
      dry ? "run it again without --dry-run to write the packs" : "start a map with: map <name>");
}

gc::CommandFlags map_pack_flags() {
  return {"map pack",
          {{"all", "", "every map the game folders hold as a loose file"},
           {"dry-run", "", "the plan alone: nothing is written"},
           {"remove-loose", "",
            "afterwards delete the loose files the packs took (with a name: the map's own)"}}};
}

}  // namespace shooters_edge::cli
