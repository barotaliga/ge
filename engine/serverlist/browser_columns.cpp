// The server list's columns: what there is, what each says of a server, and the player's choice of
// them, kept in sb_columns and arranged on the page itself (C).
//
// ge:summary The server list's columns: their cells, sb_columns, and arranging them on the page
// ge:keywords server-browser sb_columns column-choice arrange-columns hidden-column server-cells
// ge:keywords sb_showaddress sb_showgamedir players-and-bots
// ge:skill net ui
// ge:test tests/serverlist_columns_test.cpp
#include <algorithm>

#include "serverlist/browser_state.hpp"

namespace ge::serverlist {
namespace {

// Whether the sb_show* switches show a column, asked while sb_columns says nothing.
bool switched_on(const Knobs& k, std::string_view id) {
  if (id == "map") return k.show.map;
  if (id == "mod") return k.show.game;
  if (id == "address") return k.show.address;
  if (id == "fraglimit") return k.show.frags;
  if (id == "timelimit") return k.show.time;
  if (id == "players" || id == "bots") return k.show.players;
  if (id == "ping") return k.show.ping;
  return id == "name" || id == "mode";
}

std::string setting_of(const net::ServerInfo& info, std::string_view key) {
  for (const auto& [name, value] : info.keys)
    if (folded_equal(name, key)) return value;
  return "-";
}

}  // namespace

// In the order they stand. Where they don't all fit, the highest `goes` leaves first.
std::vector<ui::PageColumn> server_columns() {
  std::vector<ui::PageColumn> out;
  const auto words = [&](const char* id, const char* head, int goes, float most) {
    ui::PageColumn& c = out.emplace_back();
    c.id = id;
    c.head = head;
    c.goes = goes;
    if (most > 0) c.most = most;
  };
  const auto number = [&](const char* id, const char* head, int goes) {
    words(id, head, goes, 0);
    out.back().right = true;
  };
  words("name", "SERVER", 0, 0);
  out.back().rests = true;
  words("map", "MAP", 5, 14);
  words("mode", "MODE", 6, 10);
  words("mod", "MOD", 7, 14);
  words("state", "STATE", 8, 14);
  words("address", "ADDRESS", 12, 0);
  number("skill", "SKILL", 9);
  number("fraglimit", "FRAGS", 11);
  number("timelimit", "TIME", 10);
  number("players", "PLAYERS", 1);
  number("bots", "BOTS", 4);
  number("ping", "PING", 2);
  return out;
}

std::string server_cell(const ServerBrowser& page, int index, std::string_view column) {
  const net::ServerInfo& in = page.list().entries[static_cast<size_t>(index)].info;
  if (column == "name") return (in.locked ? "* " : "") + in.name;
  if (column == "map") return in.map;
  if (column == "mode") return in.mode;
  if (column == "mod") return in.game;
  if (column == "state") return in.state;
  if (column == "address") return net::to_string(page.list().entries[size_t(index)].address);
  if (column == "skill") return in.skill >= 0 ? std::to_string(in.skill) : std::string("-");
  if (column == "players")
    return std::to_string(net::people(in)) + "/" + std::to_string(in.max_players);
  if (column == "bots") {
    const int bots = in.players - net::people(in);
    return bots > 0 ? std::to_string(bots) : std::string();
  }
  if (column == "ping") return page.latency_text(index);
  return setting_of(in, column);
}

void ServerBrowser::State::read_columns() {
  std::string now = k.columns;
  if (now.empty())
    for (const ui::PageColumn& c : server_columns())
      if (switched_on(k, c.id)) now.append(now.empty() ? "" : " ").append(c.id);
  if (now == columns_text) return;
  columns_text = now;
  columns = ui::read_column_choice(now, server_columns());
}

void ServerBrowser::State::press_columns(const BrowserInput& in) {
  read_columns();
  if (in.back || in.columns) return show(BrowserView::list);
  const auto last = static_cast<int>(columns.size()) - 1;
  const int was = column_at;
  column_at = std::clamp(column_at + (in.down ? 1 : 0) - (in.up ? 1 : 0) + in.wheel, 0, last);
  bool turn = in.join;
  if (in.click)
    for (size_t r = 0; r < row_boxes.size(); r++)
      if (row_boxes[r].contains(in.pointer.x, in.pointer.y)) {
        column_at = std::min(static_cast<int>(r) + column_top, last);
        turn = column_at == was;
      }
  ui::ColumnChoice& c = columns[static_cast<size_t>(column_at)];
  const int to = column_at + (in.right ? 1 : 0) - (in.left ? 1 : 0);
  if (to != column_at && to >= 0 && to <= last) {
    std::swap(c, columns[static_cast<size_t>(to)]);
    column_at = to;
  } else if (turn) {
    const auto shown = std::count_if(columns.begin(), columns.end(),
                                     [](const ui::ColumnChoice& o) { return o.shown; });
    if (c.shown && shown == 1) {
      after_key = "One column stays.";
      return;
    }
    c.shown = !c.shown;
  } else {
    return;
  }
  // Kept as read already: a hidden column keeps its place while the player arranges them.
  columns_text = ui::write_column_choice(columns);
  put("sb_columns", columns_text);
}

}  // namespace ge::serverlist
