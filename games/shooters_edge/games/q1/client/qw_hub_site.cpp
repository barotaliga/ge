// QuakeWorld Hub asked for matches (qw_hub_site.hpp).
//
// ge:summary The hub's page read for its way in, search words as its question, its matches read
// ge:keywords quakeworld-hub hub-archive hub-question search-words filter columns
// ge:skill replay shooter
// ge:test tests/shooters_edge_qw_hub_site_test.cpp
#include "shooters_edge/games/q1/client/qw_hub_site.hpp"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <cstdio>
#include <optional>

#include "core/json_read.hpp"
#include "core/search_words.hpp"
#include "net/http_fetch.hpp"
#include "replay/library_dates.hpp"

namespace shooters_edge::client {

namespace gr = ge::replay;

namespace {

constexpr size_t kMostScripts = 24;  // of the page's, looked through for the way in
constexpr const char* kNoWay = "its page does not say how its matches are asked for";

// What stands in quotes after `name` and a colon; "" when it is not there. The quotes are the
// script's own, of any of the three kinds.
std::string said_in(std::string_view script, std::string_view name) {
  for (size_t at = script.find(name); at != std::string_view::npos;
       at = script.find(name, at + name.size())) {
    size_t i = at + name.size();
    while (i < script.size() && (script[i] == ' ' || script[i] == ':')) i++;
    if (i == at + name.size() || i >= script.size()) continue;
    const char quote = script[i];
    if (quote != '`' && quote != '"' && quote != '\'') continue;
    const size_t end = script.find(quote, i + 1);
    if (end != std::string_view::npos) return std::string(script.substr(i + 1, end - i - 1));
  }
  return {};
}

// The scripts of its own a page names, each once. One of another site is none of the hub's.
std::vector<std::string> scripts_of(std::string_view page) {
  std::vector<std::string> out;
  for (const std::string_view mark : {"src=\"", "href=\""})
    for (size_t at = page.find(mark); at != std::string_view::npos; at = page.find(mark, at + 1)) {
      const size_t from = at + mark.size(), end = page.find('"', from);
      if (end == std::string_view::npos) break;
      const std::string name(page.substr(from, end - from));
      if (name.ends_with(".js") && name.starts_with("/") && !name.starts_with("//") &&
          std::ranges::find(out, name) == out.end())
        out.push_back(name);
    }
  return out;
}

bool web_address(std::string_view s) {
  return s.starts_with("https://") && s.find_first_of(" \r\n\"") == std::string_view::npos;
}

// A word as a value inside one of the question's conditions. The quote and the backslash are the
// question's own signs, and the star and the percent its any-text.
std::string as_value(std::string_view word) {
  std::string out = "\"";
  for (const char c : word)
    if (c != '"' && c != '\\' && c != '*' && c != '%') out += c;
  return out + '"';
}
std::string holds(std::string_view column, const std::string& word) {
  return std::string(column) + ".ilike.\"*" + word.substr(1, word.size() - 2) + "*\"";
}
std::string plays(const std::string& word) { return "players_fts.plfts(simple)." + word; }
std::string of_team(const std::string& word) { return "team_names.cs.{" + word + "}"; }

std::string day_text(int64_t day) {
  const std::chrono::year_month_day d{std::chrono::sys_days{std::chrono::days{day}}};
  char text[32];
  std::snprintf(text, sizeof text, "%04d-%02u-%02u", static_cast<int>(d.year()),
                static_cast<unsigned>(d.month()), static_cast<unsigned>(d.day()));
  return text;
}

// A day wider at each end: the hub's clock is UTC, the player's his own.
std::string on_days(const gr::AskedDate& d) {
  if (d.month != 0 || d.from > d.to) return {};
  std::string out;
  constexpr int64_t kFirst = 0, kLast = int64_t{365} * 200;
  if (d.from > kFirst) out = "timestamp.gte." + day_text(d.from - 1);
  if (d.to < kLast) out += (out.empty() ? "" : ",") + ("timestamp.lt." + day_text(d.to + 1));
  return out;
}

// One word's condition; "" when the hub can not tell.
std::string condition(const ge::core::SearchWord& w, int64_t today) {
  const std::string value = as_value(w.text);
  if (value.size() == 2) return {};
  if (w.place == "map" || w.place == "title") return holds("map", value);
  if (w.place == "mode") return "mode.eq." + value;
  if (w.place == "player") return plays(value);
  if (w.place == "team") return of_team(value);
  if (w.place == "server") return holds("server_hostname", value);
  if (w.place == "event") return holds("matchtag", value);
  const std::optional<gr::AskedDate> date =
      w.place.empty() || w.place == "date" ? gr::read_date(w.text, today) : std::nullopt;
  const std::string days = date ? on_days(*date) : std::string();
  if (w.place == "date") return days.empty() ? "" : "and(" + days + ")";
  if (!w.place.empty()) return {};  // a score or a mark: the search's alone
  std::string any = holds("map", value) + ",mode.eq." + value + "," + of_team(value) + "," +
                    plays(value) + "," + holds("matchtag", value) + "," +
                    holds("server_hostname", value);
  if (!days.empty()) any += ",and(" + days + ")";
  return any;
}

bool versus(const ge::core::SearchWord& w) {
  return !w.leave_out && !w.quoted && w.place.empty() &&
         (w.text == "vs" || w.text == "v" || w.text == "vs.");
}
bool side(const ge::core::SearchWord& w) {
  return !w.leave_out && w.place.empty() && !w.text.empty();
}

int64_t seconds_of(const std::string& text) {
  int y = 0;
  unsigned mo = 0, d = 0, h = 0, mi = 0, s = 0;
  if (std::sscanf(text.c_str(), "%4d-%2u-%2uT%2u:%2u:%2u", &y, &mo, &d, &h, &mi, &s) != 6) return 0;
  const std::chrono::year_month_day day{std::chrono::year{y}, std::chrono::month{mo},
                                        std::chrono::day{d}};
  if (!day.ok()) return 0;
  return std::chrono::duration_cast<std::chrono::seconds>(
             std::chrono::sys_days{day}.time_since_epoch())
             .count() +
         int64_t{h} * 3600 + int64_t{mi} * 60 + int64_t{s};
}

bool digest(std::string_view s) {
  return s.size() == 64 && s.find_first_not_of("0123456789abcdef") == std::string_view::npos;
}

// The name a server gave the recording, off the address it lay at.
std::string name_off(std::string_view url) {
  std::string out(url.substr(std::min(url.size(), url.rfind('/') + 1)));
  for (size_t i = 0; i + 2 < out.size(); i++) {
    unsigned byte = 0;
    if (out[i] != '%') continue;
    const auto read = std::from_chars(out.data() + i + 1, out.data() + i + 3, byte, 16);
    if (read.ptr == out.data() + i + 3) out.replace(i, 3, 1, static_cast<char>(byte));
  }
  return out;
}

}  // namespace

bool read_hub_way(const gr::SiteGet& get, HubWay& out, std::string& why) {
  const std::string site(kHubPage);
  std::string page;
  if (!get(site + "/games/", {}, page, why)) return false;
  std::vector<std::string> scripts = scripts_of(page);
  if (scripts.size() > kMostScripts) scripts.resize(kMostScripts);
  // The one that has said it so far is named after what the page's parts share: asked first.
  std::ranges::stable_partition(
      scripts, [](const std::string& s) { return s.find("hooks") != std::string::npos; });
  for (const std::string& s : scripts) {
    std::string text;
    if (!get(site + s, {}, text, why)) return false;
    out = {said_in(text, "supabaseUrl"), said_in(text, "supabaseAnonKey"),
           said_in(text, "demosCloudfrontUrl")};
    if (web_address(out.asked_at) && web_address(out.demos) && !out.key.empty() &&
        out.key.find_first_of("\r\n") == std::string::npos)
      return true;
  }
  why = kNoWay;
  return false;
}

std::string hub_question(const HubWay& way, std::string_view typed, int64_t today) {
  const std::vector<ge::core::SearchWord> words = ge::core::read_search_words(typed);
  std::string asked;
  const auto ask = [&asked](const std::string& any) {
    if (!any.empty()) asked += "&or=" + ge::net::url_escape("(" + any + ")");
  };
  for (size_t i = 0; i < words.size(); i++) {
    if (words[i].leave_out) continue;
    if (i + 2 < words.size() && side(words[i]) && versus(words[i + 1]) && side(words[i + 2])) {
      const std::string a = as_value(words[i].text), b = as_value(words[i + 2].text);
      // Two teams, two players, or a team's name on one side and a player's on the other.
      const std::string pa = plays(a), pb = plays(b), ta = of_team(a), tb = of_team(b);
      std::string who = "team_names.cs.{";
      who.append(a).append(",").append(b).append("},and(");
      who.append(pa).append(",").append(pb).append("),and(");
      who.append(ta).append(",").append(pb).append("),and(");
      who.append(pa).append(",").append(tb).append(")");
      ask(who);
      i += 2;
      continue;
    }
    ask(condition(words[i], today));
  }
  if (asked.empty()) return {};
  return way.asked_at +
         "/rest/v1/v1_games?select=id,timestamp,mode,matchtag,map,teams,players,demo_sha256,"
         "server_hostname,demo_source_url&order=timestamp.desc&limit=" +
         std::to_string(kMostHubGames) + asked;
}

bool read_hub_games(std::string_view body, const HubWay& way, std::vector<gr::SiteRecording>& out,
                    std::string& why) {
  ge::core::FlatJson j;
  std::string error;
  if (!body.starts_with('[') ||
      !ge::core::read_flat("{\"g\":" + std::string(body) + "}", j, error, true)) {
    why = "its answer is no list of matches";
    return false;
  }
  const auto text = [&j](const std::string& at) {
    const auto v = j.find(at);
    return v != j.end() && v->second.kind != ge::core::JsonValue::Kind::null ? v->second.text
                                                                             : std::string();
  };
  const auto figure = [&j](const std::string& at) {
    const auto v = j.find(at);
    return v != j.end() && v->second.kind == ge::core::JsonValue::Kind::number
               ? static_cast<int32_t>(std::clamp(v->second.number, -1e6, 1e6))
               : gr::kNoFigure;
  };
  for (size_t i = 0; j.contains("g." + std::to_string(i) + ".id"); i++) {
    const std::string g = "g." + std::to_string(i) + ".", sha = text(g + "demo_sha256");
    const std::string id = text(g + "id");
    if (!digest(sha) || id.find_first_not_of("0123456789") != std::string::npos) continue;
    gr::SiteRecording r;
    gr::RecordingFacts& f = r.facts;
    f.path = std::string(kHubPage) + "/games/?gameId=" + id;
    f.map = text(g + "map");
    f.mode = text(g + "mode");
    f.server = text(g + "server_hostname");
    f.event = text(g + "matchtag");
    f.start_s = f.written_s = seconds_of(text(g + "timestamp"));
    for (size_t k = 0; j.contains(g + "teams." + std::to_string(k) + ".name"); k++) {
      const std::string t = g + "teams." + std::to_string(k) + ".";
      f.teams.push_back({text(t + "name"), figure(t + "frags")});
    }
    f.teamplay = f.teams.size() > 1;
    for (size_t k = 0; j.contains(g + "players." + std::to_string(k) + ".name"); k++) {
      const std::string p = g + "players." + std::to_string(k) + ".";
      gr::RecordedPlayer one;
      one.name = text(p + "name");
      one.team = text(p + "team");
      one.score = figure(p + "frags");
      one.ping = figure(p + "ping");
      one.top = static_cast<uint8_t>(std::clamp(figure(p + "color.0"), 0, 15));
      one.bottom = static_cast<uint8_t>(std::clamp(figure(p + "color.1"), 0, 15));
      f.players.push_back(std::move(one));
    }
    std::string name = gr::file_name_of(name_off(text(g + "demo_source_url")));
    if (!name.ends_with(".mvd")) name = id + ".mvd";
    f.name = name + ".gz";
    r.folder = gr::file_name_of(f.start_s != 0 ? day_text(f.start_s / 86400).substr(0, 7) : "");
    r.url = way.demos + "/" + sha.substr(0, 3) + "/" + sha + ".mvd.gz";
    out.push_back(std::move(r));
  }
  return true;
}

bool find_at_hub(const gr::SiteGet& get, std::string_view words, int64_t today,
                 std::vector<gr::SiteRecording>& out, std::string& why) {
  // Words it can not be asked with cost it no request.
  if (hub_question({}, words, today).empty()) return true;
  HubWay way;
  if (!read_hub_way(get, way, why)) return false;
  std::string body;
  return get(hub_question(way, words, today), {{"apikey", way.key}}, body, why) &&
         read_hub_games(body, way, out, why);
}

}  // namespace shooters_edge::client
