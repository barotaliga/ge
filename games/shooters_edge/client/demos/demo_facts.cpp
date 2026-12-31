// A recording's metadata as DEMOS lists it (demo_facts.hpp).
//
// ge:summary The facts of a demo: its own description first, else the walk through its frames
// ge:keywords demo-facts list_demo_file list_demo_bytes listed_facts own_of_file raw_name
// ge:skill replay shooter
// ge:test tests/shooters_edge_demo_library_test.cpp
#include "shooters_edge/client/demos/demo_facts.hpp"

#include <algorithm>
#include <filesystem>
#include <memory>
#include <utility>

#include "core/read_file.hpp"
#include "replay/metadata_facts.hpp"
#include "replay/metadata_own.hpp"
#include "shooters_edge/client/demos/demo_beside.hpp"
#include "shooters_edge/client/demos/demo_metadata.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "vfs/unpack.hpp"

namespace shooters_edge::client {

namespace gr = ge::replay;

namespace {

constexpr const char* kOtherGame =
    "This recording is of another game. Choose that game to watch it.";

// The module whose recordings are called `id` in the standard; null: none of this build's.
const ClientModule* module_of(std::string_view id) {
  for (const ClientModule* m : client_modules())
    if (std::ranges::find(m->metadata_games, id) != m->metadata_games.end()) return m;
  return nullptr;
}

// A demo that describes itself, listed by that when it names a game this build knows.
std::optional<ListedDemo> list_own(const md::Demo& own, const GameAdapter* game,
                                   gr::RecordingFacts& out, std::string& why) {
  const ClientModule* m = module_of(own.game.value_or(""));
  if (m == nullptr) return {};
  if (game != nullptr && m->id != game->game->id) {
    why = kOtherGame;
    return ListedDemo::other_game;
  }
  out = listed_facts(own);
  return ListedDemo::read;
}

void put_facts(gr::RecordingFacts told, gr::RecordingFacts& out) {
  told.path = std::move(out.path);
  told.name = std::move(out.name);
  told.bytes = out.bytes;
  told.written_s = out.written_s;
  told.read = out.read;
  told.why = std::move(out.why);
  out = std::move(told);
}

// What was told beside the demo, listed.
ListedDemo list_beside(gr::RecordingFacts told, const GameAdapter* game, gr::RecordingFacts& out,
                       std::string& why) {
  if (game != nullptr && told.game != game->game->id) {
    why = kOtherGame;
    return ListedDemo::other_game;
  }
  put_facts(std::move(told), out);
  return ListedDemo::read;
}

ListedDemo list_bytes(std::vector<uint8_t> bytes, DemoSelf self, std::string_view name,
                      const GameAdapter* game, gr::RecordingFacts& out, std::string& why) {
  gr::RecordingFacts told;
  if (self.whole)
    if (const auto listed = list_own(self.told, game, told, why)) {
      if (*listed == ListedDemo::read) put_facts(std::move(told), out);
      return *listed;
    }
  Demo d;
  if (game != nullptr) {  // its own reader, which says itself when the recording is another's
    if (!game->open_demo(*game, std::move(bytes), d, why))
      return d.other_game ? ListedDemo::other_game : ListedDemo::refused;
  } else if (!open_demo(std::move(bytes), d, why)) {
    why = "Not a recording this game plays: " + why;
    return ListedDemo::refused;
  }
  if (const std::unique_ptr<DemoWords> words = words_for(d, name); words != nullptr) {
    md::Demo demo;
    std::string broke;  // what was read before it stands
    read_opened_metadata(d, *words, std::move(self), demo, broke);
    told = listed_facts(demo);
  }
  if (told.map.empty()) {
    why = "The recording names no level, so there is nothing to show.";
    return ListedDemo::refused;
  }
  put_facts(std::move(told), out);
  return ListedDemo::read;
}

}  // namespace

bool plays_recordings_of(std::string_view game) { return module_of(game) != nullptr; }

gr::RecordingFacts listed_facts(const md::Demo& demo) {
  gr::RecordingFacts f = md::facts_of(demo);
  if (const ClientModule* m = module_of(f.game)) f.game = m->id;
  if (demo.start) f.start_s = date_here(*demo.start);
  // The names as the game writes them.
  const auto raw = [](const auto& list, std::string& name) {
    for (const auto& one : md::known(list))
      if (one.name == name && one.raw_name) {
        name = md::raw_bytes(*one.raw_name);
        return;
      }
  };
  raw(demo.players, f.recorder);
  const md::Match* m = md::shown_match(demo);
  for (gr::RecordedPlayer& p : f.players) {
    raw(demo.players, p.name);
    if (m != nullptr) raw(m->teams, p.team);
  }
  if (m != nullptr)
    for (gr::RecordedTeam& t : f.teams) raw(m->teams, t.name);
  return f;
}

std::vector<gr::RecordingFacts> match_facts(const md::Demo& demo) {
  std::vector<gr::RecordingFacts> out;
  md::Demo one = demo;
  for (const md::Match& m : md::known(demo.matches)) {
    one.matches = std::vector<md::Match>{m};
    gr::RecordingFacts& f = out.emplace_back(listed_facts(one));
    if (m.duration_ms)
      f.duration_ms = *m.duration_ms;
    else if (m.start_ms && m.end_ms)
      f.duration_ms = *m.end_ms - *m.start_ms;
  }
  return out;
}

ListedDemo list_demo_file(const std::string& path, const GameAdapter* game, gr::RecordingFacts& out,
                          std::string& why) {
  if (md::Demo own; md::own_of_file(path, own)) {
    gr::RecordingFacts told;
    if (const auto listed = list_own(own, game, told, why)) {
      if (*listed == ListedDemo::read) put_facts(std::move(told), out);
      return *listed;
    }
  }
  // A `.ged` is opened to see whether it says something of itself; any other demo has said it
  // above.
  constexpr std::string_view kOurs[] = {".ged", ".geds"};
  if (!demo_ending(path, kOurs))
    if (auto told = facts_beside(path)) return list_beside(std::move(*told), game, out, why);
  std::error_code ec;
  if (std::filesystem::file_size(path, ec) > ge::vfs::kUnpackLimit || ec) {
    why = ec ? "Can't read it: " + ec.message() : "It is too large for a recording.";
    return ListedDemo::refused;
  }
  std::vector<uint8_t> bytes;
  if (!ge::core::read_file(path, bytes)) {
    why = "Can't open it. Check that the game may read it.";
    return ListedDemo::refused;
  }
  DemoSelf self = demo_self(bytes);
  if (!self.says)
    if (auto told = facts_beside(path, bytes)) return list_beside(std::move(*told), game, out, why);
  return list_bytes(std::move(bytes), std::move(self),
                    std::filesystem::path(path).filename().generic_string(), game, out, why);
}

ListedDemo list_demo_bytes(std::vector<uint8_t> bytes, std::string_view name,
                           const GameAdapter* game, gr::RecordingFacts& out, std::string& why) {
  DemoSelf self = demo_self(bytes);
  return list_bytes(std::move(bytes), std::move(self), name, game, out, why);
}

}  // namespace shooters_edge::client
