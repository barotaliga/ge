// A remixed recording's video (remix_video.hpp).
//
// ge:summary Defines the remix a demo's meta tells and the files its video opens for it
// ge:keywords remix demovideo serverinfo meta
// ge:skill shooter replay
// ge:test tests/shooters_edge_remix_video_test.cpp
#include "shooters_edge/client/remix/remix_video.hpp"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include "core/output.hpp"
#include "replay/series.hpp"
#include "shooters_edge/client/remix/remix_borrowed.hpp"

namespace shooters_edge::client {

namespace {

namespace out = ge::core::output;
namespace rp = ge::replay;

// The meta's server info as `key`, `value` pairs (each a "serverinfo" line "key\tvalue").
void add_info(const rp::Meta& meta, std::vector<std::pair<std::string, std::string>>& info) {
  for (const auto& [k, v] : meta) {
    const size_t tab = v.find('\t');
    if (k == "serverinfo" && tab != std::string::npos)
      info.emplace_back(v.substr(0, tab), v.substr(tab + 1));
  }
}

}  // namespace

RemixSettings demo_remix(std::span<const uint8_t> bytes) {
  std::vector<std::pair<std::string, std::string>> info;
  if (rp::is_series(bytes)) {
    rp::SeriesView view;
    std::string error;
    if (rp::read_series(bytes, view, error)) {
      add_info(view.meta, info);
      if (!view.entries.empty()) add_info(view.entries.front().meta, info);
    }
  } else {
    add_info(rp::ged_meta(bytes), info);
  }
  return remix_told(info);
}

const SearchPath& open_demo_remix(RemixFiles& r, const SearchPath& files, const Args& args,
                                  const BaseGame& base, std::string& figure) {
  std::filesystem::path path = args.demovideo;
  std::error_code ec;
  if (!std::filesystem::is_regular_file(path, ec))
    path = std::filesystem::path(files.folder) / path;
  std::ifstream in(path, std::ios::binary);
  const std::vector<uint8_t> bytes{std::istreambuf_iterator<char>(in),
                                   std::istreambuf_iterator<char>()};
  const RemixSettings told = demo_remix(bytes);
  if (!told.enabled) return files;
  const std::string said = open_remix_for(r, told, base, args.profile, args.basedir, args.game);
  if (!said.empty()) out::status("shooters_edge: -demovideo: " + said);
  const RemixSettings there = remix_there(told, r.state, args.profile);
  if (const profiles::RemixFigure* f = worn_figure(there, r.state, args.profile); f != nullptr)
    figure = std::string(f->folder);  // the window's `picture.all_figures` for the same remix
  return r.state.on ? r.files : files;
}

}  // namespace shooters_edge::client
