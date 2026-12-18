// The relays' recordings, defined: the words, the lists read and kept, the Demos page's section and
// the fetch behind `/relay-demo` (relay_demos.hpp).
//
// ge:summary The relays' recordings defined: lists read, rows sorted, the section, the fetch page
// ge:keywords hub relay-demos demo_filenames list fetch relay-demo page section
// ge:skill net
// ge:test tests/hub_relay_demos_test.cpp
#include "hub/relay_demos.hpp"

#include <algorithm>
#include <cstdlib>
#include <optional>

#include "core/inflate.hpp"
#include "core/json_write.hpp"
#include "hub/api.hpp"
#include "hub/page_parts.hpp"
#include "hub/pages.hpp"
#include "hub/spec.hpp"

namespace ge::hub {

namespace gn = ge::net;

namespace {

constexpr size_t kMostName = 200;
constexpr size_t kMostFetches = 64;  // recordings' fetches remembered (the oldest ended dropped)

std::string lower(std::string_view s) {
  std::string out(s);
  for (char& c : out)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return out;
}

bool contains(std::string_view hay, std::string_view needle) {
  return needle.empty() || lower(hay).find(lower(needle)) != std::string::npos;
}

// host:port with a port in range and a host of plain characters.
bool relay_word_ok(std::string_view w) {
  const size_t colon = w.rfind(':');
  if (colon == std::string_view::npos || colon == 0 || colon + 1 >= w.size()) return false;
  int port = 0;
  for (const char c : w.substr(colon + 1)) {
    if (c < '0' || c > '9' || port > 65535) return false;
    port = port * 10 + (c - '0');
  }
  if (port < 1 || port > 65535) return false;
  return std::all_of(w.begin(), w.begin() + static_cast<std::ptrdiff_t>(colon), [](char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' ||
           c == '-' || c == '_' || c == '[' || c == ']' || c == ':';
  });
}

DemoRelay* add_relay(RelayDemos& r, const std::string& at, bool browsed, int64_t now_us) {
  for (DemoRelay& d : r.relays)
    if (d.at == at) return &d;
  if (r.relays.size() >= r.config.most_relays) return nullptr;
  DemoRelay d;
  d.at = at;
  d.browsed = browsed;
  d.next_us = now_us;
  r.relays.push_back(std::move(d));
  return &r.relays.back();
}

void sort_rows(RelayDemos& r) {
  r.rows.clear();
  for (const DemoRelay& d : r.relays) r.rows.insert(r.rows.end(), d.rows.begin(), d.rows.end());
  std::stable_sort(r.rows.begin(), r.rows.end(), [](const RelayDemoRow& a, const RelayDemoRow& b) {
    if (a.time_s != b.time_s) return a.time_s > b.time_s;
    if (a.place != b.place) return a.place < b.place;
    if (a.relay != b.relay) return a.relay < b.relay;
    return a.name < b.name;
  });
}

gn::HttpOptions options(const RelayDemosConfig& c, size_t most) {
  gn::HttpOptions o;
  o.most_bytes = most;
  o.stall_s = c.stall_s;
  o.user_agent = "ge-hub";
  return o;
}

void start_list(DemoRelay& d, const RelayDemosConfig& c, int asking, int64_t now_us) {
  d.asking = asking;
  gn::http_start(d.fetch,
                 "http://" + d.at + (asking == 1 ? "/demo_filenames" : "/demo_filenames.txt"),
                 options(c, c.most_list), static_cast<double>(now_us) / 1e6);
}

std::string fetch_failure(const gn::HttpFetch& f) {
  if (f.state == gn::HttpState::failed) return f.error;
  return gn::http_status_text(f.status);
}

const RelayDemoRow* listed(const RelayDemos& r, std::string_view relay, std::string_view name) {
  for (const DemoRelay& d : r.relays) {
    if (d.at != relay) continue;
    for (const RelayDemoRow& row : d.rows)
      if (row.name == name) return &row;
  }
  return nullptr;
}

std::string relay_demo_path(const RelayDemoRow& row) {
  return "/relay-demo?at=" + gn::url_escape(row.relay) + "&amp;name=" + gn::url_escape(row.name);
}

// A recording fetched: unpacked when it came gzipped, packed by the game, kept in the archive.
void finish(RelayDemoFetch& f, const HubSpec& spec, Archive* archive, int64_t now_us,
            int64_t unix_s) {
  f.ended_us = now_us;
  f.state = RelayFetchState::failed;
  if (f.fetch.state == gn::HttpState::failed || f.fetch.status != 200) {
    f.error = "the relay answered " + fetch_failure(f.fetch);
    return;
  }
  std::vector<uint8_t> bytes = std::move(f.fetch.body);
  const bool gzipped = lower(f.name).ends_with(".gz") || f.fetch.encoding == "gzip";
  gn::http_cancel(f.fetch);
  if (gzipped) {
    std::optional<std::vector<uint8_t>> plain = core::inflate_gzip(bytes);
    if (!plain) {
      f.error = "its gzip does not unpack";
      return;
    }
    bytes = std::move(*plain);
  }
  std::string name = f.name;
  if (lower(name).ends_with(".gz")) name.resize(name.size() - 3);
  std::vector<uint8_t> packed;
  if (!spec.demo_pack || !spec.demo_pack(name, bytes, packed, f.error)) {
    if (f.error.empty()) f.error = "this hub does not read the game's recordings";
    return;
  }
  if (archive == nullptr || archive->dir.empty()) {
    f.error = "this hub keeps no archive to keep it in";
    return;
  }
  DemoRow row;
  if (archive_add(*archive, packed, unix_s, {std::string(kRelayTag)}, f.error, &row) ==
      AddResult::refused)
    return;
  f.sha = row.sha;
  f.error.clear();
  f.state = RelayFetchState::done;
}

std::string kb(int64_t bytes) { return std::to_string((bytes + 512) / 1024); }

Answer page(const HubSpec& spec, int code, const std::string& title, const std::string& body,
            int refresh_s) {
  return html(code,
              head(spec, title, false, refresh_s) + nav(spec, "Demos") + "<main><h2>" +
                  html_escape(title) + "</h2>" + body + "</main>" + foot(),
              0);
}

}  // namespace

bool relay_demo_words(std::string_view words, RelayDemosConfig& out, std::string& error) {
  out.relays.clear();
  out.browsed = false;
  size_t at = 0;
  while (at < words.size()) {
    size_t end = words.find_first_of(" ,\t", at);
    if (end == std::string_view::npos) end = words.size();
    const std::string w(words.substr(at, end - at));
    at = end + 1;
    if (w.empty()) continue;
    if (w == "browsed") {
      out.browsed = true;
      continue;
    }
    if (!relay_word_ok(w)) {
      error = "hub_demo_relays: '" + w +
              "' is not a relay's host:port or the word browsed; next: write "
              "relay.example.org:28000, or browsed for the relays the browsed servers name";
      return false;
    }
    if (std::find(out.relays.begin(), out.relays.end(), w) == out.relays.end())
      out.relays.push_back(w);
  }
  if (out.relays.size() > out.most_relays) {
    error = "hub_demo_relays: " + std::to_string(out.relays.size()) + " relays named, at most " +
            std::to_string(out.most_relays) + "; next: name fewer";
    return false;
  }
  return true;
}

bool relay_demo_name_ok(std::string_view name, const std::vector<std::string>& endings) {
  if (name.empty() || name.size() > kMostName || name.front() == '.') return false;
  for (const char c : name)
    if (c == '/' || c == '\\' || static_cast<unsigned char>(c) < 0x20 || c == 0x7f) return false;
  std::string n = lower(name);
  if (n.ends_with(".gz")) n.resize(n.size() - 3);
  return std::any_of(endings.begin(), endings.end(), [&](const std::string& e) {
    return !e.empty() && n.size() > e.size() && n.ends_with(lower(e));
  });
}

std::vector<std::string> relay_demo_list(std::string_view body,
                                         const std::vector<std::string>& endings, size_t most) {
  std::vector<std::string> out;
  size_t at = 0;
  while (at < body.size() && out.size() < most) {
    size_t end = body.find('\n', at);
    if (end == std::string_view::npos) end = body.size();
    std::string_view line = body.substr(at, end - at);
    at = end + 1;
    while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t'))
      line.remove_suffix(1);
    while (!line.empty() && (line.front() == ' ' || line.front() == '\t')) line.remove_prefix(1);
    const size_t space = line.find_last_of(" \t");
    if (space != std::string_view::npos) line = line.substr(space + 1);  // `<hash> <name>`
    if (relay_demo_name_ok(line, endings)) out.emplace_back(line);
  }
  return out;
}

void relay_demos_init(RelayDemos& r, const RelayDemosConfig& config,
                      const std::vector<std::string>& endings, int64_t now_us) {
  r = {};
  r.config = config;
  r.endings = endings;
  for (const std::string& at : config.relays) add_relay(r, at, false, now_us);
  r.on = !config.relays.empty() || config.browsed;
}

void relay_demos_learn(RelayDemos& r, const Poller& p) {
  if (!r.on || !r.config.browsed) return;
  for (const HubNode& n : p.nodes) {
    if (!n.browsed) continue;
    for (const gn::ServerRelay& relay : n.relays) {
      if (relay.at.port == 0) continue;
      add_relay(r, gn::to_string(relay.at), true, 0);
    }
  }
}

void relay_demos_take(RelayDemos& r, size_t index, std::string_view body, const HubSpec& spec) {
  if (index >= r.relays.size()) return;
  DemoRelay& d = r.relays[index];
  d.rows.clear();
  int place = 0;
  for (std::string& name : relay_demo_list(body, r.endings, r.config.most_names)) {
    RelayDemoRow row;
    row.relay = d.at;
    row.place = place++;
    row.name = std::move(name);
    RelayDemoRow read = row;
    if (spec.relay_demo && spec.relay_demo(row.name, read)) {
      row.mode = std::move(read.mode);
      row.map = std::move(read.map);
      row.sides = std::move(read.sides);
      row.time_s = read.time_s;
    }
    d.rows.push_back(std::move(row));
  }
  d.read = true;
  d.error.clear();
  sort_rows(r);
}

void relay_demos_update(RelayDemos& r, const HubSpec& spec, Archive* archive, int64_t now_us,
                        int64_t unix_s) {
  if (!r.on) return;
  const double now_s = static_cast<double>(now_us) / 1e6;
  for (size_t i = 0; i < r.relays.size(); i++) {
    DemoRelay& d = r.relays[i];
    if (d.asking == 0) {
      if (now_us >= d.next_us) start_list(d, r.config, 1, now_us);
      continue;
    }
    if (!gn::http_step(d.fetch, now_s)) continue;
    if (d.fetch.state == gn::HttpState::done && d.fetch.status == 200) {
      const std::string body(d.fetch.body.begin(), d.fetch.body.end());
      gn::http_cancel(d.fetch);
      d.asking = 0;
      d.next_us = now_us + r.config.every_us;
      relay_demos_take(r, i, body, spec);
      continue;
    }
    const std::string why = fetch_failure(d.fetch);
    gn::http_cancel(d.fetch);
    if (d.asking == 1) {  // the list's other name, at once
      d.error = "demo_filenames: " + why;
      start_list(d, r.config, 2, now_us);
      continue;
    }
    d.error += "; demo_filenames.txt: " + why;
    d.asking = 0;
    d.next_us = now_us + r.config.every_us;
  }
  for (RelayDemoFetch& f : r.fetches) {
    if (f.state != RelayFetchState::going || !gn::http_step(f.fetch, now_s)) continue;
    finish(f, spec, archive, now_us, unix_s);
  }
  if (r.fetches.size() > kMostFetches) {  // the oldest ended one goes
    auto oldest = r.fetches.end();
    for (auto it = r.fetches.begin(); it != r.fetches.end(); ++it)
      if (it->state != RelayFetchState::going &&
          (oldest == r.fetches.end() || it->ended_us < oldest->ended_us))
        oldest = it;
    if (oldest != r.fetches.end()) r.fetches.erase(oldest);
  }
}

std::vector<const RelayDemoRow*> relay_demos_find(const RelayDemos& r, const DemoQuery& q,
                                                  size_t most) {
  std::vector<const RelayDemoRow*> out;
  for (const RelayDemoRow& row : r.rows) {
    if (out.size() >= most) break;
    if (!q.mode.empty() && row.mode != q.mode) continue;
    if (!q.map.empty() && !contains(row.map, q.map) && !contains(row.name, q.map)) continue;
    if (!q.player.empty()) {
      bool hit = contains(row.name, q.player);
      for (const std::string& s : row.sides) hit = hit || contains(s, q.player);
      if (!hit) continue;
    }
    out.push_back(&row);
  }
  return out;
}

void relay_demos_api(const RelayDemos& r, std::string_view target, Answer& demos) {
  using ge::core::json_arr;
  using ge::core::json_num;
  using ge::core::json_obj;
  using ge::core::json_str;
  if (!r.on || demos.code != 200 || demos.body.empty() || demos.body.back() != '}') return;
  const DemoQuery q = demo_query(target);
  std::vector<std::string> rows;
  if (q.page == 1) {
    for (const RelayDemoRow* row : relay_demos_find(r, q, static_cast<size_t>(q.per))) {
      std::vector<std::string> sides;
      sides.reserve(row->sides.size());
      for (const std::string& side : row->sides) sides.push_back(json_str(plain_text(side)));
      const std::string name = gn::url_escape(row->name);
      std::string watch = "/relay-demo?at=";
      watch += gn::url_escape(row->relay);
      watch += "&name=";
      watch += name;
      rows.push_back(json_obj({{"relay", json_str(row->relay)},
                               {"name", json_str(plain_text(row->name))},
                               {"mode", json_str(plain_text(row->mode))},
                               {"map", json_str(plain_text(row->map))},
                               {"sides", json_arr(sides)},
                               {"time", json_num(row->time_s)},
                               {"watch", json_str(watch)},
                               {"file", json_str("http://" + row->relay + "/demos/" + name)}}));
    }
  }
  size_t read = 0;
  for (const DemoRelay& d : r.relays) read += d.read ? 1 : 0;
  demos.body.pop_back();
  demos.body += ",\"relay_demos\":" + json_arr(rows) +
                ",\"relay_total\":" + json_num(static_cast<long long>(r.rows.size())) +
                ",\"relays_read\":" + json_num(static_cast<long long>(read)) + "}";
}

std::string relay_demos_html(const RelayDemos& r, const HubSpec& spec, const DemoQuery& q) {
  if (!r.on) return "";
  size_t read = 0;
  for (const DemoRelay& d : r.relays) read += d.read ? 1 : 0;
  std::string h = "<h3>From the community's relays</h3>";
  h += "<p class=\"sum\">" + std::to_string(r.rows.size()) + " recordings on " +
       std::to_string(read) + " of " + std::to_string(r.relays.size()) + " relays</p>";
  if (read == 0) {
    h += "<p class=\"none\">The relays' lists are asked for when the hub starts and every few "
         "minutes; none has come in yet.</p>";
  } else {
    const std::vector<const RelayDemoRow*> rows = relay_demos_find(r, q);
    if (rows.empty()) {
      h += "<p class=\"none\">No recording matches.</p>";
    } else {
      h += "<table class=\"demos\"><tr><th>when</th><th>mode</th><th>" +
           html_escape(spec.map_word) + "</th><th>sides</th><th></th></tr>";
      for (const RelayDemoRow* row : rows) {
        std::string sides;
        for (size_t i = 0; i < row->sides.size(); i++)
          sides += (i ? " vs " : "") + html_escape(row->sides[i]);
        if (sides.empty()) sides = "<small>" + html_escape(row->name) + "</small>";
        h += "<tr><td>" + (row->time_s > 0 ? utc_text(row->time_s) : std::string("-")) +
             "<br><small>" + html_escape(row->relay) + "</small></td><td>" +
             html_escape(row->mode) + "</td><td>" + html_escape(row->map) + "</td><td>" + sides +
             "</td><td><div class=\"act\"><a class=\"btn watch\" href=\"" + relay_demo_path(*row) +
             "\">Watch</a><a class=\"small\" href=\"http://" + html_escape(row->relay) + "/demos/" +
             gn::url_escape(row->name) + "\">Download</a></div></td></tr>";
      }
      h += "</table>";
    }
  }
  std::string failed;
  for (const DemoRelay& d : r.relays)
    if (!d.error.empty())
      failed += "<li><code>" + html_escape(d.at) + "</code>: " + html_escape(d.error) + "</li>";
  if (!failed.empty())
    h += "<details><summary>Relays whose list did not come</summary><ul>" + failed +
         "</ul></details>";
  return h;
}

bool relay_demo_answer(RelayDemos& r, const HubSpec& spec, std::string_view target, int64_t now_us,
                       Answer& out) {
  if (target_path(target) != "/relay-demo") return false;
  const std::string at = query_param(target, "at"), name = query_param(target, "name");
  const RelayDemoRow* row = r.on ? listed(r, at, name) : nullptr;
  if (row == nullptr) {
    out = page(spec, 404, "No such recording",
               "<p class=\"none\">The hub lists no recording by that name at that relay. The "
               "relays' recordings are on <a href=\"/demos\">the Demos page</a>.</p>",
               0);
    return true;
  }
  RelayDemoFetch* f = nullptr;
  for (RelayDemoFetch& x : r.fetches)
    if (x.relay == at && x.name == name) f = &x;
  if (f != nullptr && f->state == RelayFetchState::failed &&
      now_us - f->ended_us > r.config.retry_us) {
    f->state = RelayFetchState::going;  // asked again: started again
    f->error.clear();
    gn::http_start(f->fetch, "http://" + at + "/demos/" + gn::url_escape(name),
                   options(r.config, r.config.most_bytes), static_cast<double>(now_us) / 1e6);
  }
  if (f == nullptr) {
    RelayDemoFetch x;
    x.relay = at;
    x.name = name;
    gn::http_start(x.fetch, "http://" + at + "/demos/" + gn::url_escape(name),
                   options(r.config, r.config.most_bytes), static_cast<double>(now_us) / 1e6);
    r.fetches.push_back(std::move(x));
    f = &r.fetches.back();
  }
  const std::string title = row->map.empty() ? row->name : row->map;
  if (f->state == RelayFetchState::done) {
    const std::string to = "/demo/" + f->sha;
    out = html(200,
               "<!doctype html><meta charset=\"utf-8\"><meta http-equiv=\"refresh\" "
               "content=\"0;url=" +
                   to + "\"><title>Watch</title><p><a href=\"" + to +
                   "\">Watch the recording</a></p>",
               0);
    return true;
  }
  if (f->state == RelayFetchState::failed) {
    out = page(spec, 502, title,
               "<p class=\"none\">The recording could not be fetched from the relay at <code>" +
                   html_escape(at) + "</code>: " + html_escape(f->error) +
                   ".</p><p class=\"act\"><a class=\"btn\" href=\"" + relay_demo_path(*row) +
                   "\">Try again</a></p>",
               0);
    return true;
  }
  std::string text = "<p class=\"sum\">Fetching it from the relay at <code>" + html_escape(at) +
                     "</code>: " + kb(static_cast<int64_t>(gn::http_received(f->fetch))) +
                     " kB so far";
  if (f->fetch.total > 0) text += " of " + kb(f->fetch.total) + " kB";
  text += ". It opens here by itself once it is in.</p>";
  out = page(spec, 200, title, text, 1);
  return true;
}

}  // namespace ge::hub
