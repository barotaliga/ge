// The server browser page's filters beyond one key each: the player's nine SAVED SEARCHES (kept in
// sb_filter1 to sb_filter9, each `NAME=words`, any number on at once) and the FILTER ROWS a panel
// shows, one a filter with its value in words, stepped either way: the standing ones, then the
// game's own.
//
// ge:summary JOIN A GAME's saved searches, and every filter as a row with a value to step
// ge:keywords server-browser saved-filter sb_filter1 sb_filters filter-panel filter-rows step
// ge:keywords hide-only-bots hide-locked mod-filter
// ge:skill net ui
// ge:test tests/serverlist_filters_test.cpp

#include <algorithm>
#include <array>
#include <cstddef>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "serverlist/browser_state.hpp"

namespace ge::serverlist {
namespace {

constexpr std::array<int32_t, 8> kPings = {0, 30, 40, 60, 80, 100, 150, 250};

// A cfg line cannot hold a double quote inside its value: two single ones stand for it.
std::string to_cfg(std::string_view words) {
  std::string out;
  for (const char c : words) c == '"' ? out += "''" : out += c;
  return out;
}
std::string from_cfg(std::string_view kept) {
  std::string out;
  for (size_t i = 0; i < kept.size(); i++) {
    const bool two = kept.substr(i, 2) == "''";
    out += two ? '"' : kept[i];
    i += two ? 1 : 0;
  }
  return out;
}

std::string slot_name(int slot) { return "sb_filter" + std::to_string(slot + 1); }

// The value after `now` in `all` (sorted, "" first), or before it, round the ends.
std::string next_word(const std::set<std::string>& all, const std::string& now, int way) {
  std::vector<std::string> list{""};
  list.insert(list.end(), all.begin(), all.end());
  const auto at = std::find(list.begin(), list.end(), now);
  const auto n = static_cast<std::ptrdiff_t>(list.size());
  const std::ptrdiff_t i = at == list.end() ? 0 : at - list.begin();
  return list[static_cast<size_t>((i + way + n) % n)];
}

std::string small_letters(std::string_view text) {
  std::string out = printable(text);
  for (char& c : out)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + 32);
  return out;
}

struct Standing {
  const char* name;
  const char* setting;
  bool Knobs::Hide::*hides;
};
// The ones that only hide or show.
constexpr std::array<Standing, 4> kStanding = {{
    {"FULL SERVERS", "sb_hidefull", &Knobs::Hide::full},
    {"ONLY BOTS", "sb_hideonlybots", &Knobs::Hide::only_bots},
    {"LOCKED", "sb_hidelocked", &Knobs::Hide::locked},
    {"SILENT", "sb_hidedead", &Knobs::Hide::silent},
}};
constexpr int kEmptyRow = static_cast<int>(kStanding.size());
constexpr int kPingRow = kEmptyRow + 1, kModeRow = kEmptyRow + 2, kModRow = kEmptyRow + 3;
constexpr int kGameRows = kEmptyRow + 4;

}  // namespace

void ServerBrowser::State::read_saved() {
  if (saved_text == k.saved.slots && saved_on == k.saved.on) return;
  saved_text = k.saved.slots;
  saved_on = k.saved.on;
  for (size_t i = 0; i < saved.size(); i++) {
    const std::string& kept = saved_text[i];
    const size_t cut = kept.find('=');
    SavedFilter& f = saved[i];
    f.name = cut == std::string::npos ? "" : kept.substr(0, cut);
    f.words = from_cfg(cut == std::string::npos ? kept : kept.substr(cut + 1));
    if (f.name.empty()) f.name = f.words;
    f.on = !f.words.empty() && saved_on.find(static_cast<char>('1' + i)) != std::string::npos;
    saved_asks[i] = f.on ? read_server_question(f.words) : ServerQuestion{};
  }
}

const std::array<SavedFilter, 9>& ServerBrowser::saved_filters() const {
  st_->read_saved();
  return st_->saved;
}

void ServerBrowser::toggle_saved(int slot) {
  State& st = *st_;
  st.read_saved();
  if (slot < 0 || slot >= 9 || st.saved[static_cast<size_t>(slot)].words.empty()) return;
  std::string on;
  for (int i = 0; i < 9; i++)
    if (st.saved[static_cast<size_t>(i)].on != (i == slot)) on += static_cast<char>('1' + i);
  st.put("sb_filters", on);
  st.rank_round_pick();
}

void ServerBrowser::save_filter(int slot, std::string_view name, std::string_view words) {
  State& st = *st_;
  if (slot < 0 || slot >= 9) return;
  std::string plain = printable(name);
  std::erase_if(plain, [](char c) { return c == '=' || c == '"'; });
  st.put(slot_name(slot), words.empty() ? "" : plain + "=" + to_cfg(words));
  st.rank_round_pick();
}

std::vector<FilterRow> ServerBrowser::filter_rows() const {
  const State& st = *st_;
  const Knobs::Hide& h = st.k.hide;
  std::vector<FilterRow> out;
  out.reserve(std::size(kStanding));
  for (const Standing& s : kStanding)
    out.push_back({s.name, h.*s.hides ? "HIDDEN" : "SHOWN", h.*s.hides});
  out.push_back({"EMPTY SERVERS",
                 h.busy    ? "ONLY THEM"
                 : h.empty ? "HIDDEN"
                           : "SHOWN",
                 h.busy || h.empty});
  const int ping = ping_bound();
  out.push_back({"PING", ping > 0 ? "UNDER " + std::to_string(ping) : "ANY", ping > 0});
  out.push_back({"MODE", h.mode.empty() ? "ANY" : capitals(h.mode), !h.mode.empty()});
  out.push_back({"MOD", h.mod.empty() ? "ANY" : capitals(h.mod), !h.mod.empty()});
  for (int i = 0; i < static_cast<int>(filters().size()); i++) {
    const std::string on = filter_words(i);
    out.push_back(
        {filters()[static_cast<size_t>(i)].name, on.empty() ? "ANY" : capitals(on), !on.empty()});
  }
  return out;
}

void ServerBrowser::clear_filters() {
  State& st = *st_;
  for (const char* on : {"sb_hidefull", "sb_hideempty", "sb_hidenotempty", "sb_hideonlybots",
                         "sb_hidelocked", "sb_hidehighping", "sb_maxping"})
    st.put(on, "0");
  for (const char* words : {"sb_mode", "sb_mod", "sb_info_filter", "sb_filters"}) st.put(words, "");
  st.put("sb_hidedead", "1");
  for (int i = 0; i < static_cast<int>(filters().size()); i++) st.marks.set(i, st.con, {});
  set_search("");
  st.rank_round_pick();
}

bool ServerBrowser::set_filter(std::string_view name, std::string_view words) {
  State& st = *st_;
  for (int i = 0; i < static_cast<int>(filters().size()); i++)
    if (folded_equal(filters()[static_cast<size_t>(i)].name, name)) {
      const bool found = st.marks.set(i, st.con, words);
      st.rank_round_pick();
      return found;
    }
  return false;
}

void ServerBrowser::step_filter(int row, int way) {
  State& st = *st_;
  const Knobs::Hide& h = st.k.hide;
  way = way < 0 ? -1 : 1;
  const auto seen = [&](std::string net::ServerInfo::*word) {
    std::set<std::string> all;
    for (const net::ServerEntry& e : st.list.entries)
      if (std::string w = small_letters(e.info.*word); !w.empty()) all.insert(std::move(w));
    return all;
  };
  if (row < 0) return;
  if (row < kEmptyRow) {
    const Standing& s = kStanding[static_cast<size_t>(row)];
    st.put(s.setting, h.*s.hides ? "0" : "1");
  } else if (row == kEmptyRow) {
    const int to = ((h.busy ? 2 : h.empty ? 1 : 0) + way + 3) % 3;
    st.put("sb_hideempty", to == 1 ? "1" : "0");
    st.put("sb_hidenotempty", to == 2 ? "1" : "0");
  } else if (row == kPingRow) {
    const auto n = static_cast<int>(kPings.size());
    const auto at = std::lower_bound(kPings.begin(), kPings.end(), ping_bound());
    st.put("sb_hidehighping", "0");
    st.put("sb_maxping", std::to_string(kPings[static_cast<size_t>(
                             (static_cast<int>(at - kPings.begin()) % n + way + n) % n)]));
  } else if (row == kModeRow) {
    st.put("sb_mode", next_word(seen(&net::ServerInfo::mode), h.mode, way));
  } else if (row == kModRow) {
    st.put("sb_mod", next_word(seen(&net::ServerInfo::game), h.mod, way));
  } else {
    st.marks.step(row - kGameRows, st.con, way);
  }
  st.rank_round_pick();
}

}  // namespace ge::serverlist
