// The demos a player has and those at his sites, found and played from the command line
// (demo_finder.hpp).
//
// ge:summary Each game's recordings and sites opened without a window, searched, fetched and played
// ge:keywords secli demos-find demos-fetch demos-play demos-sources demos-found
// ge:skill replay agent-interface
// ge:test tests/shooters_edge_cli_demos_find_test.cpp
#include "shooters_edge/cli/demo_finder.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cstdlib>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <thread>
#include <utility>

#include "cli/game/player_config.hpp"
#include "cli/game/server_finder.hpp"
#include "core/json_tree.hpp"
#include "replay/demo_name.hpp"
#include "replay/library_search.hpp"
#include "shooters_edge/classic/glyph_caption.hpp"
#include "shooters_edge/cli/demo_finder_internal.hpp"
#include "shooters_edge/cli/spec_internal.hpp"
#include "shooters_edge/client/content/map_pictures.hpp"
#include "shooters_edge/client/demos/demo_facts.hpp"
#include "shooters_edge/client/demos/demo_library.hpp"
#include "shooters_edge/client/demos/demo_sites.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "vfs/browse.hpp"

namespace shooters_edge::cli {

namespace gr = ge::replay;
using namespace detail::spec;
using ge::core::json_bool;
using ge::core::json_strs;

namespace {

constexpr double kWaitS = 120;     // for the sites' lists: an archive's may take a minute
constexpr double kFetchS = 600;    // for one recording
constexpr double kViewsS = 1800;   // for all that lies beside one
constexpr size_t kShown = 20;      // of a search
constexpr size_t kNamesShown = 8;  // players, in the lines for people
constexpr const char* kFoundFile = "demos-found.json";

bool same(std::string_view a, std::string_view b) {
  return gr::plain_letters(a) == gr::plain_letters(b);
}

// The game `--game` names; null: it names none, and then it is a mod's folder or not there.
const gc::GameWord* word_of(const gc::Ctx& ctx, std::string_view game) {
  for (const gc::GameWord& w : ctx.spec.game_words)
    if (same(game, w.word) || same(game, w.value)) return &w;
  return nullptr;
}

}  // namespace

namespace demos {

double now_s() {
  return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

std::string plain(std::string_view text) { return ge::classic::plain_text(text); }

// `w` null: the one `--game` names, else the CLI's own.
std::unique_ptr<GameDemos> open_game(const gc::Ctx& from, const gc::GameWord* w) {
  if (w == nullptr && from.has("game")) w = word_of(from, from.flag("game"));
  auto g = std::make_unique<GameDemos>(from);
  g->ctx.out.clear();
  const auto again = [&] {
    g->ctx.located = false;
    g->ctx.locate_error.clear();
  };
  if (w != nullptr) {
    g->word = w->word;
    g->ctx.flags.erase("game");
    g->ctx.flags[w->flag] = w->value;
    g->ctx.link_game = w->value;
    again();
  }
  if (!gc::try_places(g->ctx)) {
    // Its demos can be looked for all the same.
    g->unplayable = g->ctx.locate_error;
    g->ctx.link_game.clear();
    again();
    gc::try_places(g->ctx);
  }
  const cl::BaseGame base = base_game(g->ctx);
  g->game = &profiles::game_or_home(base.game);
  if (w == nullptr)
    for (const gc::GameWord& o : gc::games_served(from.spec))
      if (g->game->id == o.value) g->word = o.word;
  g->title = profiles::content_of(*g->game).what;
  g->at = folders(g->ctx);
  return g;
}

// What the page reads of his settings, and the folders and sites it is told of.
void open_library(GameDemos& g, const std::optional<std::string>& sites) {
  if (!gc::load_player(g.ctx, g.player, true, false)) g.player = gc::Player{};
  g.ctx.out.clear();
  const fs::path data = data_folder(g.ctx);
  g.net.add_settings(g.cvars);
  g.cvars.set("demo_sources", sites ? *sites : g.setting("demo_sources"),
              ge::console::Source::code);
  g.marks.set_file(data / "recordings.marks");
  g.settings.library = &g.library;
  g.settings.marks = &g.marks;
  g.settings.mine = &g.mine;
  g.settings.folders = g.setting("demo_folders");
  g.library.set_settling(0);
  gr::NetRecordingsSetup sites_setup;
  sites_setup.agent = "ge-demo-finder";
  sites_setup.proxy = [proxy = g.setting("cl_http_proxy")] { return proxy; };
  cl::tell_library(cl::adapter_of(*g.game),
                   cl::settings_dir(g.at.basedir, g.at.game).parent_path().string(),
                   (data / "recordings").string(), g.settings, g.net, std::move(sites_setup));
  g.mine.set_names(cl::player_names(g.setting("name"), g.setting("demo_my_names")),
                   g.library.plain_name());
}

std::string with_known_sites(GameDemos& g) {
  gc::Player player;
  std::string all;
  if (gc::load_player(g.ctx, player, true, false))
    if (const ge::console::Cvar* v = player.console->cvars().find("demo_sources"); v != nullptr)
      all = v->value;
  g.ctx.out.clear();
  const std::vector<std::string> his = gr::site_words(all);
  for (const gr::KnownSite& k : cl::known_sites(std::string(g.game->id)))
    if (std::ranges::find(his, k.words) == his.end()) all += (all.empty() ? "" : ";") + k.words;
  return all;
}

}  // namespace demos

using namespace demos;

namespace {

using Games = std::vector<std::unique_ptr<GameDemos>>;

// The games asked for: `--game`'s, or every one the player has; none added: every one there is.
// Empty with the refusal made.
Games open_games(gc::Ctx& ctx, int& exit, std::vector<std::string>& not_added) {
  Games all;
  const std::vector<gc::GameWord> served = gc::games_served(ctx.spec);
  const std::string named = ctx.flag("game");
  const bool every = named.empty() || same(named, "all");
  if (!every) {
    const gc::GameWord* w = word_of(ctx, named);
    if (w == nullptr) {
      exit = gc::refuse(ctx, 2, "--game=" + named + " is no game here",
                        "name one of " + gc::game_words_text(ctx.spec));
      return all;
    }
    all.push_back(open_game(ctx, w));
    return all;
  }
  Games missing;
  for (const gc::GameWord& w : served) {
    if (*w.value == '\0') continue;  // the shell plays no demos of its own
    auto g = open_game(ctx, &w);
    (g->unplayable.empty() ? all : missing).push_back(std::move(g));
  }
  if (all.empty()) return missing;
  for (const auto& g : missing) not_added.push_back(g->word);
  return all;
}

// The words and the flags as one line in the search's own language.
std::string search_line(const gc::Ctx& ctx) {
  std::string out;
  for (const std::string& w : ctx.words) out += (out.empty() ? "" : " ") + w;
  for (const char* place : {"map", "player", "team", "mode", "server", "date", "event", "score"}) {
    std::string value = ctx.flag(place);
    if (value.empty()) continue;
    std::erase(value, '"');
    out += (out.empty() ? "" : " ") + std::string(place) + ":\"" + value + "\"";
  }
  return out;
}

// The sites asked until all have answered and their rows stand, `wait` seconds at most; false when
// some have not.
bool ask_sites(const Games& games, const std::string& words, double wait) {
  for (const auto& g : games) {
    g->net.look_for(words);
    g->net.open(now_s());
  }
  const double until = now_s() + wait;
  for (;;) {
    bool settled = true;
    for (const auto& g : games) {
      g->net.step();
      settled = g->net.settled() && settled;
    }
    if (settled) return true;
    if (now_s() >= until) return false;
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
}

struct Found {
  GameDemos* in = nullptr;
  gr::RecordingRef what{};
  int how = 0;
  std::string site{};  // its words in the setting; "" the player's own file
  std::string shown{};
  int32_t match = -1;                // the player's own: its place among the matches he has twice
  std::vector<std::string> views{};  // everybody whose eyes he has it through
};

void search(GameDemos& g, const std::string& line, int order, std::vector<Found>& out) {
  const auto take = [&](const gr::RecordingRows& rows, bool here) {
    for (const gr::RecordingHit& h :
         gr::search_recordings(rows, line, order, gr::player_today(), &g.marks, &g.mine)) {
      Found f{.in = &g, .what = rows.list[h.row], .how = h.how};
      if (here && f.what->facts.read == gr::ReadState::refused) continue;
      if (here) f.match = rows.groups.copies_of[h.row];
      if (!here) {
        const int at = g.net.site_of(f.what->facts.path);
        if (at < 0) continue;
        f.site = g.net.sites()[static_cast<size_t>(at)].words;
        f.shown = g.net.sites()[static_cast<size_t>(at)].shown;
      }
      out.push_back(std::move(f));
    }
  };
  take(*g.library.rows(), true);
  take(*g.net.rows(), false);
}

// One match through several players' eyes is one demo, in the place of the first of them.
void fold_views(std::vector<Found>& all) {
  std::map<std::pair<const GameDemos*, int32_t>, size_t> first;
  std::vector<Found> out;
  for (Found& f : all) {
    const std::string who = plain(f.what->facts.recorder);
    if (f.match < 0 || who.empty()) {
      out.push_back(std::move(f));
      continue;
    }
    const auto [at, is_new] = first.try_emplace({f.in, f.match}, out.size());
    if (is_new) out.push_back(std::move(f));
    std::vector<std::string>& views = out[at->second].views;
    if (std::ranges::find(views, who) == views.end()) views.push_back(who);
  }
  all = std::move(out);
}

// "1998-08-14"; "" when the recording does not say and only its file's time is known.
std::string day_of(const gr::RecordingFacts& f) {
  if (f.start_s == 0) return {};
  const gr::DemoClock at = gr::demo_clock(f.start_s, gr::local_utc_offset(f.start_s));
  const auto two = [](int n) { return (n < 10 ? "0" : "") + std::to_string(n); };
  return std::to_string(at.year) + "-" + two(at.month) + "-" + two(at.day);
}
std::string length_of(const gr::RecordingFacts& f) {
  if (f.duration_ms < 0) return {};
  const int64_t s = f.duration_ms / 1000;
  return std::to_string(s / 60) + (s % 60 < 10 ? ":0" : ":") + std::to_string(s % 60);
}
std::string score_text(int32_t n) { return n == gr::kNoFigure ? "null" : std::to_string(n); }

// How well a line with "vs" in it was met, for an answer.
const char* fits(int how) {
  constexpr std::array kFits = {"",
                                "both names",
                                "the file's name",
                                "within the file's name",
                                "its folder's name",
                                "part of a name"};
  return how >= 0 && static_cast<size_t>(how) < kFits.size() ? kFits[static_cast<size_t>(how)] : "";
}

// `word` starts it: its number in the last search, else its file.
std::string found_json(const Found& f, int number, const std::string& word) {
  const gr::RecordingFacts& r = f.what->facts;
  std::vector<std::string> sides, players;
  for (const gr::MatchSide& s : gr::match_sides(*f.what))
    sides.push_back(json_obj({{"name", json_str(plain(s.name))}, {"score", score_text(s.score)}}));
  for (const gr::RecordedPlayer& p : r.players)
    if (!p.spectator)
      players.push_back(json_obj({{"name", json_str(plain(p.name))},
                                  {"team", json_str(plain(p.team))},
                                  {"score", score_text(p.score)}}));
  return json_obj({{"number", json_num(number)},
                   {"game", json_str(f.in->word)},
                   {"name", json_str(r.name)},
                   {"sides", json_arr(sides)},
                   {"players", json_arr(players)},
                   {"map", json_str(r.map)},
                   {"mode", json_str(r.mode)},
                   {"date", json_str(day_of(r))},
                   {"length", json_str(length_of(r))},
                   {"server", json_str(plain(r.server))},
                   {"event", json_str(plain(r.event))},
                   {"folder", json_str(r.folder)},
                   {"eyes", json_str(plain(r.recorder))},
                   {"views", json_strs(f.views)},
                   {"bytes", json_num(static_cast<long long>(r.bytes))},
                   {"fits", json_str(fits(f.how))},
                   {"here", json_bool(f.site.empty())},
                   {"at", json_str(f.site.empty() ? r.path : f.shown)},
                   {"playable", json_bool(f.in->unplayable.empty())},
                   {"play", json_str("secli demos play " + word)}});
}

std::string found_text(const Found& f, int number) {
  const gr::RecordingFacts& r = f.what->facts;
  std::string out = std::to_string(number) + ". ";
  const auto side = [](const std::string& name, int32_t score) {
    return plain(name) + (score == gr::kNoFigure ? "" : " " + std::to_string(score));
  };
  std::string who;
  for (const gr::MatchSide& s : gr::match_sides(*f.what))
    who += (who.empty() ? "" : " vs ") + side(s.name, s.score);
  size_t more = 0, shown = 0;
  if (who.empty())
    for (const gr::RecordedPlayer& p : r.players) {
      if (p.spectator) continue;
      if (shown++ < kNamesShown)
        who += (who.empty() ? "" : ", ") + side(p.name, p.score);
      else
        more++;
    }
  if (more > 0) who += " and " + std::to_string(more) + " more";
  out += (who.empty() ? r.name : who) + "\n  ";
  std::vector<std::string> facts = {f.in->title};
  for (std::string word : {r.map, r.mode, day_of(r), length_of(r), plain(r.event)})
    if (!word.empty()) facts.push_back(std::move(word));
  if (f.views.size() > 1)
    facts.push_back(std::to_string(f.views.size()) + " players' views");
  else if (!r.recorder.empty())
    facts.push_back(plain(r.recorder) + "'s view");
  if (f.how > 1) facts.push_back("(" + std::string(fits(f.how)) + ")");
  std::string where = f.site.empty() ? "here: " + r.path : r.name;
  if (!f.site.empty() && !r.folder.empty()) where = r.folder + "/" + where;
  facts.push_back(where);
  for (const std::string& word : facts) out += "  " + word;
  return out + "\n";
}

fs::path found_file(const gc::Ctx& ctx) { return fs::path(ctx.places.state) / kFoundFile; }

void keep_found(const gc::Ctx& ctx, const std::vector<Kept>& all, const std::string& line) {
  std::vector<std::string> rows;
  rows.reserve(all.size());
  for (const Kept& k : all)
    rows.push_back(json_obj({{"game", json_str(k.game)},
                             {"path", json_str(k.path)},
                             {"name", json_str(k.name)},
                             {"site", json_str(k.site)},
                             {"from", json_str(k.from)},
                             {"how", json_num(k.how)}}));
  std::error_code ec;
  fs::create_directories(ctx.places.state, ec);
  const std::string text = json_obj({{"line", json_str(line)}, {"demos", json_arr(rows)}});
  write_bytes(found_file(ctx), {reinterpret_cast<const uint8_t*>(text.data()), text.size()});
}

std::vector<Kept> read_found(const gc::Ctx& ctx) {
  std::vector<Kept> out;
  std::string text, error;
  ge::core::JsonNode all;
  if (!gc::read_text(found_file(ctx), text) || !ge::core::parse_json(text, all, error)) return out;
  const ge::core::JsonNode* demos = all.find("demos");
  const ge::core::JsonNode* line = all.find("line");
  if (demos == nullptr || line == nullptr) return out;
  for (const ge::core::JsonNode& d : demos->items) {
    const auto word = [&](const char* key) {
      const ge::core::JsonNode* v = d.find(key);
      return v == nullptr ? std::string() : v->text;
    };
    const ge::core::JsonNode* how = d.find("how");
    out.push_back({word("game"), word("path"), word("name"), word("site"), line->text,
                   how == nullptr ? 0 : static_cast<int>(how->number()), word("from")});
  }
  return out;
}

int order_of(const std::string& word) {
  constexpr std::pair<std::string_view, int> kOrders[] = {
      {"", -gr::kByDate},          {"newest", -gr::kByDate}, {"oldest", gr::kByDate},
      {"name", gr::kByName},       {"map", gr::kByMap},      {"longest", -gr::kByLength},
      {"shortest", gr::kByLength}, {"seen", -gr::kBySeen},   {"favourites", -gr::kByFavourite}};
  for (const auto& [name, order] : kOrders)
    if (same(name, word)) return order;
  return 0;
}

// The sites to ask in place of the player's, when the command line says: `--source`, `--known`.
std::optional<std::string> sites_asked(const gc::Ctx& ctx, GameDemos& g) {
  if (ctx.has("here")) return "";
  if (ctx.has("source")) return ctx.flag("source");
  if (!ctx.has("known")) return std::nullopt;
  return with_known_sites(g);
}

int cmd_demos_find(gc::Ctx& ctx) {
  if (!gc::need_places(ctx)) return 1;
  const std::string line = search_line(ctx);
  if (line.empty() && !ctx.has("game") && !ctx.has("here"))
    return gc::refuse(ctx, 2, "demos find takes what you look for",
                      "secli demos find 9 vs dr, or --map=dm3 --player=ann --date=1998");
  const int order = order_of(ctx.flag("sort"));
  if (order == 0)
    return gc::refuse(ctx, 2, "--sort=" + ctx.flag("sort") + " is no order",
                      "--sort=newest, oldest, name, map, longest, shortest, seen or favourites");
  int exit = 0;
  std::vector<std::string> not_added;
  const Games games = open_games(ctx, exit, not_added);
  if (games.empty()) return exit;
  for (const std::string& w : gr::site_words(ctx.flag("source"))) {
    std::string why;
    const bool good = std::ranges::any_of(games, [&](const auto& g) {
      gr::RecordingSite site;
      const gr::SiteReading how = cl::site_reading(std::string(g->game->id), {});
      return gr::read_site(w, site, why, &how);
    });
    if (!good) {
      std::string said = "--source=";
      said.append(w).append(": ").append(why);
      return gc::refuse(ctx, 2, said, "secli demos sources");
    }
  }
  for (const auto& g : games) {
    open_library(*g, sites_asked(ctx, *g));
    g->library.run_now();
  }
  const bool whole =
      ctx.has("here") || ask_sites(games, line, gc::seconds_flag(ctx, "wait", kWaitS));
  std::vector<Found> all;
  for (const auto& g : games) search(*g, line, order, all);
  std::ranges::stable_sort(all, [order](const Found& a, const Found& b) {
    if (a.how != b.how) return a.how < b.how;
    return gr::stands_before(*a.what, *b.what, order, a.in->marks.find(a.what->facts),
                             b.in->marks.find(b.what->facts));
  });
  // A copy of one file in two of his folders is one demo.
  std::set<std::pair<std::string, uint64_t>> files;
  std::erase_if(all, [&files](const Found& f) {
    const gr::RecordingFacts& r = f.what->facts;
    return f.site.empty() && !files.emplace(r.name, r.bytes).second;
  });
  if (!ctx.has("each")) fold_views(all);
  const size_t found = all.size();
  // A player who keeps no sources has only his folders, and a demo he asks for is seldom there.
  const bool no_source =
      std::ranges::all_of(games, [](const auto& g) { return g->net.sites().empty(); });
  if (found == 0 && no_source && !ctx.has("known") && !ctx.has("here") && !ctx.has("source")) {
    ctx.flags["known"] = "1";
    return cmd_demos_find(ctx);
  }
  size_t most = kShown;
  if (ctx.has("limit"))
    most = static_cast<size_t>(std::max(1, std::atoi(ctx.flag("limit").c_str())));
  if (all.size() > most) all.resize(most);
  std::vector<Kept> kept;
  kept.reserve(all.size());
  for (const Found& f : all)
    kept.push_back({f.in->word, f.what->facts.path, f.what->facts.name, f.site, line, f.how});
  keep_found(ctx, kept, line);

  std::vector<std::string> rows, sites;
  std::string text;
  for (size_t i = 0; i < all.size(); i++) {
    rows.push_back(found_json(all[i], static_cast<int>(i) + 1, std::to_string(i + 1)));
    text += found_text(all[i], static_cast<int>(i) + 1);
  }
  size_t asked = 0;
  for (const auto& g : games)
    for (const gr::NetSite& s : g->net.sites()) {
      using State = gr::NetSite::State;
      const bool failed = s.state == State::failed, late = s.state == State::asking;
      asked++;
      sites.push_back(json_obj({{"game", json_str(g->word)},
                                {"source", json_str(s.words)},
                                {"demos", json_num(static_cast<long long>(s.count))},
                                {"answered", json_bool(!failed && !late)},
                                {"why", json_str(late ? "it has not answered yet" : s.why)}}));
      if (failed) text += "! " + s.shown + " could not be asked: " + s.why + "\n";
      if (late) text += "! " + s.shown + " has not answered yet\n";
    }
  for (const auto& g : games)
    if (!g->unplayable.empty()) text += "! " + g->unplayable + "\n";
  std::string next;
  if (!all.empty())
    next = no_source && !ctx.has("here")
               ? "secli demos play <number> plays it; the same search with --known asks the public "
                 "archives too"
               : "secli demos play <number> fetches it if need be and plays it";
  else if (!whole)
    next = "the same again with --wait=300: some sources had not answered";
  else if (!ctx.has("known") && !ctx.has("here") && !ctx.has("source"))
    next = "the same with --known asks the public archives we know of too";
  else
    next = "fewer words, or secli demos sources add <address>";
  return gc::answer(
      ctx,
      json_obj({{"demos", json_arr(rows)},
                {"shown", json_num(static_cast<long long>(all.size()))},
                {"found", json_num(static_cast<long long>(found))},
                {"sources", json_arr(sites)},
                {"complete", json_bool(whole)},
                {"not_added", json_strs(not_added)}}),
      text,
      found == 0
          ? "no demo fits" + (line.empty() ? "" : ": " + line)
          : std::to_string(found) + (found == 1 ? " demo" : " demos") +
                (all.size() < found ? ", " + std::to_string(all.size()) + " shown" : "") + ", " +
                std::to_string(asked) + (asked == 1 ? " source" : " sources") + " asked",
      next);
}

// `found[at]`, brought here when it is at a site, and from then on one of the player's own. False
// with the refusal made.
bool bring(gc::Ctx& ctx, std::vector<Kept> found, size_t at, Picked& out, int& exit) {
  const Kept k = found[at];
  out.number = static_cast<int>(at) + 1;
  out.how = k.how;
  out.in = open_game(ctx, word_of(ctx, k.game));
  std::error_code ec;
  out.from = k.site.empty() ? k.from : k.site;
  if (k.site.empty()) {
    out.file = k.path;
    if (fs::exists(k.path, ec)) return true;
    exit = gc::refuse(ctx, 1, k.path + " is no longer there", "secli demos find " + k.line);
    return false;
  }
  GameDemos& g = *out.in;
  open_library(g, k.site);
  g.net.look_for(k.line);
  g.net.open(now_s());
  const double until = now_s() + gc::seconds_flag(ctx, "wait", kFetchS);
  bool asked = false;
  std::string why;
  while (why.empty()) {
    g.net.step();
    out.file = g.net.file_of(k.path);
    if (!out.file.empty()) {
      out.others = g.net.files_of(k.path);
      std::erase(out.others, out.file);
      found[at].path = out.file;
      found[at].from = std::exchange(found[at].site, {});
      keep_found(ctx, found, k.line);
      return out.fetched = true;
    }
    if (!asked && g.net.site_of(k.path) >= 0) {
      g.net.fetch(k.path);
      asked = true;
    } else if (!asked && g.net.settled()) {
      for (const gr::NetSite& s : g.net.sites()) why = s.why;
      if (why.empty()) why = "it is no longer listed there";
    }
    if (const gr::NetFetch f = g.net.fetching(k.path); f.state == gr::NetFetch::State::failed)
      why = f.why;
    if (now_s() >= until) why = "it did not come in time";
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
  exit = gc::refuse(ctx, 1, k.name + " could not be fetched: " + why, "secli demos find " + k.line);
  return false;
}

// The game a file is of: `first` when it is one of its own, else the one that reads it.
std::unique_ptr<GameDemos> game_of_file(const gc::Ctx& ctx, std::unique_ptr<GameDemos> first,
                                        const std::string& file) {
  const auto takes = [&file](const profiles::GameProfile& p) {
    const std::vector<std::string> kinds(p.demo_extensions.begin(), p.demo_extensions.end());
    gr::RecordingFacts f;
    std::string why;
    return ge::vfs::named_as(fs::path(file).filename().string(), kinds) &&
           cl::list_demo_file(file, &cl::adapter_of(p), f, why) != cl::ListedDemo::other_game;
  };
  // With no game played yet the CLI's own is the shell, which has no packs: the game itself then.
  const bool shell = base_game(first->ctx).game != first->game->id;
  if (!shell && takes(*first->game)) return first;
  for (const gc::GameWord& w : gc::games_served(ctx.spec))
    if (const profiles::GameProfile* p = profiles::find_game(w.value); p != nullptr && takes(*p))
      return open_game(ctx, &w);
  return first;
}

}  // namespace

namespace demos {

bool pick(gc::Ctx& ctx, const char* command, Picked& out, int& exit) {
  if (ctx.words.size() != 1) {
    exit = gc::refuse(ctx, 2,
                      std::string(command) +
                          " takes one demo: its number in the last search, its "
                          "name or its file",
                      "secli demos find <what you look for>");
    return false;
  }
  const std::string& word = ctx.words[0];
  const std::vector<Kept> found = read_found(ctx);
  size_t number = 0;
  const auto read = std::from_chars(word.data(), word.data() + word.size(), number);
  const bool is_number = read.ptr == word.data() + word.size() && number > 0;
  if (is_number && number <= found.size()) return bring(ctx, found, number - 1, out, exit);
  auto own = open_game(ctx, nullptr);
  if (const fs::path file = find_demo_file(own->ctx, word); !file.empty()) {
    std::error_code ec;
    out.file = fs::absolute(file, ec).string();
    out.in = game_of_file(ctx, std::move(own), out.file);
    return true;
  }
  const auto named = [&word](const std::string& name) {
    return same(name, word) || same(fs::path(name).stem().string(), word);
  };
  for (size_t i = 0; i < found.size(); i++)
    if (named(found[i].name)) return bring(ctx, found, i, out, exit);
  std::vector<std::string> not_added;
  Games games = open_games(ctx, exit, not_added);
  if (games.empty()) return false;
  for (auto& g : games) {
    open_library(*g, "");
    g->library.run_now();
    for (const gr::RecordingRef& r : g->library.rows()->list)
      if (named(r->facts.name)) {
        out.file = r->facts.path;
        out.in = std::move(g);
        return true;
      }
  }
  exit = gc::refuse(
      ctx, 1,
      is_number ? "the last search found no demo " + word : "no recording is called '" + word + "'",
      "secli demos find " + (is_number ? "<what you look for>" : word));
  return false;
}

std::string missing_for(const GameDemos& g, const gr::RecordingFacts& f) {
  if (!g.unplayable.empty()) return g.unplayable;
  if (f.map.empty()) return {};
  cl::SearchPath files;
  std::string why;
  if (!cl::open_game_dir(g.at.basedir, g.at.game, files, why, profiles::content_of(*g.game), true))
    return why;
  return cl::holds_map(files, *g.game, f.map)
             ? ""
             : "its map, " + f.map + ", is not in your " + g.title + " files";
}

}  // namespace demos

namespace {

int cmd_demos_fetch(gc::Ctx& ctx) {
  if (!gc::need_places(ctx)) return 1;
  Picked p;
  int exit = 0;
  if (!pick(ctx, "demos fetch", p, exit)) return exit;
  return gc::answer(ctx,
                    json_obj({{"file", json_str(p.file)},
                              {"game", json_str(p.in->word)},
                              {"others", json_strs(p.others)},
                              {"fetched", json_bool(p.fetched)}}),
                    p.file, p.fetched ? "the demo is here" : "the demo was here already",
                    "secli demos play " + ctx.words[0]);
}

int cmd_demos_watch(gc::Ctx& ctx) {
  if (!gc::need_places(ctx)) return 1;
  Picked p;
  int exit = 0;
  if (!pick(ctx, "demos play", p, exit)) return exit;
  gr::RecordingFacts f;
  std::string why;
  if (cl::list_demo_file(p.file, &cl::adapter_of(*p.in->game), f, why) != cl::ListedDemo::read &&
      !ctx.has("anyway"))
    return gc::refuse(ctx, 1, p.file + " does not play: " + why, "secli demos find (pick another)");
  if (why = missing_for(*p.in, f); !why.empty() && !ctx.has("anyway"))
    return gc::refuse(ctx, 1, "the demo is at " + p.file + ", but " + why,
                      "put what is missing in place, or --anyway starts it all the same");
  std::vector<std::string> argv = {ge::server::program_path(ctx.flag("bin", ctx.self_dir), "se")};
  for (std::string& word : game_words(p.in->ctx)) argv.push_back(std::move(word));
  argv.insert(argv.end(), {"-playdemo", p.file});
  // Through the eyes of everybody who recorded it, when this is one player's view.
  const bool dry = ctx.has("dry-run");
  if (!dry && !fs::exists(argv[0]))
    return gc::refuse(ctx, 1, argv[0] + " is not there",
                      "build it, or pass --bin=<the folder holding se>");
  MatchViews views;
  if (!f.recorder.empty() && !ctx.has("one"))
    views = find_views(ctx, p, f,
                       dry              ? Beside::leave
                       : ctx.has("all") ? Beside::bring_all
                                        : Beside::bring,
                       gc::seconds_flag(ctx, "wait", kViewsS));
  for (size_t i = 1; i < views.all.size(); i++)
    argv.insert(argv.end(), {"-playdemo", views.all[i].file});
  std::string line;
  for (const std::string& w : argv)
    line += (line.empty() ? "" : " ") + (w.find(' ') == std::string::npos ? w : "'" + w + "'");
  long pid = 0;
  if (!dry) {
    const std::string log = (fs::path(ctx.places.logs) / "demo.log").string();
    std::error_code ec;
    fs::create_directories(ctx.places.logs, ec);
    if (!ge::server::spawn_detached(argv, "", log, pid, why))
      return gc::refuse(ctx, 1, why, "read " + log);
  }
  f.path = p.file;
  f.name = fs::path(p.file).filename().string();
  Found one{.in = p.in.get(),
            .what = gr::make_recording(
                f, [](std::string_view s) { return plain(s); }, 0),
            .how = p.how};
  std::vector<std::string> files;
  for (const MatchView& v : views.all) {
    one.views.push_back(v.player);
    files.push_back(v.file);
  }
  std::string text = found_text(one, p.number);
  text.erase(0, text.find(". ") + 2);
  if (views.all.size() > 1) {
    text += "  seen by";
    for (const MatchView& v : views.all) text += (&v == views.all.data() ? " " : ", ") + v.player;
    text += " (JUMP switches; secli logs demo names one that could not be joined)\n";
  }
  if (views.left > 0)
    text += "  not looked into: " + std::to_string(views.left) +
            " recordings beside it at its source, " + std::to_string((views.left_bytes >> 20) + 1) +
            " MB, some perhaps of this match" +
            (views.too_many ? " (--all fetches them)"
             : dry          ? " (played, they are fetched)"
                            : "") +
            "\n";
  return gc::answer(
      ctx,
      json_obj({{"file", json_str(p.file)},
                {"others", json_strs(p.others)},
                {"views", json_strs(files)},
                {"beside", json_obj({{"recordings", json_num(static_cast<long long>(views.left))},
                                     {"bytes", json_num(static_cast<long long>(views.left_bytes))},
                                     {"brought", json_num(static_cast<long long>(views.brought))},
                                     {"failed", json_num(static_cast<long long>(views.failed))},
                                     {"too_many", json_bool(views.too_many)}})},
                {"pid", json_num(pid)},
                {"command", json_str(line)},
                {"demo", found_json(one, p.number, ctx.words[0])}}),
      text + (dry ? line + "\n" : ""),
      dry ? "would start the game to play it (--dry-run: nothing started)" : "playing " + p.file,
      "secli logs demo says what it did");
}

// `demo_sources` of one game, and those we know of.
int list_sources(gc::Ctx& ctx) {
  int exit = 0;
  std::vector<std::string> not_added, rows, known;
  const Games games = open_games(ctx, exit, not_added);
  if (games.empty()) return exit;
  std::string text;
  size_t count = 0;
  for (const auto& g : games) {
    if (!gc::load_player(g->ctx, g->player, true, false)) g->player = gc::Player{};
    const std::vector<std::string> his = gr::site_words(g->setting("demo_sources"));
    text += g->title + "\n";
    if (his.empty()) text += "  none added\n";
    for (const std::string& w : his) {
      rows.push_back(json_obj({{"game", json_str(g->word)}, {"source", json_str(w)}}));
      text += "  " + w + "\n";
      count++;
    }
    for (const gr::KnownSite& k : cl::known_sites(std::string(g->game->id))) {
      const bool has = std::ranges::find(his, k.words) != his.end();
      known.push_back(json_obj({{"game", json_str(g->word)},
                                {"source", json_str(k.words)},
                                {"what", json_str(k.what)},
                                {"added", json_bool(has)}}));
      if (!has) text += "  can be added: " + k.words + "\n    " + k.what + "\n";
    }
  }
  return gc::answer(
      ctx, json_obj({{"sources", json_arr(rows)}, {"known", json_arr(known)}}), text,
      std::to_string(count) + (count == 1 ? " source" : " sources"),
      "secli demos sources add <address> --game=<word>: hub:<host>, relay:<host>:<port>, "
      "archive:<item> or github:<owner>/<repository>");
}

int change_sources(gc::Ctx& ctx, bool add) {
  const std::string named = ctx.flag("game");
  if (!named.empty() && word_of(ctx, named) == nullptr)
    return gc::refuse(ctx, 2, "--game=" + named + " is no game here",
                      "name one of " + gc::game_words_text(ctx.spec));
  const std::string& typed = ctx.words[1];
  const auto g = open_game(ctx, nullptr);
  if (!g->unplayable.empty()) return gc::refuse(ctx, 1, g->unplayable, "secli games find");
  if (!gc::load_player(g->ctx, g->player, true, false)) {
    ctx.out = g->ctx.out;
    return 1;
  }
  std::vector<std::string> all = gr::site_words(g->setting("demo_sources"));
  gr::RecordingSite site;
  std::string why;
  const gr::SiteReading how = cl::site_reading(std::string(g->game->id), {});
  const bool good = gr::read_site(typed, site, why, &how);
  const std::string words = good ? site.words : typed;
  const auto at = std::ranges::find(all, words);
  if (add && !good) return gc::refuse(ctx, 2, typed + ": " + why, "secli demos sources");
  if (add != (at == all.end()))
    return gc::refuse(
        ctx, 1,
        words + (add ? " is a source already" : " is no source of ") + (add ? "" : g->title),
        "secli demos sources");
  if (add)
    all.push_back(words);
  else
    all.erase(at);
  std::string value;
  for (const std::string& s : all) value += (value.empty() ? "" : ";") + s;
  std::vector<std::string> args = {"settings", "set", "demo_sources", value, "--json"};
  for (const auto& [name, v] : g->ctx.flags)
    if (name != "json") args.push_back("--" + name + (v.empty() ? "" : "=" + v));
  std::string said;
  if (const int rc = gc::run(ctx.spec, args, said, ctx.self_dir); rc != 0) {
    ge::core::JsonNode j;
    std::string error;
    if (ge::core::parse_json(said, j, error) && j.find("error") != nullptr)
      said = j.find("error")->text;
    return gc::refuse(ctx, rc, said, "secli settings demo_sources");
  }
  return gc::answer(
      ctx,
      json_obj(
          {{"game", json_str(g->word)}, {"source", json_str(words)}, {"sources", json_strs(all)}}),
      words, add ? "added to " + g->title + "'s sources" : "no longer a source of " + g->title,
      "secli demos find <what you look for>");
}

int cmd_demos_sources(gc::Ctx& ctx) {
  if (!gc::need_places(ctx)) return 1;
  if (ctx.words.empty()) return list_sources(ctx);
  const bool add = ctx.words[0] == "add";
  if (ctx.words.size() != 2 || (!add && ctx.words[0] != "remove"))
    return gc::refuse(ctx, 2, "demos sources lists them, or takes add or remove and one address",
                      "secli demos sources add archive:<item> --game=quake");
  return change_sources(ctx, add);
}

}  // namespace

void add_demo_finder(gc::Spec& s) {
  add_demo_video(s);
  s.commands.push_back({"demos play", "<number|name|file>",
                        "watch a demo in the window: one of the last search (fetched first when it "
                        "is at a source), or a recording by its name or file. One player's view is "
                        "joined by the others' of its match, looked for beside it at its source",
                        "demos play 1", "shooters_edge", cmd_demos_watch});
  s.commands.push_back(
      {"demos find", "[<words>]",
       "demos found in your folders and at your sources by what they are, as DEMOS "
       "finds them: names, a map, a player, a team, a day, \"9 vs dr\" for who met",
       "demos find 9 vs dr", "shooters_edge", cmd_demos_find});
  s.commands.push_back({"demos fetch", "<number|name>",
                        "a demo of the last search brought from its source into your demos",
                        "demos fetch 1", "shooters_edge", cmd_demos_fetch});
  s.commands.push_back({"demos sources", "[add|remove <address>]",
                        "the sites on the net each game's demos are looked for at, and the public "
                        "archives that can be added; an address is hub:<host>, "
                        "relay:<host>:<port>, archive:<item at archive.org> or "
                        "github:<owner>/<repository>",
                        "demos sources add github:someone/demos --game=quake3", "shooters_edge",
                        cmd_demos_sources});
  const gc::Flag wait = {"wait", "<s>", "the most seconds to wait for the sources"};
  s.command_flags.push_back(
      {"demos find",
       {{"game", "<word|all>", "one game's (default: every game you have)"},
        {"map", "<name>", "played on this map"},
        {"player", "<name>", "with this player in it"},
        {"team", "<name>", "with this team or clan in it"},
        {"mode", "<word>", "duel, 2on2, 4on4, ffa, ctf ..."},
        {"server", "<name>", "recorded on this server"},
        {"date", "<day>", "1998, 1998-08, 1998-08-14, 1998..2001, today"},
        {"event", "<name>", "a cup's or a league's name"},
        {"score", "<n|a-b>", "somebody's score, or the result"},
        {"sort", "<order>",
         "newest (the default), oldest, name, map, longest, shortest, seen, favourites"},
        {"limit", "<n>", "the most shown (default 20)"},
        {"source", "<address>", "this source alone, in place of yours"},
        {"each", "", "every recording by itself, several of one match too"},
        {"known", "", "the public archives we know of too, added or not"},
        {"here", "", "your own folders alone: nothing is asked on the net"},
        wait}});
  const gc::Flag which = {"game", "<word>", "the game it is of, for one named by its name"};
  s.command_flags.push_back({"demos fetch", {which, wait}});
  s.command_flags.push_back(
      {"demos play",
       {which,
        wait,
        {"one", "", "this recording alone, without the match's other views"},
        {"all", "", "every view looked for, however much lies beside it at its source"},
        {"anyway", "", "start the game though the demo's map or the game's files are missing"},
        {"dry-run", "", "say what would be started, start nothing"}}});
  s.command_flags.push_back(
      {"demos sources",
       {{"game", "<word|all>",
         "whose (default: every game's to list, the played one's to change)"}}});
}

}  // namespace shooters_edge::cli
