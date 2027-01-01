// THE MAPS' STILLS, CACHED (docs/hub.md § Match cards): one picture a map, drawn by the game
// (spec.hpp's `HubStills::render`: Shooter's Edge's from the map's intermission camera in the
// classic look, classic enhance off) the first time a match on it is shown, then kept on disk as
// `<cache>/<game>/<map>-<key>.jpg`. The key is the game's digest of the map's file and of the code
// and settings that draw it (`HubStills::key`), so a changed map or a new build of the renderer
// makes a new still and the old one is deleted; nothing of it is ever committed. A map the content
// does not hold has no still: its card is drawn over the map's hue.
//
// A still is drawn on a worker thread of its own (the drawing takes a second or more in software),
// so a page never waits: until it is made the card shows the hue, and the next refresh the still.
// One kept from an earlier run is there at the first ask, whatever is being drawn.
// `make_waiting` draws every asked still on the caller's thread instead (the tests and the labs).
//
// NAMES FROM THE WIRE: a map's name comes from a server's status record, so it is a path only when
// it is a plain file name (letters, digits, `_`, `-`, `+`, `.`; no `..`; at most 64 bytes, and the
// game's a word); any other name is never looked up.
//
// ge:summary The maps' stills a game draws, cached on disk by a key of the map and the renderer
// ge:keywords hub stills still cache intermission-camera map-picture worker key invalidate
// ge:keywords match-card card-look content
// ge:skill net
// ge:test tests/hub_card_test.cpp
#pragma once

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "hub/api.hpp"
#include "hub/card.hpp"
#include "hub/skin.hpp"
#include "hub/spec.hpp"

namespace ge::hub {

struct StillsConfig {
  std::string cache;              // the folder the stills are kept in
  std::string content;            // the game's content (HubStills' hooks read it)
  int width = 960, height = 540;  // a still's size, and a card's
  bool thread = true;             // draw on a worker (false: only `make_waiting` draws)
  int lacking_s = 60;             // a map the content lacks, and finer letters, asked for again
  bool png = false;               // kept and sent without loss (pick_window.hpp), not as JPEG
  std::shared_ptr<std::mutex> turn = {};  // held while one is drawn: two stores never draw at once
  std::vector<std::string> left_out;  // games this hub does not show: their content is never asked
};

// Whether `name` may name a file (a map's or a game's).
bool still_name_ok(std::string_view name);

// Where a map's still stands: the content lacks the map (or it could not be drawn), it waits to be
// drawn, or it is made.
enum class StillState : uint8_t { lacking, waiting, ready };

class Stills {
 public:
  Stills(const HubStills& game, StillsConfig config);
  ~Stills();
  Stills(const Stills&) = delete;
  Stills& operator=(const Stills&) = delete;

  const StillsConfig& config() const { return config_; }
  // The still of `map` of `game` when made (null until then, and for a map the content lacks); a
  // first ask queues it.
  std::shared_ptr<const CardPicture> still(std::string_view game, std::string_view map) const;
  // Where the still stands, a first ask queueing it: `later` behind every one asked for now (a page
  // that lists maps, against a live match's card). Its pixels are read only when `still` asks.
  StillState ask(std::string_view game, std::string_view map, bool later = false) const;
  // The still's file as it is kept (empty until made).
  std::vector<uint8_t> still_file(std::string_view game, std::string_view map) const;
  // The board's look for `game` (read once); null when the game has none.
  const CardLook* look(std::string_view game) const;
  // The game's own look for the pages (read once; skin.hpp): what its `skin` hook gives, its
  // letters the board's charset when the hook leaves them out; null when it gives none. The
  // first ask has the worker ask `fine_skin`, and the skin is the finer one from when it is there
  // (asked again every `lacking_s` while more is to come); every one lives as long as this.
  const GameSkin* skin(std::string_view game) const;
  // Whether `game`'s skin may still be taken over by a finer one.
  bool fine_awaited(std::string_view game) const;
  // Whether `game`'s content holds `map`. A yes is kept; a no is asked again after `lacking_s`,
  // since the hub may have fetched the map meanwhile (`HubStills::also_read`).
  bool holds(std::string_view game, std::string_view map) const;
  // Every still asked for and not made, drawn now on this thread. The count drawn.
  int make_waiting();
  // Stills drawn and refused since the start (a status line's).
  int made() const;
  int refused() const;

 private:
  struct Entry;
  bool left_out(std::string_view game) const;
  void work();
  void wake_locked() const;
  bool holds_locked(std::string_view game, std::string_view map) const;
  void make_letters(const std::string& game);
  std::string file_of(const std::string& id, const std::string& key) const;
  bool make(Entry& e, const std::string& game, const std::string& map);

  HubStills game_;
  StillsConfig config_;
  mutable std::mutex mu_;
  mutable std::condition_variable wake_;
  mutable std::map<std::string, std::shared_ptr<Entry>> entries_;  // "<game>/<map>"
  mutable std::map<std::string, std::unique_ptr<CardLook>> looks_;
  mutable std::map<std::string, std::unique_ptr<GameSkin>> skins_;
  struct Fine {
    std::vector<std::unique_ptr<GameSkin>> skins;  // each hand-over; the last is the skin
    size_t digest = 0;                             // of what the last one was made from
    bool queued = false, done = false;
    std::chrono::steady_clock::time_point asked;
  };
  mutable std::map<std::string, Fine> fine_;
  mutable std::vector<std::string> letters_;  // the games whose letters wait, before any still
  struct Held {
    bool held = false;
    std::string key;
    std::chrono::steady_clock::time_point asked;
  };
  mutable std::map<std::string, Held> held_;        // "<game>/<map>"
  mutable std::vector<std::string> queue_, later_;  // `later_` is drawn when `queue_` is empty
  mutable std::thread worker_;
  bool stop_ = false;
  int made_ = 0, refused_ = 0;
};

// The `/card/<address>.jpg` and `/still/<game>/<map>.jpg` answers (pages.cpp calls it): false when
// `path` is neither, or names no node, no game with a look, or no still made.
bool stills_answer(const Poller& p, const HubSpec& spec, const Stills* stills,
                   std::string_view path, Answer& out);

}  // namespace ge::hub
