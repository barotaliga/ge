// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later): where the game keeps a figure's
// pictures, and how its model setting is spelt.
// Changed for gameengine2: read through this engine's content files; every routine is ours.
//
// Quake III Arena's player figures (q3_figures.hpp): one pass over the files' names gathers each
// figure's head pictures into a sorted set, then the sets are written out with `default` moved
// to the front.
//
// ge:summary Quake III Arena's player figures and skins gathered from the packs' head pictures
// ge:keywords q3-menu player-setup figures skins models-players icon q3_player_figures
// ge:skill ui classic
// ge:test tests/shooters_edge_q3_menu_test.cpp
#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <string_view>

#include "shooters_edge/games/q3/menu/q3_figure_turn.hpp"
#include "shooters_edge/games/q3/menu/q3_figures.hpp"
#include "shooters_edge/menu/controls_page.hpp"

namespace shooters_edge::menu {

namespace {

constexpr std::string_view kRoot = "models/players/", kPicture = "icon_", kFirstSkin = "default";
constexpr size_t kMost = 1024;  // figures listed at most

// The skin a head picture's file name stands for ("": not a head picture).
std::string_view skin_of(std::string_view file) {
  if (!file.starts_with(kPicture)) return {};
  const size_t dot = file.rfind('.');
  if (dot == std::string_view::npos || dot <= kPicture.size()) return {};
  const std::string_view kind = file.substr(dot);
  if (kind != ".tga" && kind != ".jpg") return {};
  return file.substr(kPicture.size(), dot - kPicture.size());
}

// The head picture a figure in a skin is listed by, without its extension.
std::string head_picture(std::string_view model, std::string_view skin) {
  std::string path(kRoot);
  return path.append(model).append("/").append(kPicture).append(skin);
}

// PLAYER MODEL and the controls' pages stand the worn figure beside their rows too.
bool stands_on(std::string_view page) { return page == "playermodel" || is_controls_page(page); }

}  // namespace

std::vector<Figure> q3_player_figures(const ge::vfs::SearchPath& files) {
  std::map<std::string, std::set<std::string>, std::less<>> found;
  for (const ge::vfs::Listed& f : ge::vfs::list(files)) {
    std::string_view rest = f.name;
    if (!rest.starts_with(kRoot)) continue;
    rest.remove_prefix(kRoot.size());
    const size_t slash = rest.find('/');
    if (slash == std::string_view::npos || slash == 0) continue;
    const std::string_view skin = skin_of(rest.substr(slash + 1));
    if (!skin.empty()) found[std::string(rest.substr(0, slash))].emplace(skin);
  }
  std::vector<Figure> out;
  for (auto& [model, skins] : found) {
    if (out.size() == kMost) break;
    Figure fig{model, {}};
    if (skins.erase(std::string(kFirstSkin)) != 0) fig.skins.emplace_back(kFirstSkin);
    fig.skins.insert(fig.skins.end(), skins.begin(), skins.end());
    out.push_back(std::move(fig));
  }
  return out;
}

std::string q3_head_picture(const ge::vfs::SearchPath& files, std::string_view look) {
  if (look.empty()) return {};
  auto [model, skin] = split_look(look, q3_figure_book());
  for (std::string* part : {&model, &skin})
    for (char& c : *part) c = c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
  const auto held = [&files](const std::string& stem) {
    return ge::vfs::find(files, stem + ".tga") != nullptr ||
           ge::vfs::find(files, stem + ".jpg") != nullptr;
  };
  std::string head = head_picture(model, skin);
  if (!held(head) && skin != kFirstSkin) head = head_picture(model, kFirstSkin);
  return head;
}

// A pick is the head and the team's figure too: one look on every server.
constexpr std::string_view kAlsoWritten[] = {"headmodel", "team_model", "team_headmodel"};

const FigureBook& q3_figure_book() {
  static const FigureBook book{.read = q3_player_figures,
                               .setting = "model",
                               .model = "sarge",
                               .skin = kFirstSkin,
                               .bare_model = true,
                               .picture = head_picture,
                               .also = kAlsoWritten,
                               .mesh = q3_built_figure,
                               .stands = stands_on};
  return book;
}

}  // namespace shooters_edge::menu
