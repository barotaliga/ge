// THE CAMPAIGN HOST: a single-player program's game as the window plays it, made, run and saved by
// the game whose program it is (its client row's `CampaignRow`, set in `ListenOptions::campaign`;
// Quake's: q1/client/q1_campaign.hpp). The listen (listen.hpp) holds one in place of a match while
// a campaign plays and asks it, never the game's own server, for:
//
// - the rules playing this map (`rules`) and how many maps were started (`maps_started`: a change
//   moves it on, and the listen then enters the new map);
// - a frame over the frame's packets (`frame`), the host's frame length (`step`), a new game in
//   place (`restart`), coop turned on or off (`set_coop`);
// - the program and the lines the next map starts with (`next_map`), read when the host's loader
//   asks the listen for that map;
// - its saves (`save_problem`, `save`, `save_text`) and what a coop door opens on (`game`);
// - THE COMPANIONS beside the player in coop (`add_companion`, `remove_companion`, `companion`,
//   `companions`, `companion_packets`, `enter`): their packets go into each frame after the
//   player's.
//
// ge:summary The campaign host a game's row makes for the listen: rules, frames, saves, companions
// ge:keywords campaign-host campaign_host campaign-row single-player campaign-save companions
// ge:keywords coop-party listen-campaign maps-started campaign-step
// ge:skill shooter progs
// ge:test tests/shooters_edge_listen_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "shooter/pmove.hpp"
#include "shooterbots/aim.hpp"
#include "shooters_edge/client/files.hpp"
#include "shooters_edge/server/rules_runner.hpp"

namespace ge::progs {
struct Progs;
}  // namespace ge::progs

namespace shooters_edge::client {

struct Listen;
struct ListenOptions;
struct LoadedMap;

inline constexpr int kPartyMost = 7;  // companions at most (a coop game's eight players)

struct CampaignHost {
  virtual ~CampaignHost() = default;
  // The rules playing this map.
  virtual server::RulesRunner& rules() = 0;
  // Maps started, ever (a new game, a change, a restart each count one).
  virtual size_t maps_started() const = 0;
  // The host's frame, s.
  virtual double step() const = 0;
  // One frame over `count` packets (the player's first, then the companions'). False with `error`
  // when the game cannot go on.
  virtual bool frame(const ge::shooter::Packet* packets, int count, std::string& error) = 0;
  // A new game on `map` in place (the console's `map`). False with `error`.
  virtual bool restart(const std::string& map, std::string& error) = 0;
  virtual void set_coop(bool on) = 0;
  // The program the next map runs (null: the one playing), the lines it starts with, and the files
  // its models are sized from (null: kept), set as the host's loader reads that map.
  virtual void next_map(const ge::progs::Progs* program, std::vector<std::string> every_map,
                        const SearchPath* files) = 0;
  virtual const ge::progs::Progs* program() const = 0;
  // Why the game cannot be saved now (empty: it can), its save, and its classic text save (false
  // with `error` when it keeps none).
  virtual std::string save_problem() const = 0;
  virtual bool save(std::vector<uint8_t>& out, std::string& error, int64_t saved_unix) const = 0;
  virtual bool save_text(std::string& out, std::string& error) const = 0;
  // What a coop door opens on (the row's own game, `CampaignDoor::open`).
  virtual void* game() = 0;

  // THE COMPANIONS. How many are seated; the name in `slot` (null: none there).
  virtual int companions() const = 0;
  virtual const std::string* companion(int slot) const = 0;
  // One of `skill` seated now on `map`: its slot, or -1 with `error`.
  virtual int add_companion(const server::MapSpec& map, ge::shooterbots::AimSkill skill,
                            bool helper, uint32_t seed, std::string& error) = 0;
  // The highest one let go: its slot, or -1 when none is seated.
  virtual int remove_companion() = 0;
  virtual void clear_companions() = 0;
  // A map entered: every companion made afresh on it (a map none can walk sends them away, said in
  // `error`).
  virtual void enter(const server::MapSpec& map, std::string& error) = 0;
  // Their packets for this frame appended to `out` (a stuck one starts again).
  virtual void companion_packets(const server::RulesCommon& s, int msec,
                                 std::vector<ge::shooter::Packet>& out) = 0;
};

// A save read into a new campaign: our save's bytes, or the classic text (`text`).
struct CampaignSave {
  std::span<const uint8_t> bytes;
  std::string_view text;
  bool is_text = false;
  std::string_view name;
  double entered_at = 0;  // out: the player's level time the loaded game starts from
};

// A game's campaigns (its client row's; `ListenOptions::campaign`).
struct CampaignRow {
  // A new game of `progs` on `map` (read by the listen's loader), the player in slot 0. Null
  // with `error`.
  std::unique_ptr<CampaignHost> (*start)(Listen& l, const ge::progs::Progs& progs,
                                         const ListenOptions& opt, const std::string& map,
                                         std::string& error) = nullptr;
  // A saved game read; the map it names, read on the way, handed back in `map`. Null with `error`
  // (the game playing is left as it was).
  std::unique_ptr<CampaignHost> (*load)(Listen& l, const ge::progs::Progs& progs,
                                        const ListenOptions& opt, CampaignSave& save,
                                        std::unique_ptr<LoadedMap>& map,
                                        std::string& error) = nullptr;
  bool text_saves = false;  // it reads and writes the classic text save
};

}  // namespace shooters_edge::client
