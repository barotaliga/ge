// What Discord is told of the game played, and its answers taken (discord_presence.hpp).
//
// ge:summary The words of a match for Discord, its join's one form, asks answered, the settings
// ge:keywords discord rich-presence activity_of join_words read_join_words cl_discord ordinal
// ge:skill services shooter
#include "shooters_edge/client/window/discord_presence.hpp"

#include <algorithm>
#include <cctype>
#include <iterator>
#include <utility>

#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/classic/glyph_caption.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/demo_board.hpp"
#include "shooters_edge/client/window/cvar_layers.hpp"

namespace shooters_edge::client {
namespace {

namespace sv = ge::services;

constexpr int64_t kTellEveryUs = 1'000'000;
constexpr int64_t kAskWaitsUs = 60'000'000;
constexpr size_t kAsksMost = 8;
constexpr std::string_view kJoinForm = "se1";  // the join's words' first, for a later form's sake

// Another's words fit to show: plain letters, no longer than `most`.
std::string shown(std::string_view text, size_t most) {
  std::string out;
  for (const char c : ge::classic::plain_text(text))
    if (c >= ' ' && c <= '~') out += c;
  const size_t from = out.find_first_not_of(' ');
  if (from == std::string::npos) return {};
  out = out.substr(from, most);
  out.erase(out.find_last_not_of(' ') + 1);
  return out;
}

std::string ordinal(int n) {
  const int ten = n % 100;
  const char* end = ten >= 11 && ten <= 13 ? "th"
                    : n % 10 == 1          ? "st"
                    : n % 10 == 2          ? "nd"
                    : n % 10 == 3          ? "rd"
                                           : "th";
  return std::to_string(n) + end;
}

int number_told(const DemoState& s, std::string_view key) {
  for (const auto& [name, value] : s.serverinfo)
    if (name == key) return std::atoi(value.c_str());
  return 0;
}

void take_teams(Playing& p) {
  std::ranges::stable_sort(p.teams, std::ranges::greater{}, &PlayingTeam::score);
  // One side alone is a match with teams on and nobody else there yet.
  if (p.teams.size() < 2) p.teams.clear();
}

// Discord's applications are numbered with 17 to 20 figures.
bool app_id(std::string_view id) {
  return id.size() >= 17 && id.size() <= 20 &&
         std::ranges::all_of(id, [](char c) { return c >= '0' && c <= '9'; });
}

bool same_name(std::string_view a, std::string_view b) {
  return std::ranges::equal(
      a, b, [](unsigned char x, unsigned char y) { return std::tolower(x) == std::tolower(y); });
}

std::string match_line(const Playing& p) {
  std::string line = mode_words(p.mode);
  if (p.watching) return line.empty() ? "Watching a match" : "Watching: " + line;
  if (line.empty()) line = "In a match";
  if (!p.scored) return line;
  if (!p.teams.empty()) {
    for (size_t i = 0; i < p.teams.size() && i < 4; i++)
      line += ", " + shown(p.teams[i].name, 16) + " " + std::to_string(p.teams[i].score);
    return line;
  }
  line += ", " + std::to_string(p.score) + (p.score == 1 ? " frag" : " frags");
  if (p.players > 1) line += ", " + ordinal(p.place) + " of " + std::to_string(p.players);
  return line;
}

}  // namespace

void playing_told(Playing& p, const ge::net::Status& st, std::string_view me) {
  p.map = st.map;
  p.mode = st.mode;
  p.locked = st.locked;
  p.most = st.max_players;
  p.watching = p.scored = false;
  p.players = 0;
  for (const ge::net::StatusPlayer& r : st.players) {
    const bool watches = (r.flags & ge::net::kPlayerSpectator) != 0;
    if (!watches) p.players++;
    if (r.name != me || p.scored) continue;
    p.watching = watches;
    p.scored = !watches;
    p.score = r.score;
  }
  p.place = 1 + static_cast<int>(std::ranges::count_if(st.players, [&](const auto& r) {
              return (r.flags & ge::net::kPlayerSpectator) == 0 && r.score > p.score;
            }));
  p.teams.clear();
  for (const ge::net::StatusTeam& t : st.teams) p.teams.push_back({t.name, t.score});
  take_teams(p);
}

void playing_told(Playing& p, const DemoState& s) {
  const DemoBoard b = board_now(s);
  p.map = b.map;
  p.title = b.title;
  p.mode = b.mode;
  p.locked = number_told(s, "needpass") % 2 != 0 || number_told(s, "g_needpass") != 0;
  p.most = s.max_clients;
  for (const char* key : {"maxclients", "sv_maxclients"})
    p.most = std::max(p.most, number_told(s, key));
  p.watching = p.scored = false;
  p.players = 0;
  for (const menu::ScoreRow& r : b.board.rows) {
    if (!r.spectator) p.players++;
    if (!r.local) continue;
    p.watching = r.spectator;
    p.scored = !r.spectator;
    p.score = r.score;
  }
  p.watching = p.watching || s.following;
  p.scored = p.scored && !p.watching;
  p.place = 1 + static_cast<int>(std::ranges::count_if(b.board.rows, [&](const auto& r) {
              return !r.spectator && r.score > p.score;
            }));
  p.teams.clear();
  for (const DemoTeamScore& t : b.teams) p.teams.push_back({t.name, t.score});
  take_teams(p);
}

std::string mode_words(std::string_view mode) {
  static constexpr std::pair<std::string_view, std::string_view> kWords[] = {
      {"1on1", "Duel"},
      {"duel", "Duel"},
      {"ffa", "Free for all"},
      {"tdm", "Team deathmatch"},
      {"teams", "Team deathmatch"},
      {"ctf", "Capture the flag"},
      {"1fctf", "One flag"},
      {"oneflag", "One flag"},
      {"overload", "Overload"},
      {"harvester", "Harvester"},
      {"coop", "Cooperative"},
      {"single", "Single player"},
  };
  for (const auto& [name, words] : kWords)
    if (name == mode) return std::string(words);
  return shown(mode, 24);
}

std::string join_words(const Playing& p) {
  if (p.doing != Playing::Doing::match && p.doing != Playing::Doing::coop) return {};
  if (p.locked || p.id.empty() || p.server.port == 0 || ge::net::private_host(p.server)) return {};
  if (p.server.family != ge::net::Family::ipv4 && p.server.family != ge::net::Family::ipv6)
    return {};
  return std::string(kJoinForm) + " " + p.id + " " + ge::net::to_string(p.server);
}

std::optional<GameJoin> read_join_words(std::string_view words) {
  const size_t first = words.find(' ');
  const size_t second = first == std::string_view::npos ? first : words.find(' ', first + 1);
  if (second == std::string_view::npos || words.substr(0, first) != kJoinForm) return {};
  GameJoin j{.game = std::string(words.substr(first + 1, second - first - 1))};
  if (ge::classic::content::find_profile(j.game) == nullptr ||
      !ge::net::parse_address(words.substr(second + 1), j.server))
    return {};
  // Said back the same way, so nothing rides along.
  if (join_words({.doing = Playing::Doing::match, .id = j.game, .server = j.server}) != words)
    return {};
  return j;
}

sv::Activity activity_of(const Playing& p, int64_t since_ms, std::string_view party,
                         bool joinable) {
  using Doing = Playing::Doing;
  sv::Activity a;
  a.start_ms = since_ms;
  a.details = shown(p.game, 48);
  const std::string map = shown(p.map, 32), title = shown(p.title, 40);
  const bool campaign = p.doing == Doing::single || p.doing == Doing::coop;
  if (a.details.empty()) {
    a.details = "In the menu";
    return a;
  }
  if (p.doing == Doing::menu) {
    a.state = "In the menu";
    return a;
  }
  if (!map.empty() && p.doing != Doing::demo)
    a.details += campaign && !title.empty() ? ": " + title + " (" + map + ")" : ": " + map;
  switch (p.doing) {
    case Doing::single:
      a.state = "Single player";
      return a;
    case Doing::demo:
      a.state = map.empty() ? "Watching a demo" : "Watching a demo on " + map;
      return a;
    case Doing::broadcast:
      a.state = "Watching a broadcast";
      return a;
    case Doing::coop:
      a.state = "Cooperative";
      break;
    default:
      a.state = match_line(p);
  }
  if (party.empty() || p.most <= 0) return a;
  a.party_id = party;
  a.party_size = std::max(1, p.players);
  a.party_max = std::max(a.party_size, p.most);
  if (joinable && a.party_size < a.party_max) a.join_secret = join_words(p);
  return a;
}

DiscordPresence::DiscordPresence(MakeLink make) : make_(std::move(make)) {
  if (!make_) make_ = [] { return sv::discord_os_link(); };
}
DiscordPresence::~DiscordPresence() = default;

void DiscordPresence::add_settings(ge::console::Console& con) {
  ge::console::CvarLayer shell(con.cvars(), kLayerShell);
  con.cvars().bind(
      {.name = "cl_discord",
       .fallback = "2",
       .flags = ge::console::kArchive,
       .help = "Whether your friends on Discord see what you play. It needs the Discord app "
               "running on this computer and the game's own Discord number (cl_discord_app).",
       .kind = ge::console::CvarKind::integer,
       .min = 0,
       .max = 2,
       .values = "0: nothing is shown; 1: the game, the map and the score; 2: that, and friends "
                 "may ask to join you on a server they can reach (the default)",
       .related = "cl_discord_app discord"},
      &show_);
  con.cvars().bind({.name = "cl_discord_app",
                    .fallback = std::string(kDiscordApp),
                    .flags = ge::console::kArchive,
                    .help = "The number Discord knows this game by, from its developer portal. It "
                            "is public, never a password.",
                    .kind = ge::console::CvarKind::text,
                    .values = "NUMBER: the application's number, 17 to 20 figures (ours is the "
                              "default); \"\": none, so nothing is shown on Discord",
                    .related = "cl_discord discord"},
                   &app_);
  con.add_command("discord",
                  "discord [accept|refuse] [name]: Lets a friend who asked on Discord join your "
                  "game, or turns them away: the one named, or the one who has waited longest. "
                  "Alone it says what Discord shows.",
                  [this](ge::console::Console& c, const ge::console::Args& a) {
                    if (a.size() < 2)
                      c.print(status());
                    else if (a[1] == "accept" || a[1] == "refuse")
                      c.print(answer(a[1] == "accept", a.size() > 2 ? a.rest(1) : ""));
                    else
                      c.print("Usage: discord [accept|refuse] [name]");
                  });
  con.set_command_related("discord", "cl_discord cl_discord_app connect");
}

bool DiscordPresence::due(int64_t now_us) const {
  return discord_ != nullptr && (told_us_ < 0 || now_us - told_us_ >= kTellEveryUs);
}

void DiscordPresence::set_playing(const Playing& p, int64_t now_us, int64_t unix_ms) {
  told_us_ = now_us;
  // A new map, another server or another thing to do begins the clock again; a score does not.
  std::string here = std::to_string(static_cast<int>(p.doing)) + " " + p.id + " " + p.map + " " +
                     (p.server.port != 0 ? ge::net::to_string(p.server) : "");
  if (here != here_) {
    here_ = std::move(here);
    since_ms_ = unix_ms;
  }
  playing_ = p;
  // Two friends on one server are one party, named by the server with its address hidden; a match
  // on this computer is a party of its own.
  const std::string party = p.server.port != 0
                                ? "se" + std::to_string(ge::net::address_hash(p.server))
                                : "se-own" + std::to_string(since_ms_);
  if (discord_ != nullptr) discord_->set_activity(activity_of(p, since_ms_, party, show_ == 2));
}

void DiscordPresence::restart() {
  asks_.clear();
  told_us_ = -1;
  discord_.reset();
  running_app_ = app_;
  if (app_id(app_))
    discord_ = std::make_unique<sv::Discord>(sv::DiscordConfig{.client_id = app_}, make_());
}

void DiscordPresence::take(const sv::Event& e, int64_t now_us, Told& told) {
  if (e.kind == sv::EventKind::join_asked) {
    std::string name = shown(e.text, 32);
    if (name.empty()) name = "A friend";
    const auto had = std::ranges::find(asks_, e.user, &Ask::user);
    if (had != asks_.end()) {
      had->until_us = now_us + kAskWaitsUs;
      return;
    }
    if (asks_.size() >= kAsksMost) return;
    told.said.push_back(name +
                        " asks on Discord to join your game. Type \"discord accept\" to let them "
                        "in, or \"discord refuse\".");
    asks_.push_back({e.user, std::move(name), now_us + kAskWaitsUs});
  } else if (e.kind == sv::EventKind::join_requested) {
    if (std::optional<GameJoin> j = read_join_words(e.text))
      told.join = std::move(j);
    else
      told.said.emplace_back("That game on Discord could not be joined: it does not say where.");
  } else if (e.kind == sv::EventKind::connection_lost) {
    asks_.clear();  // the app that asked is gone, and the asks with it
  }
}

DiscordPresence::Told DiscordPresence::frame(int64_t now_us) {
  Told told;
  if (show_ == 0) {
    if (discord_ != nullptr) discord_.reset();
    asks_.clear();
    running_app_.clear();
    return told;
  }
  if (app_ != running_app_ || (discord_ == nullptr && app_id(app_))) restart();
  if (!app_.empty() && !app_id(app_) && complained_ != app_) {
    complained_ = app_;
    told.said.emplace_back(
        "cl_discord_app is not a Discord application's number: it has 17 to 20 figures.");
  }
  if (discord_ == nullptr) return told;
  std::vector<sv::Event> events;
  discord_->poll(now_us, events);
  for (const sv::Event& e : events) take(e, now_us, told);
  std::erase_if(asks_, [&](const Ask& a) {
    if (now_us < a.until_us) return false;
    discord_->answer_join(a.user, false);
    told.said.push_back(a.name + " waited a minute and was not let in.");
    return true;
  });
  return told;
}

std::string DiscordPresence::answer(bool let_in, std::string_view name) {
  if (asks_.empty()) return "Nobody is asking to join on Discord.";
  auto who = asks_.begin();
  if (!name.empty()) {
    who = std::ranges::find_if(asks_, [&](const Ask& a) { return same_name(a.name, name); });
    if (who == asks_.end()) return shown(name, 32) + " is not asking to join on Discord.";
  }
  const Ask ask = *who;
  asks_.erase(who);
  if (discord_ == nullptr || discord_->answer_join(ask.user, let_in) != sv::Result::ok)
    return "Discord is not running, so " + ask.name + " got no answer.";
  return let_in ? ask.name + " can join you now." : ask.name + " was turned away.";
}

std::string DiscordPresence::status() const {
  if (show_ == 0) return "Discord is off: cl_discord 1 or 2 shows your friends what you play.";
  if (discord_ == nullptr)
    return "Discord shows nothing: the game has no Discord number (cl_discord_app).";
  if (!discord_->connected()) return "The Discord app was not found on this computer.";
  const sv::Activity a = activity_of(playing_, 0, "se", show_ == 2);
  std::string line = "Discord shows " + shown(discord_->user().name, 32) + " in " + a.details;
  if (!a.state.empty()) line += " (" + a.state + ")";
  line += a.join_secret.empty() ? ". Friends cannot ask to join here."
                                : ". Friends may ask to join you.";
  for (const Ask& ask : asks_) line += " " + ask.name + " is asking.";
  return line;
}

}  // namespace shooters_edge::client
