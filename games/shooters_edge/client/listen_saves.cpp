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
#include "shooters_edge/server/announce.hpp"
#include "shooters_edge/server/baseline_mod.hpp"
#include "shooters_edge/server/game_module.hpp"

namespace sb = ge::shooterbots;
#include "shooters_edge/client/listen_internal.hpp"

namespace shooters_edge::client {

namespace pg = ge::progs;

using namespace detail::listen;

namespace {

// A saved game read through the game's campaign row (our save or the classic text) as the game
// now playing; the game before it is left playing when the load fails.
bool load_game(Listen& l, const pg::Progs& progs, const ListenOptions& opt,
               std::unique_ptr<LoadedMap> map, CampaignSave& save, std::string& error) {
  const CampaignRow* row = campaign_row(opt);
  if (row == nullptr || row->load == nullptr) {
    error = "load: This game plays no single-player campaign.";
    return false;
  }
  std::unique_ptr<CampaignHost> host = row->load(l, progs, opt, save, map, error);
  if (!host) return false;
  close_match(l);
  l.campaign_host = std::move(host);
  l.progs = &progs;
  l.opt = opt;
  l.failed.clear();
  l.next.reset();
  l.map = std::move(map);
  l.companion_coop = false;  // a save carries no companions (a coop game is never saved)
  l.door_company = false;
  campaign_entered(l);
  l.map_changed = true;  // the window draws the save's map
  // The player's commands go on from the saved sequence.
  l.sequence = l.server->sv.clients[0].last_sequence;
  l.entered_at = save.entered_at;
  return true;
}

}  // namespace

std::string listen_save_problem(const Listen& l) {
  if (const sv::RunnerCalls* c = runner_calls(l); c != nullptr && c->save_problem != nullptr)
    return c->save_problem(l.rules->rules);
  if (!l.campaign_host || l.server == nullptr) return "Only a single-player game can be saved.";
  if (l.campaign.end != LevelEnd::none) return "Can't save now: the level is over.";
  if (l.companion_coop &&
      (l.campaign_host->companions() > 0 ||
       (l.door != nullptr && l.door_calls->joined != nullptr && l.door_calls->joined(l.door) > 0)))
    return "Can't save while a companion is with you. Send it away with removebot, then save.";
  return l.campaign_host->save_problem();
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
  return l.campaign_host->save(out, error, saved_unix);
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
    l.companion_coop = false;
    l.door_company = false;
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
  CampaignSave save{.bytes = bytes, .text = {}, .is_text = false, .name = name, .entered_at = 0};
  return load_game(l, progs, opt, std::move(map), save, error);
}

bool listen_save_text(const Listen& l, std::string& out, std::string& error) {
  error = listen_save_problem(l);
  if (!error.empty()) {
    error = "save: " + error;
    return false;
  }
  if (const CampaignRow* row = campaign_row(l.opt); row == nullptr || !row->text_saves) {
    error = "save: This game keeps no text save.";
    return false;
  }
  return l.campaign_host->save_text(out, error);
}

bool listen_load_text(Listen& l, const pg::Progs& progs, const ListenOptions& opt,
                      std::string_view text, std::string_view name, std::string& error,
                      std::unique_ptr<LoadedMap> map) {
  if (const CampaignRow* row = campaign_row(opt); row == nullptr || !row->text_saves) {
    error = "load: This game keeps no text save.";
    return false;
  }
  CampaignSave save{.bytes = {}, .text = text, .is_text = true, .name = name, .entered_at = 0};
  return load_game(l, progs, opt, std::move(map), save, error);
}

}  // namespace shooters_edge::client
