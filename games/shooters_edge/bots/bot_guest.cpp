// Another game's own bots opened as guests on a match's seats (see the header).
//
// ge:summary Another game's own bots opened as guests on a match's seats from that game's install
// ge:keywords cr_bots guest-bots bot_guest_open guest-files other-install
// ge:skill shooterbots bots
// ge:test tests/shooters_edge_q3_guest_test.cpp
#include "shooters_edge/bots/bot_guest.hpp"

#include <filesystem>
#include <memory>
#include <span>
#include <vector>

#include "shooters_edge/bots/bot_module.hpp"
#include "shooters_edge/classic/content/profile.hpp"

namespace shooters_edge::bots {

namespace cc = ge::classic::content;

bool bot_guest_open(BotSeats& b, std::string_view game, const std::string& basedir,
                    const cc::SearchPath* host, std::string& said) {
  b.guest_game.clear();
  b.guest_files = GuestFiles{};
  if (game.empty()) return true;
  const cc::Profile* profile = cc::find_profile(game);
  const BotModule* mind = nullptr;
  for (const BotModule* m : bot_modules())
    if (game == m->id && m->guest != nullptr) mind = m;
  const std::string who = profile != nullptr ? std::string(profile->what) : std::string(game);
  if (profile == nullptr || mind == nullptr) {
    said = who + "'s bots cannot join this match: this version has none of theirs to lend.";
    return false;
  }
  if (basedir.empty()) {
    said = who + "'s bots need " + who + " installed: set the folder it is installed in.";
    return false;
  }
  auto own = std::make_shared<cc::SearchPath>();
  std::string error;
  if (!cc::open_game_dir(basedir, "", *own, error, *profile)) {
    said = who + "'s bots cannot join this match: " + error;
    return false;
  }
  b.guest_game = std::string(game);
  b.guest_files.folder = (std::filesystem::path(basedir) / profile->base_dir).string();
  b.guest_files.read = [own, host](std::string_view name, std::string& bytes) {
    // The map played is the match's own, whatever the guest's game holds by that name.
    const bool map = name.starts_with("maps/") && name.ends_with(".bsp");
    const cc::SearchPath* first = map && host != nullptr ? host : own.get();
    const cc::SearchPath* then = first == own.get() ? host : own.get();
    std::vector<uint8_t> store;
    std::span<const uint8_t> found = cc::find_file(*first, name, store);
    if (found.empty() && then != nullptr) found = cc::find_file(*then, name, store);
    if (found.empty()) return false;
    bytes.assign(reinterpret_cast<const char*>(found.data()), found.size());
    return true;
  };
  return true;
}

}  // namespace shooters_edge::bots
