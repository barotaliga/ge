// Demo metadata's JSON: every struct's members named once (`describe`), and the two that walk them,
// `Writer` and `Reader`.
//
// ge:summary Demo metadata's writer and reader: each object's members described once for both
// ge:keywords demo-metadata json describe writer reader unknown-members dates raw-name sources
// ge:skill replay
// ge:test tests/replay_metadata_test.cpp
#include "replay/metadata.hpp"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <type_traits>

namespace ge::replay::metadata {

namespace {

using core::JsonNode;
using Kind = JsonNode::Kind;

template <class F>
void describe(F& f, Generator& v) {
  f.must("name", v.name);
  f("version", v.version);
}
template <class F>
void describe(F& f, Weapon& v) {
  f("shots", v.shots);
  f("hits", v.hits);
  f("team_hits", v.team_hits);
  f("accuracy_pct", v.accuracy_pct);
  f("blast_hits", v.blast_hits);
  f("blast_hits_hurt", v.blast_hits_hurt);
  f("blast_pct", v.blast_pct);
  f("kills", v.kills);
  f("team_kills", v.team_kills);
  f("suicides", v.suicides);
  f("deaths", v.deaths);
  f("armed_kills", v.armed_kills);
  f("damage_given", v.damage_given);
  f("damage_team", v.damage_team);
  f("damage_self", v.damage_self);
  f("damage_raw_given", v.damage_raw_given);
  f("damage_raw_team", v.damage_raw_team);
  f("damage_raw_self", v.damage_raw_self);
  f("picked_up", v.picked_up);
  f("picked_up_new", v.picked_up_new);
  f("picked_up_map", v.picked_up_map);
  f("picked_up_map_new", v.picked_up_map_new);
  f("dropped", v.dropped);
  f("handed_over", v.handed_over);
  f("held_ms", v.held_ms);
}
template <class F>
void describe(F& f, Item& v) {
  f("taken", v.taken);
  f("held_ms", v.held_ms);
}
template <class F>
void describe(F& f, Stats& v) {
  f("kills", v.kills);
  f("spawn_kills", v.spawn_kills);
  f("team_kills", v.team_kills);
  f("suicides", v.suicides);
  f("world_deaths", v.world_deaths);
  f("spree_max", v.spree_max);
  f("quad_spree_max", v.quad_spree_max);
  f("damage_given", v.damage_given);
  f("damage_taken", v.damage_taken);
  f("damage_team", v.damage_team);
  f("damage_self", v.damage_self);
  f("damage_world", v.damage_world);
  f("damage_raw_given", v.damage_raw_given);
  f("damage_raw_taken", v.damage_raw_taken);
  f("damage_raw_team", v.damage_raw_team);
  f("damage_raw_self", v.damage_raw_self);
  f("damage_given_armed", v.damage_given_armed);
  f("damage_team_armed", v.damage_team_armed);
  f("speed_avg", v.speed_avg);
  f("speed_max", v.speed_max);
  f("ping_min_ms", v.ping_min_ms);
  f("ping_avg_ms", v.ping_avg_ms);
  f("ping_max_ms", v.ping_max_ms);
  f("control_ms", v.control_ms);
  f("captures", v.captures);
  f("flags_taken", v.flags_taken);
  f("flags_returned", v.flags_returned);
  f("flag_defends", v.flag_defends);
  f("carrier_defends", v.carrier_defends);
  f("flag_carriers_killed", v.flag_carriers_killed);
  f("flag_points", v.flag_points);
  f("weapons", v.weapons);
  f("items", v.items);
  f("awards", v.awards);
}
template <class F>
void describe(F& f, Stretch& v) {
  f.must("from_ms", v.from_ms);
  f.must("to_ms", v.to_ms);
  f.must("as", v.as);
  f("team", v.team);
  f("ping_ms", v.ping_ms);
  f("sources", v.sources);
}
template <class F>
void describe(F& f, Player& v) {
  f.must("id", v.id);
  f.must("name", v.name);
  f("raw_name", v.raw_name);
  f("names", v.names);
  f("bot", v.bot);
  f("account", v.account);
  f("country", v.country);
  f("colors", v.colors);
  f("present", v.present);
  f("sources", v.sources);
}
template <class F>
void describe(F& f, Team& v) {
  f.must("name", v.name);
  f("raw_name", v.raw_name);
  f("colors", v.colors);
  f("score", v.score);
  f("stats", v.stats);
  f("sources", v.sources);
}
template <class F>
void describe(F& f, MatchPlayer& v) {
  f.must("player", v.player);
  f("team", v.team);
  f("class", v.role);
  f("score", v.score);
  f("deaths", v.deaths);
  f("ping_ms", v.ping_ms);
  f("handicap_pct", v.handicap_pct);
  f("played_ms", v.played_ms);
  f("left", v.left);
  f("stats", v.stats);
  f("sources", v.sources);
}
template <class F>
void describe(F& f, Limits& v) {
  f("time_ms", v.time_ms);
  f("score", v.score);
  f("rounds", v.rounds);
}
template <class F>
void describe(F& f, Pause& v) {
  f.must("from_ms", v.from_ms);
  f.must("to_ms", v.to_ms);
}
template <class F>
void describe(F& f, Winner& v) {
  f("team", v.team);
  f("player", v.player);
}
template <class F>
void describe(F& f, Level& v) {
  f("skill", v.skill);
  f("monsters", v.monsters);
  f("monsters_total", v.monsters_total);
  f("secrets", v.secrets);
  f("secrets_total", v.secrets_total);
  f("objectives", v.objectives);
  f("objectives_total", v.objectives_total);
  f("treasure", v.treasure);
  f("treasure_total", v.treasure_total);
}
template <class F>
void describe(F& f, Round& v) {
  f("number", v.number);
  f("of", v.of);
  f("beat_ms", v.beat_ms);
}
template <class F>
void describe(F& f, Objective& v) {
  f.must("name", v.name);
  f("team", v.team);
  f("done", v.done);
  f("done_ms", v.done_ms);
}
template <class F>
void describe(F& f, Match& v) {
  f.must("map", v.map);
  f("map_title", v.map_title);
  f("mode", v.mode);
  f("mode_name", v.mode_name);
  f.date("start", v.start);
  f("start_ms", v.start_ms);
  f("end_ms", v.end_ms);
  f("intermission_ms", v.intermission_ms);
  f("duration_ms", v.duration_ms);
  f("cut_start", v.cut_start);
  f("cut_end", v.cut_end);
  f("end", v.end);
  f("limits", v.limits);
  f("overtimes", v.overtimes);
  f("round", v.round);
  f("objectives", v.objectives);
  f("pauses", v.pauses);
  f("teams", v.teams);
  f("players", v.players);
  f("winner", v.winner);
  f("level", v.level);
  f("sources", v.sources);
}
template <class F>
void describe(F& f, Mod& v) {
  f("id", v.id);
  f("name", v.name);
  f("version", v.version);
}
template <class F>
void describe(F& f, HowRecorded& v) {
  f("type", v.type);
  f("protocol", v.protocol);
  f("view", v.view);
  f("seen_by", v.seen_by);
  f("program", v.program);
  f("complete", v.complete);
  f("sources", v.sources);
}
template <class F>
void describe(F& f, Server& v) {
  f("name", v.name);
  f("raw_name", v.raw_name);
  f("address", v.address);
  f("program", v.program);
  f("settings", v.settings);
  f("sources", v.sources);
}
template <class F>
void describe(F& f, Event& v) {
  f("name", v.name);
  f("stage", v.stage);
  f("url", v.url);
}
template <class F>
void describe(F& f, Demo& v) {
  f("generator", v.generator);
  f.date("generated", v.generated);
  f.must("filename", v.filename);
  f("size", v.size);
  f("sha256", v.sha256);
  f.date("modified", v.modified);
  f("content_sha256", v.content_sha256);
  f("url", v.url);
  f.told("game", v.game);
  f("mod", v.mod);
  f("recording", v.recording);
  f("server", v.server);
  f.date("start", v.start);
  f("duration_ms", v.duration_ms);
  f("title", v.title);
  f("event", v.event);
  f("tags", v.tags);
  f("maps", v.maps);
  f("players", v.players);
  f("matches", v.matches);
  f("problems", v.problems);
  f("sources", v.sources);
}
// An index's own members, before its demos.
template <class F>
void describe(F& f, Metadata& v) {
  f("generator", v.generator);
  f.date("generated", v.generated);
  f("detail", v.detail);
  f("url", v.url);
}

template <class T>
concept Object = requires(T& v) { v.more; };
template <class T>
struct IsNamed : std::false_type {};
template <class T>
struct IsNamed<Named<T>> : std::true_type {};

JsonNode of_whole(int64_t v) {
  JsonNode n;
  n.kind = Kind::number;
  n.text = std::to_string(v);
  return n;
}

struct Writer {
  JsonNode& into;

  void put(std::string_view key, JsonNode v) {
    into.members.push_back({std::string(key), std::move(v)});
  }

  static JsonNode node(int64_t v) { return of_whole(v); }
  static JsonNode node(double v) { return std::isfinite(v) ? JsonNode::of_number(v) : JsonNode{}; }
  static JsonNode node(bool v) {
    JsonNode n;
    n.kind = Kind::boolean;
    n.boolean = v;
    return n;
  }
  static JsonNode node(const std::string& v) { return JsonNode::of_string(v); }
  static JsonNode node(const std::variant<int64_t, std::string>& v) {
    return std::visit([](const auto& x) { return node(x); }, v);
  }
  template <class T>
  static JsonNode node(const std::vector<T>& v) {
    JsonNode n;
    n.kind = Kind::array;
    n.items.reserve(v.size());
    for (const T& x : v) n.items.push_back(node(x));
    return n;
  }
  template <class T>
  static JsonNode node(const Named<T>& v) {
    JsonNode n;
    n.kind = Kind::object;
    n.members.reserve(v.size());
    for (const auto& [key, x] : v) n.members.push_back({key, node(x)});
    return n;
  }
  template <Object T>
  static JsonNode node(const T& v) {
    JsonNode n;
    n.kind = Kind::object;
    Writer w{n};
    describe(w, const_cast<T&>(v));  // the description is the reader's too; this half only reads
    for (const core::JsonMember& m : v.more) n.members.push_back(m);
    return n;
  }

  template <class T>
  void must(std::string_view key, const T& v) {
    put(key, node(v));
  }
  void told(std::string_view key, const Text& v) { put(key, v ? node(*v) : JsonNode{}); }
  void date(std::string_view key, const Text& v) { (*this)(key, v); }
  template <class T>
  void operator()(std::string_view key, const std::optional<T>& v) {
    if (v) put(key, node(*v));
  }
  template <class T>
  void operator()(std::string_view key, const Named<T>& v) {
    if (!v.empty()) put(key, node(v));
  }
};

struct Reader {
  const JsonNode& from;
  std::string& at;     // the path to `from`, for an error
  std::string& error;  // the first
  std::vector<std::string_view> known;

  static bool fail(const std::string& at, std::string& error, std::string_view what) {
    if (error.empty()) error = at + ": " + std::string(what);
    return false;
  }

  bool get(const JsonNode& n, int64_t& v) {
    if (n.kind != Kind::number) return fail(at, error, "not a number");
    const char* end = n.text.data() + n.text.size();
    const auto [p, ec] = std::from_chars(n.text.data(), end, v);
    if (ec == std::errc() && p == end) return true;
    const double d = n.number();  // 12.0 and 1.2e1 are 12 too
    if (d != std::floor(d) || std::abs(d) > 9e15) return fail(at, error, "not a whole number");
    v = static_cast<int64_t>(d);
    return true;
  }
  bool get(const JsonNode& n, double& v) {
    if (n.kind != Kind::number) return fail(at, error, "not a number");
    v = n.number();
    return std::isfinite(v) || fail(at, error, "too large a number");
  }
  bool get(const JsonNode& n, bool& v) {
    if (n.kind != Kind::boolean) return fail(at, error, "not true or false");
    v = n.boolean;
    return true;
  }
  bool get(const JsonNode& n, std::string& v) {
    if (n.kind != Kind::string) return fail(at, error, "not a text");
    v = n.text;
    return true;
  }
  bool get(const JsonNode& n, std::variant<int64_t, std::string>& v) {
    if (n.kind == Kind::string) {
      v = n.text;
      return true;
    }
    int64_t w = 0;
    if (!get(n, w)) return false;
    v = w;
    return true;
  }
  template <class T>
  bool get(const JsonNode& n, std::vector<T>& v) {
    if (n.kind != Kind::array) return fail(at, error, "not a list");
    v.resize(n.items.size());
    const size_t here = at.size();
    for (size_t i = 0; i < n.items.size(); i++) {
      at += "[" + std::to_string(i) + "]";
      if (!get(n.items[i], v[i])) return false;
      at.resize(here);
    }
    return true;
  }
  template <class T>
  bool get(const JsonNode& n, Named<T>& v) {
    if (n.kind != Kind::object) return fail(at, error, "not an object");
    const size_t here = at.size();
    for (const core::JsonMember& m : n.members) {
      if (m.value.kind == Kind::null) continue;
      at += "." + m.key;
      T one{};
      if (!get(m.value, one)) return false;
      v.emplace_back(m.key, std::move(one));
      at.resize(here);
    }
    return true;
  }
  template <Object T>
  bool get(const JsonNode& n, T& v) {
    if (n.kind != Kind::object) return fail(at, error, "not an object");
    Reader r{n, at, error, {}};
    describe(r, v);
    if (!error.empty()) return false;
    r.rest(v.more);
    return true;
  }
  void rest(More& more) const {
    for (const core::JsonMember& m : from.members)
      if (std::find(known.begin(), known.end(), m.key) == known.end()) more.push_back(m);
  }

  // The member, null and missing alike being unknown.
  const JsonNode* member(std::string_view key) {
    known.push_back(key);
    if (!error.empty()) return nullptr;
    const JsonNode* n = from.find(key);
    return n && n->kind != Kind::null ? n : nullptr;
  }
  template <class T>
  void take(std::string_view key, const JsonNode& n, T& v) {
    const size_t here = at.size();
    if (!at.empty()) at += '.';
    at += key;
    if (get(n, v)) at.resize(here);
  }
  template <class T>
  void must(std::string_view key, T& v) {
    if (const JsonNode* n = member(key))
      take(key, *n, v);
    else if (error.empty())
      fail(at.empty() ? "the document" : at, error, "has no \"" + std::string(key) + "\"");
  }
  void told(std::string_view key, Text& v) {
    (*this)(key, v);
    if (error.empty() && from.find(key) == nullptr)
      fail(at.empty() ? "the document" : at, error, "has no \"" + std::string(key) + "\"");
  }
  void date(std::string_view key, Text& v) {
    (*this)(key, v);
    if (error.empty() && v && !is_date(*v))
      fail((at.empty() ? "" : at + ".") + std::string(key), error, "not a date: \"" + *v + "\"");
  }
  template <class T>
  void operator()(std::string_view key, std::optional<T>& v) {
    if (const JsonNode* n = member(key)) take(key, *n, v.emplace());
  }
  template <class T>
  void operator()(std::string_view key, Named<T>& v) {
    if (const JsonNode* n = member(key)) take(key, *n, v);
  }
};

int digits(std::string_view s, size_t at, size_t n) {
  if (at + n > s.size()) return -1;
  int v = 0;
  for (size_t i = at; i < at + n; i++) {
    if (s[i] < '0' || s[i] > '9') return -1;
    v = v * 10 + (s[i] - '0');
  }
  return v;
}

}  // namespace

const Player* Demo::player(int64_t id) const {
  if (!players) return nullptr;
  for (const Player& p : *players)
    if (p.id == id) return &p;
  return nullptr;
}

bool read_metadata(std::string_view text, Metadata& out, std::string& error, bool inside) {
  out = {};
  error.clear();
  JsonNode doc;
  if (!core::parse_json(text, doc, error)) {
    error = "not JSON: " + error;
    return false;
  }
  if (doc.kind != Kind::object) {
    error = "not a JSON object";
    return false;
  }
  const JsonNode* format = doc.find("format");
  const JsonNode* version = doc.find("version");
  if (!format || (format->text != kFormat && format->text != kIndexFormat)) {
    error =
        "not demo metadata: its \"format\" is neither \"demo-metadata\" nor "
        "\"demo-metadata-index\"";
    return false;
  }
  if (!version || !version->text.starts_with("1.")) {
    error = "demo metadata of a version this program does not know: " +
            (version && !version->text.empty() ? version->text : std::string("none given"));
    return false;
  }
  out.index = format->text == kIndexFormat;
  out.version = version->text;
  doc.erase("format");
  doc.erase("version");
  if (inside && !doc.find("filename")) {
    JsonNode none;
    none.kind = Kind::string;
    doc.members.push_back({"filename", std::move(none)});
  }
  std::string at;
  Reader r{doc, at, error, {}};
  if (!out.index) return r.get(doc, out.demos.emplace_back());
  describe(r, out);
  r.must("demos", out.demos);
  if (!error.empty()) return false;
  r.rest(out.more);
  for (size_t i = 0; i < out.demos.size(); i++)
    if (!filename_ok(out.demos[i].filename)) {
      error = "demos[" + std::to_string(i) + "].filename: not a path below the index: \"" +
              out.demos[i].filename + "\"";
      return false;
    }
  return true;
}

namespace {

JsonNode headed(std::string_view format) {
  JsonNode doc;
  doc.kind = Kind::object;
  doc.members.push_back({"format", JsonNode::of_string(std::string(format))});
  doc.members.push_back({"version", JsonNode::of_string(std::string(kVersion))});
  return doc;
}

}  // namespace

std::string write_metadata(const Demo& demo) {
  JsonNode doc = headed(kFormat);
  JsonNode body = Writer::node(demo);
  if (demo.filename.empty()) body.erase("filename");  // a demo's own does not name its file
  for (core::JsonMember& m : body.members) doc.members.push_back(std::move(m));
  return core::dump_json(doc) + "\n";
}

std::string write_index(const Metadata& index) {
  JsonNode doc = headed(kIndexFormat);
  JsonNode body = Writer::node(index);
  for (core::JsonMember& m : body.members) doc.members.push_back(std::move(m));
  std::vector<const Demo*> sorted;
  sorted.reserve(index.demos.size());
  for (const Demo& d : index.demos) sorted.push_back(&d);
  std::stable_sort(sorted.begin(), sorted.end(),
                   [](const Demo* a, const Demo* b) { return a->filename < b->filename; });
  // A demo a line: an index is compared, searched and kept in version control by line.
  std::string out = core::dump_json(doc);
  out.pop_back();
  out += ",\"demos\":[";
  for (size_t i = 0; i < sorted.size(); i++) {
    out += i ? ",\n" : "\n";
    out += core::dump_json(Writer::node(*sorted[i]));
  }
  out += "\n]}\n";
  return out;
}

std::string_view source_of(const Sources& sources, std::string_view path,
                           std::string_view fallback) {
  size_t best = 0;
  std::string_view word = fallback;
  for (const auto& [key, source] : sources) {
    const bool all = key == "*";
    const bool about =
        all || (path.starts_with(key) && (path.size() == key.size() || path[key.size()] == '.'));
    const size_t weight = all ? 1 : key.size() + 1;
    if (about && weight > best) {
      best = weight;
      word = source;
    }
  }
  return word;
}

void set_source(Sources& sources, std::string_view path, std::string_view source) {
  for (auto& [key, word] : sources)
    if (key == path) {
      word = source;
      return;
    }
  sources.emplace_back(path, source);
}

std::string date_text(int64_t unix_s) {
  namespace ch = std::chrono;
  const ch::sys_seconds t{ch::seconds(unix_s)};
  const auto day = ch::floor<ch::days>(t);
  const ch::year_month_day d(day);
  const ch::hh_mm_ss clock(t - day);
  char s[40];
  std::snprintf(s, sizeof s, "%04d-%02u-%02uT%02d:%02d:%02dZ", static_cast<int>(d.year()),
                static_cast<unsigned>(d.month()), static_cast<unsigned>(d.day()),
                static_cast<int>(clock.hours().count()), static_cast<int>(clock.minutes().count()),
                static_cast<int>(clock.seconds().count()));
  return s;
}

std::optional<int64_t> date_seconds(std::string_view s) {
  namespace ch = std::chrono;
  const int year = digits(s, 0, 4);
  int month = 1, day = 1;
  if (year < 0) return std::nullopt;
  int64_t clock = 0;
  if (s.size() > 4) {
    month = digits(s, 5, 2);
    if (s[4] != '-' || month < 0) return std::nullopt;
  }
  if (s.size() > 7) {
    day = digits(s, 8, 2);
    if (s[7] != '-' || day < 0) return std::nullopt;
  }
  const ch::year_month_day d{ch::year(year), ch::month(static_cast<unsigned>(month)),
                             ch::day(static_cast<unsigned>(day))};
  if (!d.ok()) return std::nullopt;
  if (s.size() > 10) {
    const int h = digits(s, 11, 2), m = digits(s, 14, 2), sec = digits(s, 17, 2);
    if (s[10] != 'T' || h < 0 || h > 23 || m < 0 || m > 59 || sec < 0 || sec > 60 || s[13] != ':' ||
        s[16] != ':')
      return std::nullopt;
    clock = int64_t{h} * 3600 + int64_t{m} * 60 + sec;
    size_t at = 19;
    if (at < s.size() && s[at] == '.') {
      const size_t first = ++at;
      while (at < s.size() && s[at] >= '0' && s[at] <= '9') at++;
      if (at == first) return std::nullopt;
    }
    if (at < s.size()) {
      const std::string_view zone = s.substr(at);
      if (zone != "Z") {
        const int zh = digits(zone, 1, 2), zm = digits(zone, 4, 2);
        if (zone.size() != 6 || (zone[0] != '+' && zone[0] != '-') || zone[3] != ':' || zh < 0 ||
            zh > 23 || zm < 0 || zm > 59)
          return std::nullopt;
        const int64_t off = int64_t{zh} * 3600 + int64_t{zm} * 60;
        clock -= zone[0] == '+' ? off : -off;
      }
    }
  }
  return ch::sys_days(d).time_since_epoch().count() * int64_t{86400} + clock;
}

bool is_date(std::string_view text) {
  const size_t n = text.size();
  return (n == 4 || n == 7 || n == 10 || n >= 19) && date_seconds(text).has_value();
}

std::string raw_text(std::string_view bytes) {
  std::string out;
  for (const char ch : bytes) {
    const auto c = static_cast<unsigned char>(ch);
    if (c < 0x80) {
      out += ch;
    } else {
      out += static_cast<char>(0xc0 | (c >> 6));
      out += static_cast<char>(0x80 | (c & 0x3f));
    }
  }
  return out;
}

std::string raw_bytes(std::string_view s) {
  std::string out;
  for (size_t i = 0; i < s.size(); i++) {
    const auto c = static_cast<unsigned char>(s[i]);
    if (c < 0x80) {
      out += s[i];
    } else if ((c == 0xc2 || c == 0xc3) && i + 1 < s.size()) {
      out += static_cast<char>(((c & 3) << 6) | (static_cast<unsigned char>(s[++i]) & 0x3f));
    }
  }
  return out;
}

bool filename_ok(std::string_view path) {
  if (path.empty() || path.find('\\') != path.npos) return false;
  if (path.size() > 1 && path[1] == ':') return false;
  while (true) {
    const size_t slash = path.find('/');
    const std::string_view part = path.substr(0, slash);
    if (part.empty() || part == "." || part == "..") return false;
    if (slash == path.npos) return true;
    path.remove_prefix(slash + 1);
  }
}

void drop_stats(Demo& demo) {
  if (!demo.matches) return;
  for (Match& m : *demo.matches) {
    if (m.teams)
      for (Team& t : *m.teams) t.stats.reset();
    if (m.players)
      for (MatchPlayer& p : *m.players) p.stats.reset();
  }
}

}  // namespace ge::replay::metadata
