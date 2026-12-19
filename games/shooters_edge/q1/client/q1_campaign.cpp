// Quake's campaign host for the listen (q1_campaign.hpp states what it does).
//
// ge:summary Quake's campaign host: the campaign's frames, saves, text saves and co-op party
// ge:keywords q1-campaign campaign_options campaign-host load-ahead text-save companions
// ge:skill shooter progs
// ge:test tests/shooters_edge_listen_test.cpp
#include "shooters_edge/q1/client/q1_campaign.hpp"

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "shooters_edge/client/listen_internal.hpp"
#include "shooters_edge/q1/client/q1_coop_party.hpp"
#include "shooters_edge/q1/server/campaign.hpp"
#include "shooters_edge/q1/server/campaign_save.hpp"
#include "shooters_edge/q1/server/q1_save.hpp"

namespace shooters_edge::client {

using namespace detail::listen;

namespace {

struct Q1Campaign final : CampaignHost {
  sv::Campaign c;
  std::unique_ptr<Party> party;  // the companions (null when none was ever seated)

  sv::RulesRunner& rules() override { return c.server; }
  size_t maps_started() const override { return c.history.size(); }
  double step() const override { return sv::kCampaignStep; }
  bool frame(const sh::Packet* packets, int count, std::string& error) override {
    return sv::campaign_frame(c, packets, count, error);
  }
  bool restart(const std::string& map, std::string& error) override {
    return sv::campaign_change(c, sv::MapChange::new_game, map, error);
  }
  void set_coop(bool on) override { sv::campaign_set_coop(c, on); }
  void next_map(const pg::Progs* program, std::vector<std::string> every_map,
                const SearchPath* files) override {
    if (files != nullptr) c.opt.server.model_ctx = const_cast<SearchPath*>(files);
    if (program != nullptr) c.progs = program;
    c.opt.every_map = std::move(every_map);
  }
  const pg::Progs* program() const override { return c.progs; }
  std::string save_problem() const override { return sv::campaign_save_problem(c); }
  bool save(std::vector<uint8_t>& out, std::string& error, int64_t saved_unix) const override {
    return sv::campaign_save(c, out, error, saved_unix);
  }
  bool save_text(std::string& out, std::string& error) const override {
    return sv::q1_save_text(c, out, error);
  }
  void* game() override { return &c; }

  int companions() const override { return party ? party_size(*party) : 0; }
  const std::string* companion(int slot) const override {
    if (!party || slot < 0 || slot >= sh::kMaxClients) return nullptr;
    const std::unique_ptr<PartyMate>& m = party->mates[static_cast<size_t>(slot)];
    return m ? &m->name : nullptr;
  }
  int add_companion(const sv::MapSpec& map, sb::AimSkill skill, bool helper, uint32_t seed,
                    std::string& error) override {
    if (!party) {
      party = std::make_unique<Party>();
      party->seed = seed;
    }
    return party_add(*party, c, map, skill, error, helper);
  }
  int remove_companion() override {
    int last = 0;
    for (int i = 1; party && i < sh::kMaxClients; i++)
      if (party->mates[static_cast<size_t>(i)]) last = i;
    if (!party || !party_remove(*party, c)) return -1;
    return last;
  }
  void clear_companions() override { party.reset(); }
  void enter(const sv::MapSpec& map, std::string& error) override {
    if (party) party_enter(*party, c, map, error);
  }
  void companion_packets(const sv::RulesCommon& s, int msec,
                         std::vector<sh::Packet>& out) override {
    if (!party || party_size(*party) == 0) return;
    party_packets(*party, s, msec, out);
    for (const int slot : party->stranded)  // a helper stuck: a new start (party.hpp)
      c.server.client_command(slot, "kill");
  }
};

// The campaign's options as the listen plays it: its seed, its files, the remix and the
// window's lines, each next map read through the listen's loader.
sv::CampaignOptions campaign_options(Listen& l, const ListenOptions& opt) {
  sv::CampaignOptions co;
  co.server.seed = opt.seed;
  co.server.loop.max_edicts = 1024;
  co.server.loop.move.speedjump = kListenSpeedJump;
  co.load = campaign_map;
  co.load_ctx = &l;
  if (opt.files != nullptr) {
    co.server.model_bounds = &search_path_model_bounds;
    co.server.model_ctx = const_cast<SearchPath*>(opt.files);
    co.server.localized = localized_text(*opt.files);
    co.wide_models = true;  // a game's own maps: the bounds its program sizes its movers by
  }
  co.registered = opt.registered;
  co.episodes = opt.episodes;
  co.settings = opt.arsenal;
  co.every_map = opt.arsenal;
  // The remix told to everyone who joins the coop game (`remix_info_lines`), as on a match.
  co.every_map.insert(co.every_map.end(), opt.remix_info.begin(), opt.remix_info.end());
  co.settings.push_back("sv_rjump 1");  // the rocket jump helpers, as on the window's match
  co.settings.push_back("sv_rrjump 1");
  co.settings.insert(co.settings.end(), opt.console.begin(), opt.console.end());
  return co;
}

std::unique_ptr<CampaignHost> start(Listen& l, const pg::Progs& progs, const ListenOptions& opt,
                                    const std::string& map, std::string& error) {
  auto h = std::make_unique<Q1Campaign>();
  if (!sv::campaign_new_game(h->c, progs, campaign_options(l, opt), map, error)) return nullptr;
  sv::campaign_join(h->c, 0, opt.player);
  return h;
}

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

std::unique_ptr<CampaignHost> load(Listen& l, const pg::Progs& progs, const ListenOptions& opt,
                                   CampaignSave& save, std::unique_ptr<LoadedMap>& map,
                                   std::string& error) {
  LoadAhead ahead{opt.files, std::move(map)};
  sv::CampaignOptions co = campaign_options(l, opt);
  co.load = load_ahead;
  co.load_ctx = &ahead;
  auto h = std::make_unique<Q1Campaign>();
  const bool ok = save.is_text
                      ? sv::q1_load_text(h->c, progs, co, save.text, save.name, opt.player, error)
                      : sv::campaign_load(h->c, progs, co, save.bytes, save.name, error);
  map = std::move(ahead.map);
  if (!ok) return nullptr;
  h->c.opt.load = campaign_map;
  h->c.opt.load_ctx = &l;
  // A text save keeps no start: his level time from the settled start of the map; ours from the
  // map's start.
  save.entered_at =
      save.is_text ? sv::kSettleFrames * sv::kSettleSeconds + 1.0 : h->c.server->sv.base_time;
  return h;
}

}  // namespace

const CampaignRow kQ1CampaignRow{.start = &start, .load = &load, .text_saves = true};

sv::Campaign* q1_campaign(Listen& l) {
  auto* h = dynamic_cast<Q1Campaign*>(l.campaign_host.get());
  return h != nullptr ? &h->c : nullptr;
}

const sv::Campaign* q1_campaign(const Listen& l) {
  const auto* h = dynamic_cast<const Q1Campaign*>(l.campaign_host.get());
  return h != nullptr ? &h->c : nullptr;
}

Party* q1_party(Listen& l) {
  auto* h = dynamic_cast<Q1Campaign*>(l.campaign_host.get());
  return h != nullptr ? h->party.get() : nullptr;
}

}  // namespace shooters_edge::client
