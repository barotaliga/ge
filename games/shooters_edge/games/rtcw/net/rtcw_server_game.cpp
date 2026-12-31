// The game's one server (rtcw_server_game.hpp): each call goes to the program chosen.
//
// ge:summary Return to Castle Wolfenstein's server game: the settings and words of both programs,
// ge:summary each call handed to the one that plays
// ge:keywords rtcw server-game dispatch rules words campaign match
// ge:skill net
// ge:test tests/rtcw_match_dedicated_test.cpp
#include "shooters_edge/games/rtcw/net/rtcw_server_game.hpp"

#include <cstdint>
#include <cstdlib>
#include <iterator>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#include "console/cvar.hpp"
#include "gen3/server_names.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_release.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_dedicated.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_match_dedicated.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_match_remix.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_tv.hpp"
#include "shooters_edge/net/rules_settings.hpp"
#include "shooters_edge/net/shared_masters.hpp"

namespace shooters_edge::net {

namespace gs = ge::server;

namespace {

struct Chosen {
  const gs::ServerGame* plays = nullptr;
  void* game = nullptr;
};

Chosen& of(void* g) { return *static_cast<Chosen*>(g); }
const Chosen& of(const void* g) { return *static_cast<const Chosen*>(g); }

// What both programs do, by the pointer to it in the core's table: called on the one chosen, or
// nothing done where that one has no such call.
template <auto kCall>
struct Hand;
template <class R, class... A, R (*gs::ServerGame::*kCall)(void*, A...)>
struct Hand<kCall> {
  static R on(void* game, A... a) {
    const auto call = of(game).plays->*kCall;
    if (call != nullptr) return call(of(game).game, a...);
    if constexpr (!std::is_void_v<R>) return R{};
  }
};
template <class R, class... A, R (*gs::ServerGame::*kCall)(const void*, A...)>
struct Hand<kCall> {
  static R on(const void* game, A... a) {
    const auto call = of(game).plays->*kCall;
    if (call != nullptr) return call(static_cast<const void*>(of(game).game), a...);
    if constexpr (!std::is_void_v<R>) return R{};
  }
};

// The first map is another classic game's (rtcw_match_remix.hpp): the campaign has none by its
// name.
bool is_other_games(const gs::ServerConfig& config) {
  RtcwOtherMaps others;
  ge::console::Cvars settings;
  rtcw_other_maps_bind(settings, others);
  for (const auto& [name, value] : config.rules)
    if (!value.empty() && settings.find(name) != nullptr)
      settings.set(name, value, ge::console::Source::local);
  if (!others.on) return false;
  namespace content = ge::classic::content;
  content::SearchPath files;
  std::string error;
  const content::Profile* own = content::find_profile("rtcw");
  if (own == nullptr || !content::open_game_dir(config.root, config.mod, files, error, *own, false))
    return false;
  std::vector<uint8_t> store;
  return content::find_file(files, "maps/" + config.map + ".bsp", store).empty() &&
         rtcw_other_map(others, config.map, store);
}

void* create(const gs::ServerConfig& config, std::string& error) {
  auto chosen = std::make_unique<Chosen>();
  chosen->plays = rtcw_is_match(config) ? &rtcw_match_game() : &rtcw_campaign_game();
  chosen->game = chosen->plays->create(config, error);
  return chosen->game != nullptr ? chosen.release() : nullptr;
}

void destroy(void* game) {
  const std::unique_ptr<Chosen> chosen(&of(game));
  chosen->plays->destroy(chosen->game);
}

gs::LobbyPhase phase(const void* game) {
  const Chosen& c = of(game);
  return c.plays->phase != nullptr ? c.plays->phase(c.game) : gs::LobbyPhase::match;
}

constexpr gs::GameWord kMatchWords[] = {
    {"map", "map <map> [<setting> <value>]...: Plays that multiplayer map, with those settings.",
     nullptr, "devmap status"},
    {"devmap", "devmap <map>: Plays that map with the cheats on.", nullptr, "map sv_cheats"},
    {"addbot",
     "addbot <name> [skill 1-4] [axis|allies] [class]: Lets a bot into the match. What is not said "
     "is chosen for the side that needs it.",
     nullptr, "kick bot_minplayers g_spSkill"},
    {"start_match", "start_match: Starts the match that waits for its players.", nullptr,
     "reset_match"},
    {"reset_match", "reset_match: Takes the match back to its warmup.", nullptr, "start_match"},
    {"swap_teams", "swap_teams: Changes the two sides over and starts the match again.", nullptr,
     "reset_match"},
};

template <class T>
std::vector<T> joined(std::span<const T> a, std::span<const T> b) {
  std::vector<T> out(a.begin(), a.end());
  out.insert(out.end(), b.begin(), b.end());
  return out;
}

gs::ServerGame made() {
  gs::ServerGame s = rtcw_campaign_game();
  s.title = "Shooter's Edge playing Return to Castle Wolfenstein";
  s.max_clients = gs::kMaxClients;
  static const std::vector<gs::GameWord> words = [&s] {
    std::vector<gs::GameWord> own(s.words, s.words + s.word_count);
    for (gs::GameWord& w : own) w.also = nullptr;  // `map` is a match's word here
    return joined<gs::GameWord>(own, kMatchWords);
  }();
  s.words = words.data();
  s.word_count = int(words.size());
  static const std::vector<gs::GameRule> rules = [&s] {
    std::vector<gs::GameRule> own(s.rules, s.rules + s.rule_count);
    for (gs::GameRule& r : own)
      if (std::string_view(r.name) == "g_gameskill") {
        r.help =
            "How hard the campaign is, from the next level on; in a match, how much the packs "
            "lying about give.";
        r.fallback = nullptr;
        r.values =
            "empty: as usual (the default); the campaign: 0: easiest, 1: as usual, 2: hard, 3: "
            "hardest; a match: 1: most, to 4: least, 3 as usual";
      }
    s.rules = own.data();
    return joined<gs::GameRule>(own, rules_own_settings("rtcw", s));
  }();
  s.rules = rules.data();
  s.rule_count = int(rules.size());
  s.names = ge::gen3::kServerSettingNames;
  s.name_count = int(std::size(ge::gen3::kServerSettingNames));
  s.command_names = ge::gen3::kServerCommandNames;
  s.command_name_count = int(std::size(ge::gen3::kServerCommandNames));
  s.data_folder = shared_data;
  s.shared_game = "rtcw";
  s.create = create;
  s.destroy = destroy;
  s.frame_seconds = Hand<&gs::ServerGame::frame_seconds>::on;
  s.frame = Hand<&gs::ServerGame::frame>::on;
  s.seated = Hand<&gs::ServerGame::seated>::on;
  s.people = Hand<&gs::ServerGame::people>::on;
  s.rest = Hand<&gs::ServerGame::rest>::on;
  s.hash = Hand<&gs::ServerGame::hash>::on;
  s.phase = phase;
  s.console_lines = Hand<&gs::ServerGame::console_lines>::on;
  s.console = Hand<&gs::ServerGame::console>::on;
  s.quit = Hand<&gs::ServerGame::quit>::on;
  s.drop_error = Hand<&gs::ServerGame::drop_error>::on;
  s.crash = Hand<&gs::ServerGame::crash>::on;
  s.maps = Hand<&gs::ServerGame::maps>::on;
  s.status = Hand<&gs::ServerGame::status>::on;
  s.fill_status = Hand<&gs::ServerGame::fill_status>::on;
  s.match_report = Hand<&gs::ServerGame::match_report>::on;
  s.demo_match = Hand<&gs::ServerGame::demo_match>::on;
  s.demo_game = Hand<&gs::ServerGame::demo_game>::on;
  s.rule_now = Hand<&gs::ServerGame::rule_now>::on;
  s.configured = Hand<&gs::ServerGame::configured>::on;
  s.serve = Hand<&gs::ServerGame::serve>::on;
  s.net_frame = Hand<&gs::ServerGame::net_frame>::on;
  // The broadcast is the match's; the campaign's program has none.
  s.tv_frame = Hand<&gs::ServerGame::tv_frame>::on;
  s.tv_keyframe = Hand<&gs::ServerGame::tv_keyframe>::on;
  s.tv_commands = Hand<&gs::ServerGame::tv_commands>::on;
  s.player_view = Hand<&gs::ServerGame::player_view>::on;
  rtcw_tv_watch_hooks(s);
  return s;
}

}  // namespace

const gs::ServerGame& rtcw_server_game() {
  static const gs::ServerGame game = made();
  return game;
}

server::RtcwGameRules& rtcw_server_rules(void* game) {
  const Chosen& c = of(game);
  return c.plays == &rtcw_match_game() ? rtcw_match_serve(c.game).rules
                                       : rtcw_campaign_serve(c.game).rules;
}

bool rtcw_is_match(const gs::ServerConfig& config) {
  if (config.map.starts_with("mp_") || is_other_games(config)) return true;
  const auto type = config.rules.find("g_gametype");
  if (type == config.rules.end()) return false;
  const int asked = std::atoi(type->second.c_str());
  return asked >= ge::classic::kRtcwGameObjective && asked <= ge::classic::kRtcwGameCaptureHold;
}

}  // namespace shooters_edge::net
