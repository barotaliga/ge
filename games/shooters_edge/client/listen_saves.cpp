// The listen server's saves (listen.hpp): what keeps a game from being saved, the save and the
// autosave, a game loaded from a save or from its text.
//
// ge:summary The listen server's saves: save, autosave, load, the save as text
// ge:keywords listen-server listen_save listen_load autosave save-text load-ahead
// ge:skill shooter progs
// ge:test tests/shooters_edge_listen_test.cpp
#include "prof/zones.hpp"
#include "shooters_edge/client/listen.hpp"
#include "shooters_edge/client/remix.hpp"

#include <algorithm>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <string_view>
#include <utility>
#include <vector>

#include "core/num.hpp"
#include "progs/layout.hpp"
#include "progs/vm.hpp"
#include "server/net_restart.hpp"
#include "shooter/client.hpp"
#include "shooters_edge/classic/app/q2_fx_switches.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/client/client_module.hpp"
#include "shooters_edge/q1/defs/q1_arms.hpp"
#include "shooters_edge/server/announce.hpp"
#include "shooters_edge/server/baseline_mod.hpp"
#include "shooters_edge/server/campaign_save.hpp"
#include "shooters_edge/server/commands.hpp"
#include "shooters_edge/server/game_module.hpp"
#include "shooters_edge/server/mod_match.hpp"

namespace sb = ge::shooterbots;
#include "shooters_edge/client/listen_internal.hpp"

namespace shooters_edge::client {

namespace pg = ge::progs;

using namespace detail::listen;

namespace {

// The map a save names, read for its load and handed to the listen only once the load is good.
struct LoadAhead {
  const SearchPath* files = nullptr;
  std::unique_ptr<LoadedMap> map;
};

bool load_ahead(void* ctx, const std::string& name, sv::MapSpec& out, std::string& error) {
  LoadAhead& a = *static_cast<LoadAhead*>(ctx);
  if (!a.map || a.map->name != name) {
    if (a.files == nullptr) {
      error = "the game is built wrong: it has no files to read maps/" + name + ".bsp from";
      return false;
    }
    a.map = load_named_map(*a.files, name, error);
    if (!a.map) return false;
  }
  out = a.map->spec;
  return true;
}

// A saved game loaded by `load` (our save or the classic text) as the game now playing; the game
// before it is left playing when the load fails.
template <class Load>
bool load_game(Listen& l, const pg::Progs& progs, const ListenOptions& opt,
               std::unique_ptr<LoadedMap> map, Load load) {
  LoadAhead ahead{opt.files, std::move(map)};
  sv::CampaignOptions co = campaign_options(l, opt);
  co.load = load_ahead;
  co.load_ctx = &ahead;
  auto host = std::make_unique<sv::Campaign>();
  if (!load(*host, co)) return false;
  host->opt.load = campaign_map;
  host->opt.load_ctx = &l;
  close_match(l);
  l.campaign_host = std::move(host);
  l.progs = &progs;
  l.opt = opt;
  l.failed.clear();
  l.next.reset();
  l.map = std::move(ahead.map);
  l.party.reset();  // a save carries no companions (a coop game is never saved)
  l.companion_coop = false;
  campaign_entered(l);
  l.map_changed = true;  // the window draws the save's map
  // The player's commands go on from the saved sequence.
  l.sequence = l.server->sv.clients[0].last_sequence;
  return true;
}

}  // namespace

std::string listen_save_problem(const Listen& l) {
  if (const sv::RunnerCalls* c = runner_calls(l); c != nullptr && c->save_problem != nullptr)
    return c->save_problem(l.rules->rules);
  if (!l.campaign_host || l.server == nullptr) return "Only a single-player game can be saved.";
  if (l.campaign.end != LevelEnd::none) return "Can't save now: the level is over.";
  if (l.companion_coop && l.party && party_size(*l.party) > 0)
    return "Can't save while a companion is with you. Send it away with removebot, then save.";
  return sv::campaign_save_problem(*l.campaign_host);
}

bool listen_save(const Listen& l, std::vector<uint8_t>& out, std::string& error,
                 int64_t saved_unix) {
  error = listen_save_problem(l);
  if (!error.empty()) {
    error = "save: " + error;
    return false;
  }
  if (const sv::RunnerCalls* c = runner_calls(l); c != nullptr && c->save != nullptr)
    return c->save(l.rules->rules, out, error, saved_unix);
  return sv::campaign_save(*l.campaign_host, out, error, saved_unix);
}

bool listen_load_rules_save(Listen& l, const sv::GameModule& game, const ListenOptions& opt,
                            std::span<const uint8_t> bytes, std::string_view name,
                            std::string& error) {
  const std::string map_name =
      game.save_map != nullptr ? game.save_map(bytes, name, error) : std::string();
  if (map_name.empty()) {
    if (error.empty()) error = std::string(game.name) + "'s rules keep no saves of their own";
    return false;
  }
  if (opt.files == nullptr) {
    error = "the game is built wrong: it has no files to read maps/" + map_name + ".bsp from";
    return false;
  }
  std::unique_ptr<LoadedMap> map = load_named_map(*opt.files, map_name, error);
  if (!map) return false;
  if (l.match && l.host && listen_module(l) != nullptr &&
      std::string_view(listen_module(l)->id) == game.id) {  // onto its game playing
    l.host->load.assign(bytes.begin(), bytes.end());
    l.host->load_name = name;
    const bool ok = listen_change(l, std::move(map), error);
    l.host->load.clear();
    if (!ok) return false;
  } else {  // a new game on the save's map
    l.party.reset();
    l.companion_coop = false;
    close_match(l);
    l.campaign_host.reset();
    l.opt = opt;
    l.map = std::move(map);
    l.load.assign(bytes.begin(), bytes.end());
    l.load_name = name;
    const bool ok = start_map(l, error);
    l.load.clear();
    if (!ok) return false;
  }
  l.map_changed = true;  // the window draws the save's map
  if (const sv::RunnerCalls* c = runner_calls(l); c != nullptr && c->last_sequence != nullptr)
    l.sequence = std::max(l.sequence, c->last_sequence(l.rules->rules, 0));  // his commands go on
  return true;
}

std::vector<uint8_t> listen_take_autosave(Listen& l) {
  const sv::RunnerCalls* c = runner_calls(l);
  if (c == nullptr || c->take_autosave == nullptr) return {};
  return c->take_autosave(l.rules->rules);
}

bool listen_load(Listen& l, const pg::Progs& progs, const ListenOptions& opt,
                 std::span<const uint8_t> bytes, std::string_view name, std::string& error,
                 std::unique_ptr<LoadedMap> map) {
  if (!load_game(l, progs, opt, std::move(map),
                 [&](sv::Campaign& c, const sv::CampaignOptions& co) {
                   return sv::campaign_load(c, progs, co, bytes, name, error);
                 }))
    return false;
  l.entered_at = l.server->sv.base_time;  // his level time from the map's start
  return true;
}

bool listen_save_text(const Listen& l, std::string& out, std::string& error) {
  error = listen_save_problem(l);
  if (!error.empty()) {
    error = "save: " + error;
    return false;
  }
  if (l.opt.save_text == nullptr) {
    error = "save: This game keeps no text save.";
    return false;
  }
  return l.opt.save_text(*l.campaign_host, out, error);
}

bool listen_load_text(Listen& l, const pg::Progs& progs, const ListenOptions& opt,
                      std::string_view text, std::string_view name, std::string& error,
                      std::unique_ptr<LoadedMap> map) {
  if (opt.load_text == nullptr) {
    error = "load: This game keeps no text save.";
    return false;
  }
  if (!load_game(l, progs, opt, std::move(map),
                 [&](sv::Campaign& c, const sv::CampaignOptions& co) {
                   return opt.load_text(c, progs, co, text, name, opt.player, error);
                 }))
    return false;
  // The text keeps no start: his level time from the settled start of the map.
  l.entered_at = sv::kSettleFrames * sv::kSettleSeconds + 1.0;
  return true;
}

}  // namespace shooters_edge::client
