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
namespace br = ge::browser;
namespace gn = ge::net;

constexpr MenuColour kSorted{0.1f, 0.2f, 0.37f, 1};

// The words over the window: this page's name and the page beside it.
constexpr float kJoinTitleLeft = 107;
constexpr ui::Rect kCreatePlace{424, 90, 118, 18};

// The window's parts, on the 640 by 480 field.
constexpr float kLeft = kListFrame.x, kTop = kListFrame.y, kWide = kListFrame.w;
constexpr float kHeadFoot = kTop + 20, kSourceLeft = kLeft + 30, kTypeLeft = kLeft + 300;
constexpr ui::Rect kSourcePlace{kLeft + 20, kTop + 4, 240, 20},
    kTypePlace{kTypeLeft, kTop + 4, 180, 20};
constexpr ui::Rect kPicture{kLeft + 497, kTop + 3, 100, 80};
constexpr float kButtonTop = kTop + 34, kButtonTall = 15;
constexpr float kLowButtonTop = kTop + 270;

// The filters: rows of four between the buttons and the columns.
constexpr float kFilterTop = kTop + 55, kFilterPitch = 14, kFilterTall = 12, kFilterFoot = 10;
constexpr float kFilterLeft = kLeft + 6, kFilterWide = 119, kFilterStep = 122;
constexpr size_t kFiltersAcross = 4;

constexpr float kTitlesTop = kTop + 85, kRowsTop = kTop + 100;
constexpr int kRowsFit = 11;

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
  std::vector<br::LookButton>& buttons;

  void press(const ui::Rect& box, br::Press what, int filter = -1) {
    buttons.push_back({.press = what, .box = box, .door = {}, .filter = filter});
  }

  void door(const ui::Rect& box, std::string_view to) {
    buttons.push_back({.press = br::Press::door, .box = box, .door = std::string(to)});
  }

  void face(std::string_view words, const ui::Rect& box) {
    pen.fill(box, kButton);
    pen.centred(hud::rtcw_say(words), box, box.y + kButtonFoot);
  }

  void button(std::string_view words, const ui::Rect& box, br::Press what) {
    face(words, box);
    press(box, what);
  }

  void filter(size_t place, std::string_view name, std::string_view value, br::Press what,
              int index = -1) {
    const size_t row = place / kFiltersAcross;
    const ui::Rect box{kFilterLeft + kFilterStep * static_cast<float>(place % kFiltersAcross),
                       kFilterTop + kFilterPitch * static_cast<float>(row), kFilterWide,
                       kFilterTall};
    pen.fill(box, kRowBack);
    pen.centred(hud::rtcw_say(name) + " " + hud::rtcw_say(value), box, box.y + kFilterFoot);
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
  to.door(kCreatePlace, kCreateDoor);
  const std::string_view source = !page.asks_masters() ? "Local"
                                  : page.asks_lan()    ? "Local and Internet"
                                                       : "Internet";
  to.pen.words(hud::rtcw_say("Source:") + " " + hud::rtcw_say(source), kSourceLeft, kHeadFoot,
               kWordScale, kPlain, kShadowed);
  to.press(kSourcePlace, br::Press::refresh);
  to.pen.words(hud::rtcw_say("Type:") + " " +
                   (page.mode_shown().empty() ? hud::rtcw_say("All") : printed(page.mode_shown())),
               kTypeLeft, kHeadFoot, kWordScale, kPlain, kShadowed);
  to.press(kTypePlace, br::Press::mode);

  to.button("Get New List", {kLeft + 10, kButtonTop, 105, kButtonTall}, br::Press::refresh);
  to.button("Sort", {kLeft + 126, kButtonTop, 94, kButtonTall}, br::Press::sort);

  to.filter(0, "View Empty:", page.hide_empty() ? "No" : "Yes", br::Press::empty);
  to.filter(1, "View Full:", page.hide_full() ? "No" : "Yes", br::Press::full);
  const std::string most = page.ping_bound() > 0 ? std::to_string(page.ping_bound()) : "Any";
  to.filter(2, "Max Ping:", most, br::Press::ping);
  const size_t own = std::min(page.filters().size(), std::size(kFilterWords));
  for (size_t i = 0; i < own; ++i)
    to.filter(3 + i, kFilterWords[i].name, filter_value(page, i), br::Press::filter,
              static_cast<int>(i));
}

void columns(Laid& to, const ServersPage& page) {
  const std::string sort = page.sort_words();
  for (const Column& c : kColumns) {
    const ui::Rect title{c.x, kTitlesTop, c.wide, kRowTall};
    to.pen.fill(title, sort.starts_with(c.sort) ? kSorted : kButton);
    to.pen.centred(hud::rtcw_say(c.title), title, title.y + kButtonFoot - 1);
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
  const ui::Rect specify{kLeft + 10, kLowButtonTop, 100, kButtonTall};
  to.face("Specify", specify);
  to.door(specify, kSpecifyDoor);

  const int answered = gn::server_list_answered(page.list());
  std::string state = answered == 0 && !page.refreshing()
                          ? "No servers found"
                          : std::to_string(answered) + (answered == 1 ? " server" : " servers");
  if (page.hidden() > 0) state += ", " + std::to_string(page.hidden()) + " hidden";
  if (page.refreshing()) state += ", still looking";
  std::string said = printed(page.note());
  if (const gn::ServerEntry* e = chosen(page); said.empty() && e != nullptr) {
    said = gn::to_string(e->address);
    for (const gn::ServerPlayer& p : e->info.roster) said += "  " + printed(p.name);
  }
  list_foot(to.pen, state, said);

  to.pen.words(hud::rtcw_say("BACK"), kBackPlace.x + 6, kBackPlace.y + 12, kWordScale, kPale,
               kShadowed);
  to.press(kBackPlace, br::Press::leave);
  to.pen.words(hud::rtcw_say("ACCEPT"), kJoinPlace.x + 5, kJoinPlace.y + 12, kWordScale,
               chosen(page) != nullptr ? kPale : kDim, kShadowed);
  to.press(kJoinPlace, br::Press::join);
}

}  // namespace

RtcwServersLook rtcw_look_servers(ServersPage& page, const MenuFonts& fonts,
                                  const OwnLookFrame& frame) {
  RtcwServersLook out;
  Page pen(fonts, out.pieces);
  list_window(pen, frame);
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
