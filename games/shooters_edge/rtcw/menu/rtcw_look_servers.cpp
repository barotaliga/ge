// Return to Castle Wolfenstein's menu look, the server list (rtcw_look.hpp): the window of servers
// under where they were looked for and what kind of match is wanted, each filter in view with what
// it lets through, the servers in five columns, the picture of the chosen one's map, and what is
// said of the search along the foot. The ping of a server that does not make up for it is yellow.
//
// ge:summary Return to Castle Wolfenstein's menu look: the server list, its filters and columns
// ge:keywords rtcw menu server-browser join-a-game servers filters columns ping map-picture
// ge:keywords rtcw_look_servers friendly-fire maxlives tourney antilag
// ge:skill ui gen3
// ge:test tests/rtcw_look_servers_test.cpp
#include <algorithm>
#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "net/server_list.hpp"
#include "shooters_edge/menu/servers_page.hpp"
#include "shooters_edge/rtcw/hud/rtcw_language.hpp"
#include "shooters_edge/rtcw/menu/rtcw_look.hpp"
#include "shooters_edge/rtcw/menu/rtcw_look_internal.hpp"

namespace shooters_edge::menu {

namespace {

using namespace detail::rtcw_look;
namespace gn = ge::net;

constexpr MenuColour kButton{0.3f, 0.5f, 0.2f, 0.3f}, kSorted{0.1f, 0.2f, 0.37f, 1};
constexpr MenuColour kBand{0.5f, 0.5f, 0.5f, 0.2f}, kChosen{0.7f, 0.7f, 0, 0.25f};
constexpr MenuColour kYellow{1, 1, 0, 1};

// The words over the window: this page's name and the page beside it.
constexpr float kStripFoot = 103, kJoinTitleLeft = 107;
constexpr ui::Rect kCreatePlace{424, 90, 118, 18};

// The window and its parts, on the 640 by 480 field.
constexpr float kLeft = 20, kTop = 115, kWide = 600;
constexpr ui::Rect kFrame{kLeft, kTop, kWide, 300};
constexpr float kHeadFoot = kTop + 20, kSourceLeft = kLeft + 30, kTypeLeft = kLeft + 300;
constexpr ui::Rect kSourcePlace{kLeft + 20, kTop + 4, 240, 20},
    kTypePlace{kTypeLeft, kTop + 4, 180, 20};
constexpr ui::Rect kPicture{kLeft + 497, kTop + 3, 100, 80};
constexpr float kButtonTop = kTop + 34, kButtonTall = 15, kButtonFoot = 11;
constexpr float kLowButtonTop = kTop + 270;
constexpr ui::Rect kFoot{kLeft, kTop + 299, kWide, 17};
constexpr float kFootSplit = 264;
constexpr ui::Rect kBackPlace{kLeft + 10, kTop + 334, 64, 16},
    kJoinPlace{kLeft + 531, kTop + 334, 64, 16};

// The filters: rows of four between the buttons and the columns.
constexpr float kFilterTop = kTop + 55, kFilterPitch = 14, kFilterTall = 12, kFilterFoot = 10;
constexpr float kFilterLeft = kLeft + 6, kFilterWide = 119, kFilterStep = 122;
constexpr size_t kFiltersAcross = 4;

constexpr float kTitlesTop = kTop + 85, kRowsTop = kTop + 100, kRowTall = 15, kRowFoot = 11;
constexpr int kRowsFit = 11;
constexpr float kCellPad = 5;

struct Column {
  std::string_view title, sort;  // the head, and the sort's word when the list is sorted by it
  float x, wide;
};
constexpr Column kColumns[] = {{"Server Name", "name", kLeft, 255},
                               {"Map Name", "map", kLeft + 254, 115},
                               {"#Players", "players", kLeft + 368, 65},
                               {"Type", "mode", kLeft + 432, 104},
                               {"Ping", "ping", kLeft + 535, 65}};

// The game's own filters as this page words them, in the packs' own words so that their other
// languages have them too: what stands for every server, then for each of
// the filter's choices in turn.
struct FilterWords {
  std::string_view name, all;
  std::string_view choices[2];
};
constexpr FilterWords kFilterWords[] = {{"Friendly Fire:", "Both", {"On", "Off"}},
                                        {"Show Maxlives:", "Yes", {"No", ""}},
                                        {"Show Tourney:", "Yes", {"No", ""}},
                                        {"Show Antilag:", "Both", {"Yes", "No"}}};

std::string_view filter_value(const ServersPage& page, size_t index) {
  const FilterWords& words = kFilterWords[index];
  const std::string now = page.filter_words(static_cast<int>(index));
  const auto& choices = page.filters()[index].choices;
  for (size_t k = 0; k < choices.size() && k < std::size(words.choices); ++k)
    if (!now.empty() && choices[k].words == now) return words.choices[k];
  return words.all;
}

// A server's words without what no letter stands for.
std::string printed(std::string_view said) {
  std::string out;
  for (const char c : said)
    if (static_cast<unsigned char>(c) >= ' ') out += c;
  return out;
}

bool makes_up_for_ping(const gn::ServerInfo& info) {
  return std::ranges::any_of(info.keys, [](const auto& pair) {
    return pair.first == "g_antilag" && !pair.second.empty() && pair.second != "0";
  });
}

struct Laid {
  Page& pen;
  std::vector<ServersButton>& buttons;

  void press(const ui::Rect& box, ServersPress what, int filter = -1) {
    buttons.push_back({.box = box, .press = what, .filter = filter});
  }

  void centred(std::string text, const ui::Rect& box, float foot, const MenuColour& c = kPlain) {
    text = pen.cut(std::move(text), kRowScale, box.w);
    const float x = box.x + (box.w - pen.width(text, kRowScale)) / 2;
    pen.words(std::move(text), x, foot, kRowScale, c);
  }

  void button(std::string_view words, const ui::Rect& box, ServersPress what) {
    pen.fill(box, kButton);
    centred(hud::rtcw_say(words), box, box.y + kButtonFoot);
    press(box, what);
  }

  void filter(size_t place, std::string_view name, std::string_view value, ServersPress what,
              int index = -1) {
    const size_t row = place / kFiltersAcross;
    const ui::Rect box{kFilterLeft + kFilterStep * static_cast<float>(place % kFiltersAcross),
                       kFilterTop + kFilterPitch * static_cast<float>(row),
                       kFilterWide, kFilterTall};
    pen.fill(box, kRowBack);
    centred(hud::rtcw_say(name) + " " + hud::rtcw_say(value), box, box.y + kFilterFoot);
    press(box, what, index);
  }
};

const gn::ServerEntry* chosen(const ServersPage& page) {
  const auto at = static_cast<size_t>(std::max(page.selected(), 0));
  return at < page.rows().size() ? &page.list().entries[static_cast<size_t>(page.rows()[at])]
                                 : nullptr;
}

void head(Laid& to, const ServersPage& page) {
  to.pen.words(hud::rtcw_say("JOIN SERVER"), kJoinTitleLeft, kStripFoot, kWordScale, kPlain,
               kShadowed);
  to.pen.words(hud::rtcw_say("CREATE SERVER"), kCreatePlace.x + 4, kStripFoot, kWordScale, kPale,
               kShadowed);
  to.press(kCreatePlace, ServersPress::create);
  const std::string_view source = !page.asks_masters() ? "Local"
                                  : page.asks_lan()    ? "Local and Internet"
                                                       : "Internet";
  to.pen.words(hud::rtcw_say("Source:") + " " + hud::rtcw_say(source), kSourceLeft, kHeadFoot,
               kWordScale, kPlain, kShadowed);
  to.press(kSourcePlace, ServersPress::refresh);
  to.pen.words(hud::rtcw_say("Type:") + " " +
                   (page.mode().empty() ? hud::rtcw_say("All") : printed(page.mode())),
               kTypeLeft, kHeadFoot, kWordScale, kPlain, kShadowed);
  to.press(kTypePlace, ServersPress::mode);

  to.button("Get New List", {kLeft + 10, kButtonTop, 105, kButtonTall}, ServersPress::refresh);
  to.button("Sort", {kLeft + 126, kButtonTop, 94, kButtonTall}, ServersPress::sort);

  to.filter(0, "View Empty:", page.hides_empty() ? "No" : "Yes", ServersPress::empty);
  to.filter(1, "View Full:", page.hides_full() ? "No" : "Yes", ServersPress::full);
  const std::string most = page.max_ping() > 0 ? std::to_string(page.max_ping()) : "Any";
  to.filter(2, "Max Ping:", most, ServersPress::ping);
  const size_t own = std::min(page.filters().size(), std::size(kFilterWords));
  for (size_t i = 0; i < own; ++i)
    to.filter(3 + i, kFilterWords[i].name, filter_value(page, i), ServersPress::filter,
              static_cast<int>(i));
}

void columns(Laid& to, const ServersPage& page) {
  const std::string sort = page.sort_words();
  for (const Column& c : kColumns) {
    const ui::Rect title{c.x, kTitlesTop, c.wide, kRowTall};
    to.pen.fill(title, sort.starts_with(c.sort) ? kSorted : kButton);
    to.centred(hud::rtcw_say(c.title), title, title.y + kButtonFoot - 1);
    to.pen.frame({c.x, kRowsTop, c.wide, kRowTall * kRowsFit}, kEdge);
  }
  for (int r = 0; r < kRowsFit; r += 2)
    to.pen.fill({kLeft, kRowsTop + kRowTall * static_cast<float>(r), kWide, kRowTall}, kBand);
}

void servers(Laid& to, ServersPage& page, std::vector<ui::Rect>& rows) {
  const int count = static_cast<int>(page.rows().size());
  const int first = page.first_row(kRowsFit);
  for (int r = first; r < count && r < first + kRowsFit; ++r) {
    const gn::ServerEntry& e =
        page.list().entries[static_cast<size_t>(page.rows()[static_cast<size_t>(r)])];
    const ui::Rect box{kLeft, kRowsTop + kRowTall * static_cast<float>(r - first), kWide, kRowTall};
    if (r == page.selected()) to.pen.fill(box, kChosen);
    const std::string cells[] = {
        e.info.name.empty() ? gn::to_string(e.address) : printed(e.info.name), printed(e.info.map),
        std::to_string(e.info.players) + " (" + std::to_string(e.info.max_players) + ")",
        printed(e.info.mode), e.ping_ms < 0 ? "..." : std::to_string(e.ping_ms)};
    for (size_t c = 0; c < std::size(cells); ++c) {
      const bool late = c + 1 == std::size(cells) && e.answered && !makes_up_for_ping(e.info);
      to.pen.words(to.pen.cut(cells[c], kRowScale, kColumns[c].wide - 2 * kCellPad),
                   kColumns[c].x + kCellPad, box.y + kRowFoot, kRowScale,
                   late ? kYellow : (e.answered ? kPlain : kDim));
    }
    rows.push_back(box);
  }
}

void foot(Laid& to, const ServersPage& page) {
  to.button("Specify", {kLeft + 10, kLowButtonTop, 100, kButtonTall}, ServersPress::specify);

  to.pen.fill(kFoot, {0, 0, 0, 0.15f});
  to.pen.frame({kFoot.x, kFoot.y, kFootSplit, kFoot.h}, kEdge);
  to.pen.frame({kFoot.x + kFootSplit, kFoot.y, kFoot.w - kFootSplit, kFoot.h}, kEdge);
  const int answered = gn::server_list_answered(page.list());
  std::string state = answered == 0 && !page.refreshing()
                          ? "No servers found"
                          : std::to_string(answered) + (answered == 1 ? " server" : " servers");
  if (page.hidden() > 0) state += ", " + std::to_string(page.hidden()) + " hidden";
  if (page.refreshing()) state += ", still looking";
  to.pen.words(to.pen.cut(state, kRowScale, kFootSplit - 2 * kCellPad), kFoot.x + kCellPad,
               kFoot.y + 13, kRowScale, kPlain);
  std::string said = printed(page.note());
  if (const gn::ServerEntry* e = chosen(page); said.empty() && e != nullptr) {
    said = gn::to_string(e->address);
    for (const gn::ServerPlayer& p : e->info.roster) said += "  " + printed(p.name);
  }
  to.pen.words(to.pen.cut(said, kRowScale, kFoot.w - kFootSplit - 2 * kCellPad),
               kFoot.x + kFootSplit + kCellPad, kFoot.y + 13, kRowScale, kPlain);

  to.pen.words(hud::rtcw_say("BACK"), kBackPlace.x + 6, kBackPlace.y + 12, kWordScale, kPale,
               kShadowed);
  to.press(kBackPlace, ServersPress::leave);
  to.pen.words(hud::rtcw_say("ACCEPT"), kJoinPlace.x + 5, kJoinPlace.y + 12, kWordScale,
               chosen(page) != nullptr ? kPale : kDim, kShadowed);
  to.press(kJoinPlace, ServersPress::join);
}

}  // namespace

RtcwServersLook rtcw_look_servers(ServersPage& page, const MenuFonts& fonts,
                                  const OwnLookFrame& frame) {
  RtcwServersLook out;
  Page pen(fonts, out.pieces);
  if (!frame.in_level) {
    pen.fill({0, 0, kFieldWide, ge::gen3::kFieldHigh}, {0, 0, 0, 1});
    pen.picture("menu_select", {0, 0, kFieldWide, ge::gen3::kFieldHigh});
    bands(pen);
  }
  banner(pen);
  if (!frame.in_level) pen.picture("BLACKGRAD", {0, 420, kFieldWide, -128});
  pen.fill(kFrame, frame.in_level ? kShadeInLevel : kShade);
  pen.frame(kFrame, kEdge);
  Laid to{pen, out.buttons};
  head(to, page);
  columns(to, page);
  servers(to, page, out.rows);
  const gn::ServerEntry* e = chosen(page);
  out.map = e != nullptr ? printed(e->info.map) : std::string();
  out.map_at = kPicture;
  pen.frame({kPicture.x - 1, kPicture.y - 1, kPicture.w + 2, kPicture.h + 2}, kEdge);
  foot(to, page);
  return out;
}

}  // namespace shooters_edge::menu
