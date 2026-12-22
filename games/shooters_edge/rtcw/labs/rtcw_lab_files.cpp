// Return to Castle Wolfenstein's labs' files (rtcw_lab_files.hpp).
//
// ge:summary Return to Castle Wolfenstein labs' files: the packs of one release mounted
// ge:keywords rtcw lab packs mount single-player multiplayer
// ge:skill labs shooter
#include "shooters_edge/rtcw/labs/rtcw_lab_files.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <vector>

#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/rtcw/server/rtcw_match_script.hpp"

namespace shooters_edge::labs {

namespace content = ge::classic::content;

namespace {

template <class Bytes>
Bytes whole(const content::SearchPath& files, const std::string& path) {
  std::vector<uint8_t> store;
  const auto bytes = content::find_file(files, path, store);
  return {bytes.begin(), bytes.end()};
}

bool read_text(void* ctx, const std::string& path, std::string& text) {
  text = whole<std::string>(*static_cast<const content::SearchPath*>(ctx), path);
  return !text.empty();
}

}  // namespace

void rtcw_lab_campaign(const content::SearchPath& files, const std::string& name,
                       server::RtcwRulesSettings& rules) {
  const std::string map = "maps/" + name;
  rules.map_name = name;
  rules.entity_script = whole<std::string>(files, map + ".script");
  rules.cast_script = whole<std::string>(files, map + ".ai");
  rules.bot_small = whole<std::vector<uint8_t>>(files, map + "_b0.aas");
  rules.bot_large = whole<std::vector<uint8_t>>(files, map + "_b1.aas");
  rules.route_small = whole<std::vector<uint8_t>>(files, map + "_b0.rcd");
  rules.route_large = whole<std::vector<uint8_t>>(files, map + "_b1.rcd");
  rules.anims = {const_cast<content::SearchPath*>(&files), read_text};
}

void rtcw_lab_match(const content::SearchPath& files, const std::string& name, int32_t game_type,
                    server::RtcwRulesSettings& rules) {
  rules.map_name = name;
  rules.game_type = game_type;
  rules.entity_script = whole<std::string>(files, server::rtcw_match_script_file(name, game_type));
  rules.anims = {const_cast<content::SearchPath*>(&files), read_text};
}

std::string rtcw_lab_camera(const content::SearchPath& files, std::string_view name) {
  return whole<std::string>(files, ge::classic::rtcw_camera_file(name));
}

bool rtcw_lab_watch(const content::SearchPath& files, server::RtcwGameRules& rules,
                    ge::classic::RtcwSceneWatch& watch, RtcwLabWatched& seen) {
  const int32_t now = rules.game.level_time;
  constexpr std::string_view kStarts = "startCam ";
  for (const server::RtcwClientText& sent : rules.out) {
    if (sent.text == "stopCam") {
      seen.called_back += watch.on ? 1 : 0;
      ge::classic::rtcw_scene_stops(watch, now);
    }
    if (!sent.text.starts_with(kStarts)) continue;
    const size_t end = sent.text.rfind(' ');
    const std::string name = sent.text.substr(kStarts.size(), end - kStarts.size());
    if (ge::classic::rtcw_scene_starts(watch, rtcw_lab_camera(files, name),
                                       sent.text.ends_with('1'), now, seen.error))
      ++seen.started;
  }
  rules.out.clear();
  const bool plays = ge::classic::rtcw_scene_frame(watch, now, seen.view);
  for (const std::string& line : watch.words) {
    std::vector<std::string_view> words;
    for (size_t at = 0; at < line.size();) {
      const size_t end = std::min(line.find(' ', at), line.size());
      words.push_back(std::string_view(line).substr(at, end - at));
      at = end + 1;
    }
    server::rtcw_rules_typed(rules, 0, words);
  }
  watch.words.clear();
  return plays;
}

std::vector<std::string> rtcw_lab_names(const std::string& list) {
  std::vector<std::string> names;
  for (size_t at = 0; at <= list.size();) {
    const size_t end = std::min(list.find(',', at), list.size());
    if (end > at) names.push_back(list.substr(at, end - at));
    at = end + 1;
  }
  return names;
}

bool rtcw_lab_files(const std::string& root, bool multiplayer, content::SearchPath& out,
                    std::string& error) {
  namespace fs = std::filesystem;
  if (!multiplayer) {
    const content::Profile* row = content::find_profile("rtcw");
    if (row == nullptr) {
      error = "this build has no rtcw content row";
      return false;
    }
    return content::open_game_dir(root, "", out, error, *row);
  }
  const fs::path base =
      fs::exists(fs::path(root) / "main") ? fs::path(root) / "main" : fs::path(root);
  std::vector<fs::path> packs;
  std::error_code ec;
  for (const fs::directory_entry& e : fs::directory_iterator(base, ec)) {
    const std::string name = e.path().filename().string();
    if (name == "pak0.pk3" || (name.rfind("mp_pak", 0) == 0 && e.path().extension() == ".pk3"))
      packs.push_back(e.path());
  }
  if (packs.empty()) {
    error = "no pak0.pk3 or mp_pak*.pk3 in " + base.string();
    return false;
  }
  std::sort(packs.begin(), packs.end());
  for (const fs::path& pack : packs) {
    std::ifstream in(pack, std::ios::binary);
    std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), {});
    if (!content::add_archive(out, pack.filename().string(), std::move(bytes), error)) return false;
  }
  return true;
}

}  // namespace shooters_edge::labs
