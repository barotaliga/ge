// The server browser drawn and driven: its keys and clicks, the table with its columns, the footer,
// the empty states, and the rows' colours, pings and routes (servers_page.hpp).
//
// ge:summary The server browser's keys, table, footer and empty states, and each row's colour, ping
// ge:summary and route
// ge:keywords server-browser servers page table rows footer draw input join route ping colour
// ge:skill ui net
// ge:test tests/shooters_edge_servers_page_test.cpp
#include "shooters_edge/menu/servers_page.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string_view>
#include <utility>

#include "console/console.hpp"
#include "net/rendezvous.hpp"
#include "shooters_edge/menu/servers_page_internal.hpp"
#include "ui/font.hpp"

namespace shooters_edge::menu {

using namespace detail::servers_page;

namespace {

namespace ui = ge::ui;
namespace gn = ge::net;

constexpr std::string_view kTitle = "SERVERS";
constexpr std::string_view kHelp =
    "ENTER JOIN   LEFT/RIGHT/D SORT   F/E/M/P FILTERS   R REFRESH   ESC BACK";
constexpr std::string_view kSep = "  \xc2\xb7  ";  // a middle dot

std::string fit(const ui::Font& font, std::string_view text, float size, float width) {
  const size_t n = font.fit(text, size, width);
  if (n >= text.size()) return std::string(text);
  const size_t m = font.fit(text, size, std::max(0.0f, width - font.advance("...", size)));
  return std::string(text.substr(0, m)) + "...";
}

}  // namespace

ServersAction ServersPage::input(const ui::MenuInput& given, bool refresh_key) {
  // A click on a look's button is the key that does the same.
  ui::MenuInput in = given;
  if (in.click)
    for (const ServersButton& b : buttons_) {
      if (!b.box.contains(in.pointer_x, in.pointer_y)) continue;
      in.click = false;
      switch (b.press) {
        case ServersPress::leave:
          in.back = true;
          break;
        case ServersPress::refresh:
          refresh_key = true;
          break;
        case ServersPress::join:
          in.accept = true;
          break;
        case ServersPress::sort:
          in.right = true;
          break;
        case ServersPress::up:
          in.up = true;
          break;
        case ServersPress::down:
          in.down = true;
          break;
        case ServersPress::full:
          in.letter = 'f';
          break;
        case ServersPress::empty:
          in.letter = 'e';
          break;
        case ServersPress::mode:
          in.letter = 'm';
          break;
        case ServersPress::ping:
          in.letter = 'p';
          break;
        case ServersPress::specify:
          door_ = "specify";
          return ServersAction::door;
        case ServersPress::create:
          door_ = "host";
          return ServersAction::door;
      }
      break;
    }
  if (in.back) return ServersAction::leave;
  if (refresh_key && inited_) {
    refresh();
    return ServersAction::none;
  }
  if (in.letter != 0 && filter_key(in.letter)) {
    const int was =
        selected_ < static_cast<int>(rows_.size()) ? rows_[static_cast<size_t>(selected_)] : -1;
    build_rows();
    const auto it = std::find(rows_.begin(), rows_.end(), was);
    selected_ = it != rows_.end() ? static_cast<int>(it - rows_.begin()) : 0;
    return ServersAction::none;
  }
  const int n = static_cast<int>(rows_.size());
  if (in.up && selected_ > 0) selected_--;
  if (in.down && selected_ + 1 < n) selected_++;
  if (in.left || in.right) {
    sort_step(in.right ? 1 : -1);
    read_settings();
    const int was = selected_ < n ? rows_[static_cast<size_t>(selected_)] : -1;
    build_rows();
    const auto it = std::find(rows_.begin(), rows_.end(), was);
    selected_ = it != rows_.end() ? static_cast<int>(it - rows_.begin()) : 0;
  }
  bool join = in.accept;
  if (in.click || in.pointer_moved) {
    const int at = hit(in.pointer_x, in.pointer_y);
    if (at >= 0 && at < n) {
      selected_ = at;
      join = join || in.click;
    } else if (in.click) {
      join = false;
    }
  }
  if (join && selected_ < n) {
    const gn::ServerEntry& e =
        list_.entries[static_cast<size_t>(rows_[static_cast<size_t>(selected_)])];
    chosen_ = gn::to_string(e.address);
    // A listed match that never answered is behind a home router: joined through the rendezvous
    // by its session (cl_reach, read by the connect), with the host and its master's tag when its
    // node takes only token connects; any other join goes straight.
    std::string reach;
    if (e.session != 0 && !e.answered) {
      reach = std::to_string(e.session);
      if (e.host_id != 0) reach += "/" + std::to_string(e.host_id) + "/" + std::to_string(e.tag);
      reach += "@" + chosen_;
    }
    if (con_ != nullptr && con_->cvars().find("cl_reach") != nullptr)
      con_->cvars().set("cl_reach", reach, ge::console::Source::local);
    return ServersAction::join;
  }
  return ServersAction::none;
}

void ServersPage::draw(ui::DrawList& list, int width, int height, const ui::MenuStyle& style) {
  problems_.clear();
  cells_.clear();
  buttons_.clear();
  const float w = static_cast<float>(width), h = static_cast<float>(height);
  const float s = std::min(w, h) / 720.0f;
  const bool portrait = h > w;
  const ui::Font& bold = style.title_font ? *style.title_font : ui::ui_font(ui::Weight::semibold);
  const ui::Font& small = style.small_font ? *style.small_font : ui::ui_font(ui::Weight::medium);
  const float margin = (portrait ? 24.0f : 48.0f) * s;
  const float ts = std::max(s, 0.75f);
  const float title = style.title_size * ts, word = style.small_size * ts;
  const float line = word * 1.6f;
  const float inner = w - 2 * margin;
  list.rect({0, 0, w, h}, ui::hex(0x000000, 0.66f));

  // The title row: the page's name, then how the refresh stands.
  const float title_base = margin + title;
  list.text(bold, title, margin, title_base, kTitle, style.text, ui::Align::left, style.tracking);
  const int answered = gn::server_list_answered(list_);
  const int known = static_cast<int>(list_.entries.size());
  const bool going = inited_ && !gn::server_list_done(list_, now_us_);
  std::string where = std::to_string(answered) + (answered == 1 ? " SERVER" : " SERVERS");
  if (known > answered) where += " OF " + std::to_string(known) + " ASKED";
  where += std::string(kSep) + (going ? "REFRESHING" : "SORTED BY " + upper(sort_words()));
  if (const std::string f = filter_words(); !f.empty())
    where += std::string(kSep) + f + " (" + std::to_string(hidden_) + " HIDDEN)";
  const float title_w = bold.advance(kTitle, title, style.tracking);
  if (title_w + small.advance(where, word) + 24 * s > inner)
    list.text(small, word, margin, title_base + line, fit(small, where, word, inner),
              style.text_dim);
  else
    list.text(small, word, w - margin, title_base, where, style.text_dim, ui::Align::right);

  // The columns: the name takes what the others leave; the optional ones go first when it would
  // be squeezed.
  struct Col {
    std::string_view head;
    float width;  // at the reference, px; 0: the name's
    bool right;
    gn::ServerColumn column;
    const char* key;
  };
  const bool narrow = inner < 760 * s;
  Col cols[] = {{"NAME", 0, false, gn::ServerColumn::name, ""},
                {"ADDRESS", show_address_ ? 176.0f : 0, false, gn::ServerColumn::address, ""},
                {"MODE", narrow ? 0.0f : 96, false, gn::ServerColumn::mode, ""},
                {"GAME", show_game_ ? 96.0f : 0, false, gn::ServerColumn::game, ""},
                {"MAP", show_map_ ? 120.0f : 0, false, gn::ServerColumn::map, ""},
                {"PLAYERS", show_players_ ? 104.0f : 0, true, gn::ServerColumn::players, ""},
                {"FL", show_fl_ ? 48.0f : 0, true, gn::ServerColumn::key, "fraglimit"},
                {"TL", show_tl_ ? 48.0f : 0, true, gn::ServerColumn::key, "timelimit"},
                {"PING", show_ping_ ? 72.0f : 0, true, gn::ServerColumn::ping, ""},
                {"SKILL", narrow ? 0.0f : 64, true, gn::ServerColumn::skill, ""}};
  constexpr size_t kCols = std::size(cols);
  const auto fixed_width = [&] {
    float f = 0;
    for (size_t c = 1; c < kCols; c++) f += cols[c].width * s;
    return f;
  };
  for (const size_t drop : {size_t{1}, size_t{3}, size_t{6}, size_t{7}, size_t{2}, size_t{9}})
    if (inner - 24 * s - fixed_width() < 200 * s) cols[drop].width = 0;
  const float fixed = fixed_width();
  float xs[kCols], ws[kCols];
  float x = margin + 12 * s;
  for (size_t c = 0; c < kCols; c++) {
    ws[c] = c == 0 ? std::max(80 * s, inner - 24 * s - fixed) : cols[c].width * s;
    xs[c] = x;
    x += ws[c];
  }
  const float head_base = title_base + (portrait ? 2.4f : 1.6f) * line;
  for (size_t c = 0; c < kCols; c++) {
    if (ws[c] <= 0) continue;
    const bool sorted = sorted_by(cols[c].column) && (cols[c].column != gn::ServerColumn::key ||
                                                      sort_keys_.front().key == cols[c].key);
    const float tx = cols[c].right ? xs[c] + ws[c] - 8 * s : xs[c];
    list.text(bold, word * 0.85f, tx, head_base, cols[c].head,
              sorted ? style.accent_hi : style.text_dim,
              cols[c].right ? ui::Align::right : ui::Align::left, style.tracking);
  }

  // The footer: the selected server's facts and players, over the keys.
  const float help_base = h - margin;
  const float roster_base = help_base - line * 1.3f;
  const float facts_base = roster_base - line;
  list.text(small, word, margin, help_base, fit(small, kHelp, word, inner), style.text_dim);
  const gn::ServerEntry* e =
      selected_ < static_cast<int>(rows_.size())
          ? &list_.entries[static_cast<size_t>(rows_[static_cast<size_t>(selected_)])]
          : nullptr;
  const std::string& note = !note_.empty() ? note_ : info_problem_;
  if (!note.empty()) {
    list.text(small, word, margin, facts_base, fit(small, note, word, inner), style.accent_hi);
  } else if (e != nullptr && status_) {
    std::string facts = gn::to_string(e->address);
    if (!e->info.game.empty()) facts += std::string(kSep) + upper(e->info.game);
    if (!e->info.state.empty()) facts += std::string(kSep) + upper(printable(e->info.state));
    for (const std::string& m : e->info.mods) facts += std::string(kSep) + upper(printable(m));
    if (e->info.max_spectators > 0 || e->info.spectators > 0)
      facts += std::string(kSep) + std::to_string(e->info.spectators) + "/" +
               std::to_string(e->info.max_spectators) + " WATCHING";
    if (e->from & gn::kServerFromLan) facts += std::string(kSep) + "LAN";
    if (const std::string r = route_words(rows_[static_cast<size_t>(selected_)]); !r.empty())
      facts += std::string(kSep) + r;
    list.text(small, word, margin, facts_base, fit(small, facts, word, inner), style.text_dim);
  }
  if (e != nullptr && status_) {
    std::string who;
    for (const gn::ServerPlayer& p : e->info.roster) {
      if (p.spectator) continue;
      if (!who.empty()) who += ", ";
      who += printable(p.name);
      if (!p.team.empty()) who += " (" + printable(p.team) + ")";
      who += " " + std::to_string(p.frags);
    }
    if (who.empty()) who = "NOBODY PLAYING";
    list.text(small, word, margin, roster_base, fit(small, who, word, inner), style.text);
  }

  // The rows.
  const float top = head_base + line * 0.6f;
  const float bottom = (status_ || !note.empty() ? facts_base : help_base) - line * 1.2f;
  const float row_h = std::max(word * 1.9f, 34 * s);
  const int fits = std::max(1, static_cast<int>((bottom - top) / row_h));
  const int n = static_cast<int>(rows_.size());
  if (selected_ < first_) first_ = selected_;
  if (selected_ >= first_ + fits) first_ = selected_ - fits + 1;
  first_ = std::clamp(first_, 0, std::max(0, n - fits));
  if (n == 0) {
    const float cy = (top + bottom) * 0.5f;
    const bool filtered = hidden_ > 0;
    const std::string_view big = filtered ? "EVERY SERVER FILTERED OUT"
                                 : going  ? "LOOKING FOR SERVERS"
                                          : "NO SERVERS FOUND";
    list.text(bold, title * 0.7f, w * 0.5f, cy, big, style.text, ui::Align::center, style.tracking);
    const std::string how =
        filtered
            ? std::to_string(hidden_) + (hidden_ == 1 ? " server answered" : " servers answered") +
                  " and the filters hide them. F, E, M and P change the filters."
        : going ? "On the LAN and at the masters."
        : config_.masters.empty() && config_.own_masters.empty()
            ? "None answered on the LAN. Name masters with sb_masters, or servers with sb_servers."
            : "None answered on the LAN or at the masters. R asks again.";
    list.text(small, word, w * 0.5f, cy + line * 1.4f, fit(small, how, word, inner), style.text_dim,
              ui::Align::center);
    return;
  }
  for (int r = first_; r < n && r < first_ + fits; r++) {
    const gn::ServerEntry& se = list_.entries[static_cast<size_t>(rows_[static_cast<size_t>(r)])];
    const gn::ServerInfo& in = se.info;
    const ui::Rect cell{margin, top + static_cast<float>(r - first_) * row_h, inner, row_h - 4 * s};
    cells_.push_back(cell);
    const bool sel = r == selected_;
    list.rect(cell, sel ? style.accent : style.slab, style.radius * s);
    const float base = cell.y + cell.h * 0.5f + word * 0.36f;
    const bool full = in.max_players > 0 && in.players >= in.max_players;
    ui::Color tc = sel ? style.text_focus : style.text;
    ui::Color dim = sel ? style.text_focus : style.text_dim;
    if (ui::Color c; colour_servers_ && row_colour(in, se.ping_ms, c)) tc = dim = c;
    const std::string name = (in.locked ? "* " : "") + printable(in.name);
    const auto key = [&](const char* k) {
      for (const auto& [kk, v] : in.keys)
        if (kk == k) return printable(v);
      return std::string("-");
    };
    const std::string cells[kCols] = {
        name,
        gn::to_string(se.address),
        upper(printable(in.mode)),
        printable(in.game),
        printable(in.map),
        std::to_string(in.players) + " / " + std::to_string(in.max_players),
        key("fraglimit"),
        key("timelimit"),
        ping_words(rows_[static_cast<size_t>(r)], se.ping_ms),
        in.skill < 0 ? "-" : std::to_string(in.skill)};
    for (size_t c = 0; c < kCols; c++) {
      if (ws[c] <= 0) continue;
      const ui::Font& f = c == 0 ? bold : small;
      const std::string text = fit(f, cells[c], word, ws[c] - 12 * s);
      const float tx = cols[c].right ? xs[c] + ws[c] - 8 * s : xs[c];
      const ui::Color col = c == 0 ? tc : (c == 5 && full) ? style.accent_hi : dim;
      list.text(f, word, tx, base, text, sel && c == 5 && full ? tc : col,
                cols[c].right ? ui::Align::right : ui::Align::left);
    }
  }
  if (n > fits) {
    const std::string more = std::to_string(first_ + 1) + "-" +
                             std::to_string(std::min(n, first_ + fits)) + " OF " +
                             std::to_string(n);
    list.text(small, word * 0.85f, w - margin, bottom + line * 0.8f, more, style.text_dim,
              ui::Align::right);
  }
  if (small.advance(kHelp, word) > inner)
    problems_.push_back("the keys are wider than the screen at " + std::to_string(width) + "x" +
                        std::to_string(height));
}

bool ServersPage::proxy_row(const gn::ServerInfo& info) const {
  if (info.game == "qizmo") return true;
  return route_query_.is_forwarder != nullptr && route_query_.is_forwarder(info);
}

void ServersPage::route_frame() {
  if (!find_routes_ || route_query_.ask == nullptr || !inited_) return;
  if (!routing_) {
    if (!gn::server_list_done(list_, now_us_)) return;
    gn::Transport* t = route_borrowed_;
    if (t == nullptr && borrowed_ == nullptr) {
      if (route_own_.kind == gn::TransportKind::none &&
          !gn::open_udp_transport(route_own_, gn::ipv4(0, 0, 0, 0, 0), nullptr))
        return;
      t = &route_own_;
    }
    if (t == nullptr) return;  // a lab's list with no transport for the forwarders
    finder_.tries = prox_retries_;
    finder_.timeout_us = int64_t{prox_timeout_} * 1000;
    finder_.gap_us = 1000000 / std::max(1, prox_per_s_);
    ge::forward::route_finder_start(finder_, route_query_, *t, list_, now_us_);
    // sb_ignore_proxy: forwarders whose address holds one of its words are not asked.
    const std::vector<std::string> ignore = split_words(ignore_proxy_);
    std::erase_if(finder_.asked, [&](const ge::forward::RouteFinder::Asked& a) {
      const std::string at = gn::to_string(a.forwarder);
      for (const std::string& w : ignore)
        if (at.find(w) != std::string::npos) return true;
      return false;
    });
    routing_ = true;
  }
  if (routes_ready_) return;
  ge::forward::route_finder_update(finder_, now_us_);
  if (ge::forward::route_finder_done(finder_, now_us_)) {
    table_ = ge::forward::route_finder_table(finder_, list_);
    routes_ready_ = true;
  }
}

bool ServersPage::row_colour(const gn::ServerInfo& in, int ping_ms, ui::Color& out) {
  const auto key = [&](std::string_view k) {
    for (const auto& [kk, v] : in.keys)
      if (kk.size() == k.size() && std::equal(kk.begin(), kk.end(), k.begin(), [](char a, char b) {
            return std::tolower(static_cast<unsigned char>(a)) ==
                   std::tolower(static_cast<unsigned char>(b));
          }))
        return v;
    return std::string();
  };
  std::string nofake = key("nofake");
  for (char& ch : nofake) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
  if (in.locked || std::atoi(key("needpass").c_str()) >= 1 ||
      std::atoi(key("anticheat").c_str()) >= 2 || nofake == "ENABLED") {
    out = ui::hex(0x7f7f7f);
    return true;
  }
  if (ping_ms >= 0 && ping_ms < 30) {
    out = ui::hex(0x00ff00);
    return true;
  }
  return false;
}

std::string ServersPage::ping_words(int index, int ping_ms) const {
  // sb_findroutes: a server faster through forwarders shows that ping, marked with a star.
  const ge::forward::Route r = route_to(index);
  if (r.found && !r.forwarders.empty()) return "*" + std::to_string(r.ping_ms);
  return ping_ms < 0 ? "-" : std::to_string(ping_ms);
}

ge::forward::Route ServersPage::route_to(int index) const {
  if (!routes_ready_ || index < 0 || static_cast<size_t>(index) >= list_.entries.size()) return {};
  return ge::forward::best_route(table_, list_.entries[static_cast<size_t>(index)].address);
}

std::string ServersPage::route_words(int index) const {
  if (!find_routes_) return {};
  if (!routes_ready_) return "FINDING ROUTES";
  const ge::forward::Route r = route_to(index);
  if (!r.found) return "NO ROUTE FOUND";
  if (r.forwarders.empty()) return "DIRECT IS BEST";
  const size_t n = r.forwarders.size();
  return "ROUTE " + std::to_string(n) + (n == 1 ? " HOP " : " HOPS ") + std::to_string(r.ping_ms) +
         " MS";
}

void ServersPage::connect_by_route(ge::console::Console& c, const std::string& address,
                                   bool observe) {
  gn::Address to;
  std::string text = address;
  if (text.find(':') == std::string::npos) text += ":" + std::to_string(lan_first_);
  int index = -1;
  const bool parsed = gn::parse_address(text, to);
  for (size_t i = 0; i < list_.entries.size(); i++)
    if ((parsed && list_.entries[i].address == to) ||
        gn::to_string(list_.entries[i].address) == address)
      index = static_cast<int>(i);
  const ge::forward::Route r = route_to(index);
  std::string chain;
  if (!r.found) {
    c.print("No route found, trying to connect directly...");
  } else if (r.forwarders.empty()) {
    c.print("Direct route is the best route, connecting directly...");
  } else {
    c.print("Shortest path length: " + std::to_string(r.ping_ms) + " ms");
    for (const gn::Address& hop : r.forwarders) {
      if (!chain.empty()) chain += "@";
      chain += gn::to_string(hop);
      c.print("  " + gn::to_string(hop));
    }
    c.print("  " + text);
    c.print("Connecting using " + std::to_string(r.forwarders.size()) +
            (r.forwarders.size() == 1 ? " proxy" : " proxies") + " with best ping " +
            std::to_string(r.ping_ms) + " ms");
  }
  if (c.cvars().find("cl_proxyaddr") != nullptr)
    c.cvars().set("cl_proxyaddr", chain, ge::console::Source::local);
  if (observe && c.cvars().find("spectator") != nullptr)
    c.cvars().set("spectator", "1", ge::console::Source::local);
  c.execute("connect " + address);
}

}  // namespace shooters_edge::menu
