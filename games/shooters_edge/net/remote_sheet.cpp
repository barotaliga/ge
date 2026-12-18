// The window's view of a server's settings sheet (remote_sheet.hpp).
//
// ge:summary The server settings page's sheet kept from a listen, our server or a stock one
// ge:keywords remote_sheet_command remote_sheet_step remote_sheet_take_print serversheet
// ge:keywords remote_sheet_repo_step repo-maps
// ge:skill net shooter
// ge:test tests/shooters_edge_sheet_test.cpp
#include "shooters_edge/net/remote_sheet.hpp"

#include <algorithm>

#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/net/remote.hpp"

namespace shooters_edge::net {

namespace gc = ge::classic;
namespace gs = ge::server;

namespace {

// The sheet our server sent this end; null when the server is not ours. A game's row may say it
// its own way (Quake's: the extension bit); else a module's server offered it as it entered.
gs::SettingsSheet* ours_sent(Remote& r) {
  if (!r.active || r.joined == nullptr) return nullptr;
  if (r.joined->quirks.own_sheet != nullptr) return r.joined->quirks.own_sheet(r);
  return r.demo.sheet_offered ? &r.demo.sheet : nullptr;  // a module's sheet (svc 120)
}
bool ours(Remote& r) { return ours_sent(r) != nullptr; }

// A stock server's settings read from the info this end holds (Quake's way); null: not this way.
bool by_info(const Remote& r) {
  return r.joined != nullptr && r.joined->quirks.sheet_info != nullptr;
}
const std::string* info_of(const Remote& r) {
  return by_info(r) ? r.joined->quirks.sheet_info(r) : nullptr;
}

void say(Remote& r, const std::string& line) { remote_command(r, line); }

// The listings of the server the window is on asked (again).
void ask_listings(Remote& r, double now_s) {
  RemoteSheet& s = r.sheet;
  if (s.source == gc::SheetSource::qw_match) {
    for (const std::string& line : gc::qw_match_listing_asks()) say(r, line);
    s.listen_until = now_s + kListenSeconds;
  } else if (s.source == gc::SheetSource::q2_plain || s.source == gc::SheetSource::q2_match) {
    s.q2_info.clear();
    s.q2_match_asked = false;
    say(r, "info");
    s.listen_until = now_s + kListenSeconds;
  }
}

// A stock QuakeWorld server's sheet read from its info again, a listing's values kept where the
// info says nothing of them.
void read_qw_info(Remote& r) {
  const std::string* info = info_of(r);
  if (info == nullptr) return;
  RemoteSheet& s = r.sheet;
  const gs::SettingsSheet before = s.sheet;
  gc::qw_sheet_from_info(s.sheet, *info);
  for (gs::SheetRow& row : s.sheet.rows)
    if (row.value.empty())
      if (const gs::SheetRow* was = gs::sheet_find(before, row.name)) row.value = was->value;
}

}  // namespace

void remote_sheet_command(Remote& r, const std::string& word, double now_s) {
  RemoteSheet& s = r.sheet;
  if (!r.active) s.map_repo_told.clear();
  remote_sheet_repo_step(s, now_s);  // a server left: its repositories' maps forgotten
  if (word == "close") {
    if (s.open && s.source == gc::SheetSource::ours && ours(r)) say(r, "ge_sheet stop");
    s.open = false;
    s.listen_until = -1;
    s.ask_at = -1;
    return;
  }
  if (word == "changed") {  // a change sent: the listings asked again a moment later
    if (s.source != gc::SheetSource::ours && s.source != gc::SheetSource::none)
      s.ask_at = now_s + 0.5;
    return;
  }
  const bool opening = word == "open" || !s.open;
  s.open = true;
  // The window's own server, unless a joined server is up: the window keeps its listen game (the
  // demo behind the menu) while it plays elsewhere, and the page is the joined server's then.
  if (!r.active && s.local && s.local(s.sheet)) {
    s.source = gc::SheetSource::ours;
    return;
  }
  // No page: not joined, or an end that has neither our sheet nor an info to read it from.
  if (!r.active || r.joined == nullptr || (by_info(r) && info_of(r) == nullptr && !ours(r))) {
    s.source = gc::SheetSource::none;
    s.sheet = gs::SettingsSheet{};
    return;
  }
  if (ours(r)) {
    s.source = gc::SheetSource::ours;
    if (opening) {
      ours_sent(r)->asked = true;
      say(r, "ge_sheet");
    }
    return;
  }
  if (const std::string* info = info_of(r)) {
    s.source = gc::qw_sheet_source(*info, false);
    read_qw_info(r);
    if (opening) ask_listings(r, now_s);
    return;
  }
  if (s.info && s.from_info != nullptr) {
    std::string info = s.info();
    if (opening || s.source != gc::SheetSource::info || info != s.info_seen) {
      s.source = gc::SheetSource::info;
      s.info_seen = std::move(info);
      if (s.info_seen.empty())
        s.sheet = gs::SettingsSheet{};
      else
        s.from_info(s.sheet, s.info_seen);
    }
    return;
  }
  if (opening) {
    if (s.source != gc::SheetSource::q2_match) s.source = gc::SheetSource::q2_plain;
    ask_listings(r, now_s);
  }
}

bool remote_sheet_take_print(RemoteSheet& s, bool q2, const std::string& text, std::string& keep) {
  keep.clear();
  bool took = false;
  size_t at = 0;
  while (at < text.size()) {
    const size_t end = std::min(text.find('\n', at), text.size());
    const std::string line = text.substr(at, end - at);
    const std::string with_end = text.substr(at, end + 1 - at);
    at = end + 1;
    bool mine = false;
    if (q2) {
      if (std::pair<std::string, std::string> kv; gc::q2_info_read(line, kv)) {
        s.q2_info.push_back(std::move(kv));
        mine = true;
      } else if (s.source == gc::SheetSource::q2_match) {
        mine = gc::q2_match_listing_read(s.sheet, line);
      }
    } else if (s.source == gc::SheetSource::qw_match) {
      mine = gc::qw_match_listing_read(s.sheet, line);
    }
    took = took || mine;
    if (!mine) keep += with_end;
  }
  return took;
}

void remote_sheet_repo_step(RemoteSheet& s, double now_s) {
  namespace sh = ge::shooter;
  if (s.map_repo_told != s.repo_asked) {  // another server, or none: the last one's forgotten
    s.repo_index = {};
    s.repo_asked.clear();
    if (!s.repo_maps.empty()) {
      s.repo_maps.clear();
      s.sheet.revision++;
    }
  }
  if (!s.open || s.map_repo_told.empty()) return;
  if (s.repo_asked.empty()) {
    s.repo_asked = s.map_repo_told;  // asked once, whatever comes of it
    std::string folder;
    std::vector<sh::MapRepo> repos;
    if (!sh::read_map_repo_told(s.map_repo_told, &folder, &repos)) return;
    sh::map_repo_index_start(s.repo_index, std::move(repos), std::move(folder), {}, now_s);
  }
  if (s.repo_index.state == sh::MapRepoState::running &&
      sh::map_repo_index_step(s.repo_index, now_s) && !s.repo_index.names.empty()) {
    s.repo_maps = s.repo_index.names;
    s.sheet.revision++;  // the page is filled again with them
  }
}

void remote_sheet_step(Remote& r, std::vector<client::DemoPrint>& prints, double now_s) {
  RemoteSheet& s = r.sheet;
  remote_sheet_repo_step(s, now_s);
  if (!s.open) return;
  // The sheet as asked: a whole one, never the empty one offered before the window asked.
  const gs::SettingsSheet* sent = ours_sent(r);
  if (s.source == gc::SheetSource::ours && !s.local && sent != nullptr &&
      sent->revision != s.ours_seen && sent->whole && !sent->asked) {
    s.ours_seen = sent->revision;
    s.sheet = *sent;
  }
  if (s.source == gc::SheetSource::qw_plain || s.source == gc::SheetSource::qw_match) {
    read_qw_info(r);  // the info changes as the server's settings do
  }
  if (s.ask_at >= 0 && now_s >= s.ask_at) {
    s.ask_at = -1;
    ask_listings(r, now_s);
  }
  if (s.listen_until < 0 || now_s > s.listen_until) return;
  const bool q2 = r.joined != nullptr && !by_info(r);  // its info lines read as Quake II's
  const size_t info_before = s.q2_info.size();
  for (client::DemoPrint& p : prints) {
    std::string keep;
    if (remote_sheet_take_print(s, q2, p.text, keep)) p.text = keep;
  }
  std::erase_if(prints, [](const client::DemoPrint& p) { return p.text.empty(); });
  if (q2 && s.q2_info.size() != info_before) {
    s.source = gc::q2_sheet_source(s.q2_info);
    const gs::SettingsSheet before = s.sheet;
    gc::q2_sheet_from_info(s.sheet, s.q2_info);
    for (gs::SheetRow& row : s.sheet.rows)
      if (row.value.empty())
        if (const gs::SheetRow* was = gs::sheet_find(before, row.name)) row.value = was->value;
    if (s.source == gc::SheetSource::q2_match && !s.q2_match_asked) {
      s.q2_match_asked = true;
      say(r, "settings");
      s.listen_until = now_s + kListenSeconds;
    }
  }
}

}  // namespace shooters_edge::net
