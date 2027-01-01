// The game CLI's search for a server to play on: `servers find [words]` over every game the player
// has, `servers` over one, and `servers filters`, which says everything a search can be narrowed
// by, each game's own filters with it. Every flag becomes what the player would do on JOIN A GAME:
// a word in its search line, a filter, a saved search or the sort (server_finder.hpp).
//
// ge:summary Servers found by words, filters and sort over every game, and the filters listed
// ge:keywords gamecli servers-find servers-filters search-words server-filters find-a-game
// ge:keywords people free-slots ping mode map player saved-search
// ge:skill agent-interface net
// ge:test tests/gamecli_servers_test.cpp tests/gamecli_cli_test.cpp
#include <algorithm>
#include <cstdlib>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include "cli/game/commands.hpp"
#include "cli/game/server_finder.hpp"
#include "core/json_write.hpp"

namespace ge::gamecli {

using core::json_arr;
using core::json_bool;
using core::json_num;
using core::json_obj;
using core::json_str;
using serverlist::ServerBrowser;

namespace {

// Flags that are a word of the search line: `--map=dm6` is `map:"dm6"`.
struct WordFlag {
  const char* flag;
  const char* before;
  bool number;
};
constexpr WordFlag kWordFlags[] = {{"has", "", false},
                                   {"map", "map:", false},
                                   {"player", "player:", false},
                                   {"country", "country:", false},
                                   {"people", "players:>=", true},
                                   {"free", "free:>=", true}};

struct SwitchFlag {
  const char* flag;
  const char* setting;
  const char* value;
};
constexpr SwitchFlag kSwitchFlags[] = {
    {"not-empty", "sb_hideempty", "1"},     {"not-full", "sb_hidefull", "1"},
    {"only-empty", "sb_hidenotempty", "1"}, {"no-bots-only", "sb_hideonlybots", "1"},
    {"no-password", "sb_hidelocked", "1"},  {"silent", "sb_hidedead", "0"}};
constexpr SwitchFlag kTextFlags[] = {
    {"mode", "sb_mode", ""}, {"mod", "sb_mod", ""}, {"info", "sb_info_filter", ""}};

bool whole_number(const std::string& text) {
  return !text.empty() && text.size() < 6 &&
         text.find_first_not_of("0123456789") == std::string::npos;
}

// The search line the words and flags make; a fault in `error`.
std::string search_line(const Ctx& ctx, std::string& error) {
  std::string line;
  for (const std::string& w : ctx.words) line.append(line.empty() ? "" : " ").append(w);
  for (const WordFlag& f : kWordFlags) {
    if (!ctx.has(f.flag)) continue;
    std::string value = ctx.flag(f.flag);
    std::erase(value, '"');
    if (value.empty() || (f.number && !whole_number(value))) {
      error = std::string("--") + f.flag + "=" + value + (f.number ? " is no number" : " is empty");
      return {};
    }
    const char* quote = f.number ? "" : "\"";
    line.append(line.empty() ? "" : " ").append(f.before).append(quote).append(value).append(quote);
  }
  return line;
}

bool ieq(std::string_view a, std::string_view b) {
  return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) {
           return (x >= 'A' && x <= 'Z' ? x + 32 : x + 0) ==
                  (y >= 'A' && y <= 'Z' ? y + 32 : y + 0);
         });
}

// `--filter=NAME=CHOICE`, several with commas between, on a page that has it; the one no game has
// in `error`.
bool game_filters(const Ctx& ctx, std::vector<GameSearch>& all, std::string& error) {
  const std::string text = ctx.flag("filter");
  for (size_t at = 0; at < text.size();) {
    const size_t end = std::min(text.find(',', at), text.size());
    const std::string one = text.substr(at, end - at);
    at = end + 1;
    const size_t cut = one.find('=');
    if (cut == std::string::npos) {
      error = "--filter=" + one + " says no choice (NAME=CHOICE)";
      return false;
    }
    bool known = false;
    for (GameSearch& s : all)
      known = s.page->set_filter(one.substr(0, cut), one.substr(cut + 1)) || known;
    if (!known) {
      error = "no game searched has the filter \"" + one.substr(0, cut) + "\" with the choice \"" +
              one.substr(cut + 1) + "\"";
      return false;
    }
  }
  return true;
}

// `--saved=2,NEAR`: the player's saved searches by number or name.
bool saved_searches(const Ctx& ctx, std::vector<GameSearch>& all, std::string& error) {
  const std::string text = ctx.flag("saved");
  for (size_t at = 0; at < text.size();) {
    const size_t end = std::min(text.find(',', at), text.size());
    const std::string one = text.substr(at, end - at);
    at = end + 1;
    bool known = false;
    for (GameSearch& s : all) {
      const auto& slots = s.page->saved_filters();
      for (int i = 0; i < static_cast<int>(slots.size()); i++) {
        const serverlist::SavedFilter& f = slots[static_cast<size_t>(i)];
        if (f.words.empty() || (one != std::to_string(i + 1) && !ieq(one, f.name))) continue;
        known = true;
        if (!f.on) s.page->toggle_saved(i);
        break;
      }
    }
    if (!known) {
      error = "the player has no saved search \"" + one + "\"";
      return false;
    }
  }
  return true;
}

// Every flag onto every page; false with the refusal made.
bool narrow(Ctx& ctx, std::vector<GameSearch>& all, const std::string& sort, int& exit) {
  std::string error;
  const std::string line = search_line(ctx, error);
  const std::string ping = ctx.flag("ping");
  if (error.empty() && ctx.has("ping") && !whole_number(ping))
    error = "--ping=" + ping + " is no number of milliseconds";
  if (error.empty() && game_filters(ctx, all, error)) saved_searches(ctx, all, error);
  if (!error.empty()) {
    exit = refuse(ctx, 2, error, std::string(ctx.spec.cli) + " servers filters lists them all");
    return false;
  }
  for (GameSearch& s : all) {
    console::Cvars& set = s.player.console->cvars();
    const auto put = [&](const char* name, const std::string& value) {
      set.set(name, value, console::Source::code);
    };
    for (const SwitchFlag& f : kSwitchFlags)
      if (ctx.has(f.flag)) put(f.setting, f.value);
    for (const SwitchFlag& f : kTextFlags)
      if (ctx.has(f.flag)) put(f.setting, ctx.flag(f.flag));
    if (ctx.has("ping")) put("sb_maxping", ping);
    s.page->set_search(line);
    if (!sort.empty() && !s.page->sort_by(sort)) {
      std::string columns;
      for (const std::string& c : ServerBrowser::sort_columns())
        columns += (columns.empty() ? "" : ", ") + c;
      exit = refuse(ctx, 2, "--sort=" + sort + " is no column",
                    "sort by one of " + columns + " (a - before it turns it round)");
      return false;
    }
  }
  return true;
}

struct Found {
  const GameSearch* search;
  int entry;
};

// A server that speaks several games' languages answers each one's question: it is a row of the
// first game that heard it, and nobody's after that.
bool told_before(const std::vector<GameSearch>& all, const GameSearch& s, int entry) {
  const net::Address at = s.page->list().entries[static_cast<size_t>(entry)].address;
  for (const GameSearch& o : all) {
    if (&o == &s) return false;
    for (const net::ServerEntry& e : o.page->list().entries)
      if (e.answered && e.address == at) return true;
  }
  return false;
}

// What one game's search came to, the servers an earlier game told of taken off.
struct Tally {
  int found = 0, known = 0, left_out = 0;
};
Tally tally(const std::vector<GameSearch>& all, const GameSearch& s) {
  Tally t{static_cast<int>(s.page->rows().size()), static_cast<int>(s.page->list().entries.size()),
          s.page->hidden()};
  const std::vector<int>& rows = s.page->rows();
  for (int i = static_cast<int>(s.page->list().entries.size()) - 1; i >= 0; i--) {
    if (!told_before(all, s, i)) continue;
    t.known--;
    if (std::find(rows.begin(), rows.end(), i) != rows.end())
      t.found--;
    else if (s.page->list().entries[static_cast<size_t>(i)].answered)
      t.left_out = std::max(0, t.left_out - 1);
  }
  return t;
}

// The games' rows as one list: theirs in the order each page has them, merged by what the sort
// looks at, so the nearest of all stand first. A page's favourites and friends stay ahead.
std::vector<Found> merged(const std::vector<GameSearch>& all, std::string_view sort, bool company) {
  std::vector<Found> out;
  for (const GameSearch& s : all)
    for (const int i : s.page->rows())
      if (!told_before(all, s, i)) out.push_back({&s, i});
  const bool turned = sort.starts_with('-');
  if (turned) sort.remove_prefix(1);
  const auto before = [&](const Found& a, const Found& b) {
    const auto ga = a.search->page->group(a.entry), gb = b.search->page->group(b.entry);
    if (ga != gb) return ga < gb;
    const auto& ea = a.search->page->list().entries[static_cast<size_t>(a.entry)];
    const auto& eb = b.search->page->list().entries[static_cast<size_t>(b.entry)];
    const auto by = [&](const auto& x, const auto& y) { return turned ? y < x : x < y; };
    if (ieq(sort, "players") && net::people(ea.info) != net::people(eb.info))
      return by(net::people(eb.info), net::people(ea.info));
    if (ieq(sort, "name") && ea.info.name != eb.info.name) return by(ea.info.name, eb.info.name);
    if (ieq(sort, "map") && ea.info.map != eb.info.map) return by(ea.info.map, eb.info.map);
    if (ieq(sort, "mode") && ea.info.mode != eb.info.mode) return by(ea.info.mode, eb.info.mode);
    const auto far = [](int ms) { return ms < 0 ? 100000 : ms; };
    return turned && ieq(sort, "ping") ? far(eb.ping_ms) < far(ea.ping_ms)
                                       : far(ea.ping_ms) < far(eb.ping_ms);
  };
  // Other columns keep each game's own order, one game after the other. By players is sorted for
  // one game too: a page's own "busy first" goes by ping among the servers with room.
  for (const char* by : {"", "ping", "players", "name", "map", "mode"})
    if ((all.size() > 1 || ieq(by, "players")) && ieq(sort, by)) {
      std::stable_sort(out.begin(), out.end(), before);
      break;
    }
  // Who looks for somebody to play finds people who gave a name first: one who never did is
  // often nobody at the keys, and no server says so.
  if (company || ieq(sort, "players"))
    std::stable_partition(out.begin(), out.end(), [](const Found& f) {
      const ServerBrowser& page = *f.search->page;
      return page.group(f.entry) != serverlist::ServerGroup::others ||
             page.named_people(f.entry) > 0;
    });
  return out;
}

// What to do when nothing was found.
std::string nothing_next(const Ctx& ctx, int hidden, int lists, int heard) {
  if (hidden > 0)
    return "loosen the search: " + std::to_string(hidden) +
           " servers answered that it leaves out (fewer words, a higher --ping, a lower --people)";
  if (lists == 0)
    return "none answered on the LAN, and no master is asked; name one (--master=host:port, or "
           "masters add) or a server (--server=host:port)";
  if (heard == 0)
    return std::string("this says nothing about who is playing: see that the machine is online, ") +
           "then run it again, or ask a server whose address is known (" + ctx.spec.cli +
           " servers join <address>)";
  return std::string("none answered; check the network, or wait longer (") + ctx.spec.cli +
         " servers find --wait=20)";
}

int find(Ctx& ctx, bool every) {
  const std::string limit = ctx.flag("limit", "20");
  if (!whole_number(limit))
    return refuse(ctx, 2, "--limit=" + limit + " is no number",
                  "leave it out for 20, or 0 for all");
  SearchAsk ask;
  ask.every = every;
  ask.my_filters = ctx.has("my-filters");
  const std::string servers = ctx.flag("server");
  for (size_t at = 0; at < servers.size();) {
    const size_t end = std::min(servers.find(',', at), servers.size());
    if (end > at) ask.servers.push_back(servers.substr(at, end - at));
    at = end + 1;
  }
  int exit = 0;
  std::vector<GameSearch> all = open_searches(ctx, ask, exit);
  if (all.empty()) return exit;
  const std::string sort = ctx.flag("sort", ask.my_filters ? "" : "ping");
  if (!narrow(ctx, all, sort, exit)) return exit;
  const bool settled = run_searches(all, seconds_flag(ctx, "wait", 10));

  const std::vector<Found> rows = merged(all, sort, ctx.has("people") || ctx.has("not-empty"));
  const auto most = static_cast<size_t>(std::atoi(limit.c_str()));
  const size_t shown = most == 0 ? rows.size() : std::min(most, rows.size());
  std::vector<std::string> out, games, unresolved, notes;
  std::string text;
  for (size_t i = 0; i < shown; i++) {
    out.push_back(found_json(*rows[i].search, rows[i].entry));
    text += found_text(*rows[i].search, rows[i].entry, static_cast<int>(i) + 1);
  }
  int asked = 0, hidden = 0, masters = 0, lists = 0, heard = 0;
  bool lan = false;
  std::string rendezvous;
  for (const GameSearch& s : all) {
    const serverlist::BrowserSources from = s.page->sources();
    const Tally of = tally(all, s);
    asked += of.known;
    hidden += of.left_out;
    masters += from.masters;
    lists += from.lists;
    heard += from.lists_heard;
    lan = lan || from.lan;
    if (rendezvous.empty()) rendezvous = from.rendezvous;
    for (const std::string& u : s.unresolved)
      if (std::find(unresolved.begin(), unresolved.end(), u) == unresolved.end())
        unresolved.push_back(u);
    if (const std::string note = s.page->note(); !note.empty()) notes.push_back(note);
    if (!s.unplayable.empty()) notes.push_back(s.title + " can't be played here: " + s.unplayable);
    games.push_back(json_obj({{"game", json_str(s.word)},
                              {"title", json_str(s.title)},
                              {"found", json_num(of.found)},
                              {"known", json_num(of.known)},
                              {"left_out", json_num(of.left_out)},
                              {"masters", json_num(from.masters + from.community)},
                              {"hubs", json_num(from.hubs)},
                              {"playable", json_bool(s.unplayable.empty())},
                              {"filters", json_str(s.page->filter_label())}}));
  }
  std::sort(notes.begin(), notes.end());
  notes.erase(std::unique(notes.begin(), notes.end()), notes.end());
  if (lists > 0 && heard == 0)
    notes.push_back("none of the " + std::to_string(lists) +
                    " server lists answered: the internet was not reached");
  else if (!settled)
    notes.emplace_back("not every list and server had answered yet; run it again, or --wait=20");
  std::string summary = std::to_string(rows.size()) + (rows.size() == 1 ? " server" : " servers") +
                        (shown < rows.size() ? ", " + std::to_string(shown) + " shown" : "") +
                        ", " + std::to_string(hidden) + " left out by the filters, of " +
                        std::to_string(asked) + " known";
  if (!unresolved.empty()) summary += "; did not resolve: " + unresolved[0];
  for (const std::string& n : notes) summary += "\n" + n;
  std::string next;
  if (rows.empty()) {
    next = nothing_next(ctx, hidden, lists, heard);
  } else {
    next = "let the player choose, then " + std::string(ctx.spec.cli) + " " +
           join_command(*rows[0].search, rows[0].entry);
    for (const Found& f : rows) {  // listed by the rendezvous alone: joined through it
      const auto& e = f.search->page->list().entries[static_cast<size_t>(f.entry)];
      if (e.answered || e.session == 0) continue;
      next += "; one listed that did not answer: " + std::string(ctx.spec.cli) + " " +
              join_command(*f.search, f.entry);
      break;
    }
  }
  return answer(ctx,
                json_obj({{"servers", json_arr(out)},
                          {"shown", json_num(static_cast<long long>(shown))},
                          {"found", json_num(static_cast<long long>(rows.size()))},
                          {"left_out", json_num(hidden)},
                          {"asked", json_num(asked)},
                          {"settled", json_bool(settled)},
                          {"games", json_arr(games)},
                          {"lan", json_bool(lan)},
                          {"masters", json_num(masters)},
                          {"lists", json_num(lists)},
                          {"lists_answered", json_num(heard)},
                          {"rendezvous", json_str(rendezvous)},
                          {"notes", core::json_strs(notes)},
                          {"unresolved", core::json_strs(unresolved)}}),
                text, summary, next);
}

// The search line's words, as server_search.hpp reads them.
struct Word {
  const char* word;
  const char* what;
};
constexpr Word kWords[] = {
    {"dm6", "any word: in the server's name, map, mode, mod, players, teams or address"},
    {"\"red alert\"", "several words as one"},
    {"-bots", "a minus: servers without it"},
    {"name: map: mod: mode: player: team: address: country: friend:",
     "only looked for there (map:dm6, player:\"the one\")"},
    {"ping: players: bots: free: watchers: left:",
     "a figure, with <, >, <= or >= (ping:<40, players:>0, left:>5 minutes); players are people"},
    {"is:playing is:warmup is:empty is:full is:locked is:favourite is:recent is:watchable "
     "is:downloads is:bots",
     "what it is (is:downloads: its map must be fetched first)"},
    {"timelimit:20", "any setting the servers send, by its own name"}};

}  // namespace

int cmd_servers(Ctx& ctx) { return find(ctx, false); }
int cmd_servers_find(Ctx& ctx) { return find(ctx, true); }

int cmd_servers_filters(Ctx& ctx) {
  SearchAsk ask;
  ask.every = true;
  ask.my_filters = true;
  ask.only_these = true;
  int exit = 0;
  std::vector<GameSearch> all = open_searches(ctx, ask, exit);
  if (all.empty()) return exit;
  std::vector<std::string> words, games;
  std::string text = "words in the search (servers find <words>):\n";
  for (const Word& w : kWords) {
    words.push_back(json_obj({{"word", json_str(w.word)}, {"what", json_str(w.what)}}));
    text += std::string("  ") + w.word + "\n      " + w.what + "\n";
  }
  text += "flags: " + std::string(ctx.spec.cli) + " help servers find\n";
  for (const GameSearch& s : all) {
    std::vector<std::string> own, saved;
    text += s.title + (s.word.empty() ? "" : " (--game=" + s.word + ")") + "\n";
    for (const serverlist::GameFilter& f : s.page->filters()) {
      std::vector<std::string> choices;
      std::string said;
      for (const serverlist::FilterChoice& c : f.choices) {
        choices.push_back(c.words);
        said += (said.empty() ? "" : "\", \"") + c.words;
      }
      own.push_back(json_obj({{"name", json_str(f.name)}, {"choices", core::json_strs(choices)}}));
      text += "  --filter=\"" + f.name + "=...\": \"" + said + "\"\n";
    }
    const auto& slots = s.page->saved_filters();
    for (size_t i = 0; i < slots.size(); i++) {
      if (slots[i].words.empty()) continue;
      saved.push_back(json_obj({{"number", json_num(static_cast<long long>(i) + 1)},
                                {"name", json_str(slots[i].name)},
                                {"words", json_str(slots[i].words)},
                                {"on", json_bool(slots[i].on)}}));
      text += "  --saved=" + std::to_string(i + 1) + ": " + slots[i].name + " (" + slots[i].words +
              ")\n";
    }
    games.push_back(json_obj({{"game", json_str(s.word)},
                              {"title", json_str(s.title)},
                              {"filters", json_arr(own)},
                              {"saved", json_arr(saved)},
                              {"hides_now", json_str(s.page->filter_label())}}));
  }
  return answer(ctx,
                json_obj({{"words", json_arr(words)},
                          {"sort", core::json_strs(ServerBrowser::sort_columns())},
                          {"games", json_arr(games)}}),
                text, "everything the in-game server browser can be narrowed by",
                std::string(ctx.spec.cli) + " servers find players:>0 ping:<60 -is:full");
}

}  // namespace ge::gamecli
