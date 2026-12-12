// The server browser's list as it is kept and stepped: the masters' answers cached on disk and
// read back, the refresh, the frame's polls, the web list and the rows built from it
// (servers_page.hpp).
//
// ge:summary The server browser's list: its caches on disk, refresh, the frame's polls, the web
// ge:summary list, the rows
// ge:keywords server-browser servers list cache master refresh frame web-list rows
// ge:skill ui net
// ge:test tests/shooters_edge_servers_page_test.cpp
#include "shooters_edge/menu/servers_page.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

#include "console/console.hpp"
#include "net/rendezvous.hpp"
#include "ui/font.hpp"

namespace shooters_edge::menu {

namespace ui = ge::ui;
namespace gn = ge::net;

std::filesystem::path ServersPage::master_cache_path(const gn::Address& master) const {
  std::string name = gn::to_string(master);
  for (char& c : name)
    if (c == '.' || c == ':') c = '_';
  return cache_dir_ / "sb" / "cache" / (name + ".txt");
}

namespace {

bool read_text(const std::filesystem::path& path, std::string& out) {
  std::ifstream in(path, std::ios::binary);
  if (!in) return false;
  std::ostringstream all;
  all << in.rdbuf();
  out = all.str();
  return true;
}

bool write_text(const std::filesystem::path& path, const std::string& text) {
  std::error_code ec;
  std::filesystem::create_directories(path.parent_path(), ec);
  std::ofstream out(path, std::ios::binary | std::ios::trunc);
  out << text;
  return static_cast<bool>(out);
}

}  // namespace

bool ServersPage::read_list_cache() {
  if (cache_dir_.empty()) return false;
  const std::filesystem::path path = cache_dir_ / "sb" / "servers.txt";
  std::string text;
  if (!read_text(path, text)) return false;
  int bad = 0;
  const int n = gn::server_list_read_cache(list_, text, &bad);
  if (con_ != nullptr)
    con_->print(n > 0     ? "Successfully read " + std::to_string(n) + " servers"
                : bad > 0 ? "Corrupted data"
                          : "No servers read");
  if (n <= 0) return false;
  cache_written_ = true;  // the list is the file's: nothing new to write back
  return true;
}

void ServersPage::add_cached() {
  // A master's list kept from its last answer is asked beside it, so a silent master still
  // lists its servers (read whatever sb_mastercache is, as only its writing is switched).
  if (cache_dir_.empty()) return;
  for (const gn::Address& m : list_.config.masters) {
    std::string text;
    if (!read_text(master_cache_path(m), text)) continue;
    for (const gn::Address& a : gn::parse_address_lines(text))
      gn::server_list_add(list_, a, gn::kServerFromCache, now_us_);
  }
}

void ServersPage::write_caches() {
  if (cache_written_ || cache_dir_.empty() || !gn::server_list_done(list_, now_us_)) return;
  cache_written_ = true;
  if (master_cache_)
    for (size_t m = 0; m < list_.masters.size() && m < list_.config.masters.size(); m++)
      if (!list_.masters[m].got.empty())
        write_text(master_cache_path(list_.config.masters[m]),
                   gn::address_lines(list_.masters[m].got));
  if (!list_cache_) return;
  const std::filesystem::path path = cache_dir_ / "sb" / "servers.txt";
  const bool ok = write_text(path, gn::server_list_cache_text(list_));
  if (con_ != nullptr)
    con_->print(ok ? std::string("Wrote server list contents to disk")
                   : "Couldn't write " + path.string() + ".");
}

void ServersPage::tell_done() {
  // f_sbrefreshdone: the player's alias run once a refresh's sweep is over (tp_triggers 0 stops
  // it, as it stops the other f_ hooks).
  if (told_done_ || !gn::server_list_done(list_, now_us_)) return;
  told_done_ = true;
  if (con_ == nullptr || con_->aliases().count("f_sbrefreshdone") == 0) return;
  const ge::console::Cvar* fire = con_->cvars().find("tp_triggers");
  if (fire != nullptr && std::atof(fire->value.c_str()) == 0) return;
  con_->append("f_sbrefreshdone");
}

void ServersPage::refresh() {
  gn::server_list_refresh(list_, now_us_);
  if (listing_) gn::directory_refresh(listing_dir_, now_us_);
  // The web lists asked again: no redirect followed, given up after `cl_http_timeout` s
  // of silence (15 when the game has none).
  double wait_s = 15;
  if (con_ != nullptr)
    if (const ge::console::Cvar* v = con_->cvars().find("cl_http_timeout"))
      wait_s = std::max(1.0, std::atof(v->value.c_str()));
  for (WebList& l : web_lists_) {
    gn::HttpOptions o;
    o.user_agent = "shooters_edge";
    o.redirects = 0;
    o.stall_s = wait_s;
    o.most_bytes = 1024 * 1024 - 1;
    gn::http_start(l.fetch, l.url, o, static_cast<double>(now_us_) / 1e6);
    l.over = false;
  }
  add_cached();
  cache_written_ = false;
  told_done_ = false;
  routing_ = routes_ready_ = false;
  table_ = {};
  selected_ = 0;
  first_ = 0;
  build_rows();
}

void ServersPage::frame(double dt) {
  carry_us_ += dt * 1e6;
  const auto whole = static_cast<int64_t>(carry_us_);
  carry_us_ -= static_cast<double>(whole);
  now_us_ += whole;
  if (!inited_) return;
  read_settings();
  // The selected server asked again every `sb_liveupdate` s once the refresh is done.
  live_s_ += dt;
  if (live_update_ >= 1 && live_s_ >= live_update_ && gn::server_list_done(list_, now_us_) &&
      selected_ < static_cast<int>(rows_.size())) {
    gn::server_list_requery(list_, rows_[static_cast<size_t>(selected_)]);
    live_s_ = 0;
  }
  web_frame();
  if (listing_) {
    gn::directory_update(listing_dir_, now_us_);
    gn::server_list_take_listed(list_, listing_dir_, now_us_);
  }
  gn::server_list_update(list_, now_us_);
  write_caches();
  tell_done();
  route_frame();
  // The selection stays on its server as the rows sort themselves around it.
  const int was = selected_ >= 0 && selected_ < static_cast<int>(rows_.size())
                      ? rows_[static_cast<size_t>(selected_)]
                      : -1;
  build_rows();
  if (was >= 0) {
    const auto it = std::find(rows_.begin(), rows_.end(), was);
    if (it != rows_.end()) selected_ = static_cast<int>(it - rows_.begin());
  }
}

// The web lists moved on; each that came read into the list, each that failed said.
void ServersPage::web_frame() {
  for (WebList& l : web_lists_) {
    if (l.over || !gn::http_step(l.fetch, static_cast<double>(now_us_) / 1e6)) continue;
    l.over = true;
    const gn::HttpFetch& f = l.fetch;
    if (f.state != gn::HttpState::done || f.status >= 400) {
      if (con_ != nullptr)
        con_->print("[HTTP] Failed to fetch '" + l.url + "': " +
                    (f.state == gn::HttpState::done ? gn::http_status_text(f.status) : f.error));
      continue;
    }
    std::vector<gn::Address> found;
    if (l.record == 0) {
      found = gn::parse_address_lines(
          std::string_view(reinterpret_cast<const char*>(f.body.data()), f.body.size()));
    } else {
      const auto n = static_cast<size_t>(l.record);
      for (size_t at = 0; at + n <= f.body.size(); at += n) {
        const uint8_t* b = f.body.data() + at;
        found.push_back(gn::ipv4(b[0], b[1], b[2], b[3], static_cast<uint16_t>(b[4] << 8 | b[5])));
      }
    }
    for (const gn::Address& a : found)
      gn::server_list_add(list_, a, gn::kServerFromMaster, now_us_);
  }
}

void ServersPage::build_rows() {
  read_settings();
  filter_ = gn::ServerFilter{};
  filter_.hide_full = hide_full_;
  filter_.hide_empty = hide_empty_;
  filter_.hide_not_empty = hide_not_empty_;
  filter_.hide_silent = hide_dead_;
  filter_.mode = mode_;
  filter_.max_ping_ms = effective_ping();
  filter_.info = info_rules_;
  gn::server_list_view(list_, filter_, sort_keys_, rows_);
  if (game_sort == 0)  // Quake II's 0: the order the servers were found, the silent last
    std::stable_sort(rows_.begin(), rows_.end(), [&](int a, int b) {
      const bool sa = list_.entries[static_cast<size_t>(a)].ping_ms < 0;
      const bool sb = list_.entries[static_cast<size_t>(b)].ping_ms < 0;
      return sa != sb ? sb : a < b;
    });
  if (show_proxies_ != 1)  // sb_showproxies: the forwarders hidden (0) or alone (2)
    rows_.erase(std::remove_if(rows_.begin(), rows_.end(),
                               [&](int i) {
                                 return proxy_row(list_.entries[static_cast<size_t>(i)].info) !=
                                        (show_proxies_ == 2);
                               }),
                rows_.end());
  // The answered servers the filters leave out, for the title row.
  std::vector<int> all;
  gn::ServerFilter none;
  none.hide_silent = hide_dead_;
  gn::server_list_view(list_, none, gn::ServerSort::ping, all);
  hidden_ = std::max(0, static_cast<int>(all.size() - rows_.size()));
  if (selected_ >= static_cast<int>(rows_.size()))
    selected_ = std::max(0, static_cast<int>(rows_.size()) - 1);
}

int ServersPage::hit(float x, float y) const {
  for (size_t i = 0; i < cells_.size(); i++)
    if (cells_[i].contains(x, y)) return first_ + static_cast<int>(i);
  return -1;
}

int ServersPage::first_row(int fits) {
  const int n = static_cast<int>(rows_.size());
  if (selected_ < first_) first_ = selected_;
  if (selected_ >= first_ + fits) first_ = selected_ - fits + 1;
  first_ = std::clamp(first_, 0, std::max(0, n - fits));
  return first_;
}

bool ServersPage::refreshing() const { return inited_ && !gn::server_list_done(list_, now_us_); }

void ServersPage::set_boxes(std::vector<ui::Rect> rows, std::vector<ServersButton> buttons) {
  problems_.clear();
  cells_ = std::move(rows);
  buttons_ = std::move(buttons);
}

}  // namespace shooters_edge::menu
