// The game CLI's server finder (server_finder.hpp): the pages opened with the player's settings,
// stepped together, and a row written as JSON and as text.
//
// ge:summary Opens and steps every game's server browser without a window, and writes its rows
// ge:keywords gamecli server-finder open_searches run_searches found_json found_text
// ge:keywords join_command games_served browser-game player-settings
// ge:skill agent-interface net
// ge:test tests/gamecli_servers_test.cpp
#include "cli/game/server_finder.hpp"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <thread>
#include <utility>

#include "cli/game/commands.hpp"
#include "core/json_write.hpp"
#include "net/server_record.hpp"
#include "net/udp_socket.hpp"

namespace ge::gamecli {

namespace gn = ge::net;
using core::json_arr;
using core::json_bool;
using core::json_num;
using core::json_obj;
using core::json_str;
using serverlist::BrowserGame;
using serverlist::ServerBrowser;
using serverlist::ServerGroup;

namespace {

std::vector<std::string> listed(const std::string& text) {
  std::vector<std::string> out;
  for (size_t at = 0; at < text.size();) {
    const size_t end = std::min(text.find_first_of(", ", at), text.size());
    if (end > at) out.push_back(text.substr(at, end - at));
    at = end + 1;
  }
  return out;
}

void put(console::Console& con, const char* name, const std::string& value) {
  con.cvars().set(name, value, console::Source::code);
}

// The game's page as its window opens it, and what the command line adds.
BrowserGame browser_game(GameSearch& s, const SearchAsk& ask) {
  const Asks how = asks(s.ctx);
  BrowserGame g;
  g.name = s.ctx.spec.game;
  g.query = how.query;
  g.routes = how.routes;
  g.lan_first = how.lan_first;
  g.lan_last = how.lan_last;
  g.master_port = how.master_port;
  g.id = how.shared_game;
  if (s.ctx.located) g.masters = s.ctx.places.masters;
  if (s.ctx.spec.spectate_words != nullptr)
    g.watch = [](const gn::ServerInfo&, const gn::Address& a) { return gn::to_string(a); };
  if (s.ctx.spec.browser_game != nullptr) s.ctx.spec.browser_game(s.ctx, g);
  // Where the lists are is the CLI's to say, whatever the game's half filled: a game whose files
  // this player has not added yet has no window's page to take them from.
  g.shipped = s.ctx.spec.masters.shipped;
  g.servers_folder = shared_folder(s.ctx);
  g.moves_lists = false;
  const auto add = [&](const std::string& word, uint16_t port, auto&& take) {
    gn::Address a;
    std::string why;
    if (gn::parse_address(word, a) || gn::resolve_ipv4(word, port, a, &why))
      take(a);
    else
      s.unresolved.push_back(word);
  };
  for (const std::string& w : ask.servers)
    add(w, how.default_port, [&](const gn::Address& a) { g.also.push_back(a); });
  for (const std::string& w : listed(s.ctx.flag("master")))
    add(w, how.master_port, [&](const gn::Address& a) { g.masters.push_back(gn::to_string(a)); });
  return g;
}

bool same(std::string_view a, std::string_view b) {
  return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) {
           const auto low = [](char c) { return c >= 'A' && c <= 'Z' ? c + 32 : c + 0; };
           return low(x) == low(y);
         });
}

GameSearch named(const Ctx& ctx, const GameWord* w) {
  GameSearch s(ctx);
  s.ctx.out.clear();
  s.ctx.flags.erase("game");
  if (w != nullptr) {
    s.word = w->word;
    s.ctx.flags[w->flag] = w->value;
    s.ctx.link_game = w->value;
    s.ctx.located = false;
    s.ctx.locate_error.clear();
  }
  if (!try_places(s.ctx)) s.unplayable = s.ctx.locate_error;
  s.title =
      s.ctx.places.game.empty() ? (w != nullptr ? w->word : ctx.spec.title) : s.ctx.places.game;
  return s;
}

const char* group_word(ServerGroup g) {
  switch (g) {
    case ServerGroup::favourites:
      return "favourite";
    case ServerGroup::friends:
      return "friends";
    case ServerGroup::recent:
      return "recent";
    case ServerGroup::others:
      break;
  }
  return "";
}

std::string phase_word(gn::StatusPhase p) {
  return p == gn::StatusPhase::unknown ? std::string() : gn::status_phase_name(p);
}

const char* from_word(uint8_t from) {
  if ((from & gn::kServerFromNamed) != 0) return "named";
  if ((from & gn::kServerFromLan) != 0) return "lan";
  if ((from & gn::kServerFromRendezvous) != 0) return "rendezvous";
  return "master";
}

const gn::ServerEntry& entry_of(const GameSearch& s, int i) {
  return s.page->list().entries.at(static_cast<size_t>(i));
}

std::string with(const std::vector<std::string>& words, const char* between) {
  std::string out;
  for (const std::string& w : words) out += (out.empty() ? "" : between) + w;
  return out;
}

}  // namespace

double seconds_flag(const Ctx& ctx, std::string_view name, double fallback) {
  const double v = std::strtod(ctx.flag(name).c_str(), nullptr);
  return v > 0 ? v : fallback;
}

std::vector<GameWord> games_served(const Spec& spec) {
  std::vector<GameWord> out;
  for (const GameWord& w : spec.game_words) {
    const auto there = [&](const GameWord& o) { return same(o.value, w.value); };
    if (std::none_of(out.begin(), out.end(), there)) out.push_back(w);
  }
  return out;
}

std::string game_words_text(const Spec& spec) {
  std::string out;
  for (const GameWord& w : games_served(spec)) out += std::string(w.word) + ", ";
  return out + "all";
}

std::vector<GameSearch> open_searches(Ctx& ctx, const SearchAsk& ask, int& exit) {
  std::vector<GameSearch> all;
  const std::string game = ctx.flag("game");
  const std::vector<GameWord> served = games_served(ctx.spec);
  const bool flagged =
      std::any_of(served.begin(), served.end(), [&](const GameWord& w) { return ctx.has(w.flag); });
  const bool every = same(game, "all") || (game.empty() && ask.every && !flagged);
  std::vector<std::string> missing;
  if (every && !served.empty()) {
    for (const GameWord& w : served) {
      GameSearch s = named(ctx, &w);
      if (s.unplayable.empty() || same(game, "all"))
        all.push_back(std::move(s));
      else
        missing.push_back(w.word);
    }
    if (all.empty())
      for (const GameWord& w : served) all.push_back(named(ctx, &w));
  } else if (!game.empty() && !same(game, "all")) {
    const auto at =
        std::find_if(ctx.spec.game_words.begin(), ctx.spec.game_words.end(),
                     [&](const GameWord& w) { return same(w.word, game) || same(w.value, game); });
    if (at == ctx.spec.game_words.end()) {
      exit =
          refuse(ctx, 2, "--game=" + game + " is no game here",
                 served.empty() ? "leave --game out" : "name one of " + game_words_text(ctx.spec));
      return {};
    }
    all.push_back(named(ctx, &*at));
  } else {
    all.push_back(named(ctx, nullptr));
    for (const GameWord& w : served)
      if (same(ctx.flag(w.flag), w.value)) all.back().word = w.word;
  }
  for (GameSearch& s : all) {
    if (!load_player(s.ctx, s.player, true, false)) s.player = Player{};
    s.ctx.out.clear();
    console::Console& con = *s.player.console;
    s.page = std::make_unique<ServerBrowser>();
    s.page->attach(con);
    put(con, "sb_liveupdate", "0");
    if (ctx.has("lan")) put(con, "sb_lan", ctx.flag("lan") == "0" ? "0" : "1");
    if (ctx.has("rendezvous")) put(con, "sb_rendezvous", ctx.flag("rendezvous"));
    if (ctx.has("routes")) put(con, "sb_findroutes", "1");
    if (ask.only_these) s.page->use_sources({});
    const BrowserGame g = browser_game(s, ask);
    if (!s.page->open(g)) {
      exit = refuse(ctx, 1, s.page->note(), std::string(ctx.spec.cli) + " help servers find");
      return {};
    }
    if (!ask.my_filters) s.page->clear_filters();
  }
  return all;
}

bool run_searches(std::vector<GameSearch>& all, double seconds) {
  using Clock = std::chrono::steady_clock;
  const Clock::time_point start = Clock::now();
  Clock::time_point last = start;
  for (;;) {
    const Clock::time_point now = Clock::now();
    const double step = std::chrono::duration<double>(now - last).count();
    last = now;
    bool settled = true;
    for (GameSearch& s : all) {
      s.page->frame(step);
      settled = s.page->settled() && settled;
    }
    if (settled) return true;
    if (std::chrono::duration<double>(now - start).count() >= seconds) return false;
    std::this_thread::sleep_for(std::chrono::milliseconds(4));
  }
}

std::string plain_word(const ServerBrowser& page, std::string_view text, size_t most) {
  std::string out = page.plain(text);
  const size_t from = out.find_first_not_of(' ');
  out = from == std::string::npos ? "" : out.substr(from, out.find_last_not_of(' ') - from + 1);
  if (out.size() > most) out = out.substr(0, most) + "...";
  return out;
}

namespace {
// As the server sent it, its colours with it: what is no ASCII as `?`, so the answer stays text.
std::string raw_word(std::string_view text) {
  std::string out(text.substr(0, 128));
  for (char& c : out)
    if (static_cast<unsigned char>(c) >= 0x7f) c = '?';
  return out;
}
}  // namespace

std::string join_command(const GameSearch& s, int i) {
  const gn::ServerEntry& e = entry_of(s, i);
  std::string out = "servers join " + gn::to_string(e.address);
  if (!s.word.empty()) out += " --game=" + s.word;
  if (e.session != 0 && !e.answered) {
    out += " --reach=" + std::to_string(e.session);
    if (e.host_id != 0) out += "/" + std::to_string(e.host_id) + "/" + std::to_string(e.tag);
    if (s.ctx.has("rendezvous")) out += " --rendezvous=" + s.ctx.flag("rendezvous");
  }
  if (e.info.locked) out += " --password=<it>";
  return out;
}

std::string found_json(const GameSearch& s, int i) {
  const ServerBrowser& page = *s.page;
  const gn::ServerEntry& e = entry_of(s, i);
  const gn::ServerInfo& info = e.info;
  const serverlist::ServerFacts f = page.facts(i);
  const gn::Status said = page.record(i);
  const auto text = [&](std::string_view t) { return json_str(plain_word(page, t)); };
  std::vector<std::string> needs, friends, people, also;
  for (const gn::Address& a : page.also_at(i)) also.push_back(json_str(gn::to_string(a)));
  for (const std::string& n : f.needs) needs.push_back(json_str(n));
  for (const int p : page.friends_on(i))
    friends.push_back(text(info.roster[static_cast<size_t>(p)].name));
  for (const gn::ServerPlayer& p : info.roster)
    people.push_back(json_obj({{"name", text(p.name)},
                               {"name_raw", json_str(raw_word(p.name))},
                               {"team", text(p.team)},
                               {"frags", json_num(p.frags)},
                               {"ping_ms", json_num(p.ping_ms)},
                               {"bot", json_bool(p.bot)},
                               {"spectator", json_bool(p.spectator)}}));
  const int known = page.known().find(e.address);
  const int64_t heard_s =
      known < 0 ? 0 : page.known().servers()[static_cast<size_t>(known)].heard_s;
  const int64_t now_s = std::chrono::duration_cast<std::chrono::seconds>(
                            std::chrono::system_clock::now().time_since_epoch())
                            .count();
  std::string reach;
  if (e.session != 0) {
    reach = std::to_string(e.session);
    if (e.host_id != 0) reach += "/" + std::to_string(e.host_id) + "/" + std::to_string(e.tag);
  }
  const int on = gn::people(info);
  return json_obj({{"address", json_str(gn::to_string(e.address))},
                   {"game", json_str(s.word)},
                   {"game_title", json_str(s.title)},
                   {"name", text(info.name)},
                   {"name_raw", json_str(raw_word(info.name))},
                   {"also_at", json_arr(also)},
                   {"map", text(info.map)},
                   {"mode", text(info.mode)},
                   {"mod", text(info.game)},
                   {"state", text(info.state)},
                   {"phase", json_str(phase_word(said.phase))},
                   {"time_left_s", json_num(said.time_left_s)},
                   {"players", json_num(info.players)},
                   {"people", json_num(on)},
                   {"named", json_num(page.named_people(i))},
                   {"bots", json_num(info.players - on)},
                   {"max_players", json_num(info.max_players)},
                   {"free", json_num(std::max(0, info.max_players - on))},
                   {"spectators", json_num(info.spectators)},
                   {"ping_ms", json_num(e.ping_ms)},
                   {"route", json_str(page.route_words(i))},
                   {"locked", json_bool(f.locked)},
                   {"full", json_bool(f.full)},
                   {"map_missing", json_bool(f.map_missing)},
                   {"needs", json_arr(needs)},
                   {"watchable", json_bool(f.watchable)},
                   {"country", text(info.country)},
                   {"group", json_str(group_word(page.group(i)))},
                   {"friends", json_arr(friends)},
                   {"roster", json_arr(people)},
                   {"age_s", json_num(heard_s == 0 ? -1 : std::max<int64_t>(0, now_s - heard_s))},
                   {"from", json_str(from_word(e.from))},
                   {"reach", json_str(reach)},
                   {"sealed", json_bool(e.host_id != 0)},
                   {"join", json_str(std::string(s.ctx.spec.cli) + " " + join_command(s, i))}});
}

std::string found_text(const GameSearch& s, int i, int number) {
  constexpr size_t kNamesShown = 8;
  const ServerBrowser& page = *s.page;
  const gn::ServerEntry& e = entry_of(s, i);
  const gn::ServerInfo& info = e.info;
  const serverlist::ServerFacts f = page.facts(i);
  const gn::Status said = page.record(i);
  const int on = gn::people(info), bots = info.players - on;
  const std::string name = plain_word(page, info.name);
  std::string out = std::to_string(number) + ". " + (name.empty() ? "(no name)" : name) + "  " +
                    gn::to_string(e.address) + "\n   ";
  std::vector<std::string> facts;
  if (!s.word.empty()) facts.push_back(s.title);
  for (const std::string* w : {&info.map, &info.mode})
    if (const std::string t = plain_word(page, *w, 32); !t.empty()) facts.push_back(t);
  facts.push_back(std::to_string(on) + "/" + std::to_string(info.max_players) +
                  (on == 1 ? " person" : " people"));
  if (bots > 0) facts.push_back(std::to_string(bots) + (bots == 1 ? " bot" : " bots"));
  if (e.ping_ms >= 0) facts.push_back(std::to_string(e.ping_ms) + " ms");
  if (const std::string way = page.route_words(i); !way.empty()) facts.push_back(way);
  if (const std::string p = phase_word(said.phase); !p.empty()) facts.push_back(p);
  if (said.time_left_s >= 0)
    facts.push_back(std::to_string((said.time_left_s + 59) / 60) + " min left");
  if (const char* g = group_word(page.group(i)); *g != '\0') facts.emplace_back(g);
  if (const int unnamed = on - page.named_people(i); unnamed > 0 && !info.roster.empty())
    facts.push_back(std::to_string(unnamed) + " unnamed");
  if (f.locked) facts.emplace_back("password");
  if (f.full) facts.emplace_back("full");
  if (f.map_missing) facts.emplace_back("you don't have the map");
  for (const std::string& n : f.needs)
    if (!(f.locked && same(n, "PASSWORD"))) facts.push_back("needs " + n);
  if (const size_t n = page.also_at(i).size(); n > 0)
    facts.push_back("also at " + std::to_string(n) +
                    (n == 1 ? " other address" : " other addresses"));
  if (e.session != 0 && !e.answered) facts.emplace_back("joined through the rendezvous");
  out += with(facts, ", ") + "\n";
  std::vector<std::string> names;
  size_t more = 0;
  for (const gn::ServerPlayer& p : info.roster) {
    if (p.bot || p.spectator) continue;
    if (names.size() < kNamesShown)
      names.push_back(plain_word(page, p.name, 24) + " " + std::to_string(p.frags));
    else
      more++;
  }
  if (!names.empty())
    out += "   on it: " + with(names, ", ") +
           (more > 0 ? " and " + std::to_string(more) + " more" : "") + "\n";
  return out;
}

namespace {
// The entry of the address asked, answered; -1 while there is none.
int answered(const GameSearch& s) {
  const auto& all = s.page->list().entries;
  for (size_t i = 0; i < all.size(); i++)
    if (all[i].answered) return static_cast<int>(i);
  return -1;
}
}  // namespace

Heard hear_server(Ctx& ctx, const std::string& address, double seconds, int& exit) {
  using Clock = std::chrono::steady_clock;
  SearchAsk ask;
  ask.every = true;
  ask.only_these = true;
  ask.servers = {address};
  Heard h;
  h.all = open_searches(ctx, ask, exit);
  if (h.all.empty() || !h.all[0].unresolved.empty()) return h;
  const auto until = Clock::now() + std::chrono::duration<double>(seconds);
  while (Clock::now() < until) {
    const bool settled = run_searches(h.all, 0.05);
    for (GameSearch& s : h.all)
      if (const int at = answered(s); at >= 0 && h.search == nullptr) h.search = &s, h.entry = at;
    if (settled || (h.search != nullptr && h.search->page->settled())) break;
  }
  return h;
}

}  // namespace ge::gamecli
