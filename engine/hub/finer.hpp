// FINER FILES FOR A PLAIN PACK (docs/hub.md § Finer files): the pack a page starts on holds the
// game's files as they are (content.hpp). A game that makes better ones of its own (larger
// textures, letters, pictures: `HubSpec::finer_files`) has them served beside it, so a page begins
// on the plain ones and takes the finer ones over while the visitor already plays. The hub asks
// the game, keeps each file by the hash of its bytes with the plain ones (`content/f/`) and writes
// their list; it never reads what is in them.
//
//   /content/<plain pack's sha>.finer   the list (web/file_list.hpp), with a `more` line while the
//                                       game is still making some; before the first is there, the
//                                       wait answer (202, `ge-wait 1`); 204: there are none
//
// THE GAME IS ASKED ON A THREAD OF THE HUB'S, never the pages': one pack at a time, the first time
// a page asks for the list, and again every kFinerAgainS while there is more and somebody still
// asks. The list is kept beside the pack, so a hub started again answers from it at once and asks
// the game anew behind that, which is how files made better since are found.
//
// WHOSE PACK IT IS stands in `content/<sha>.game`, written as the pack is made or found
// (`note_pack_game`). A pack with none is of no known game on a hub of several, and has no finer
// files until a page of it is opened again.
//
// ge:summary A plain content pack's finer files: asked of the game off the pages' thread, listed
// ge:keywords hub finer files content pack upscaled textures finer_files list more wait worker
// ge:keywords finer_answer note_pack_game background better-graphics
// ge:skill net
// ge:test tests/hub_finer_test.cpp
#pragma once

#include <condition_variable>
#include <cstdint>
#include <map>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "hub/api.hpp"
#include "hub/pages.hpp"
#include "hub/spec.hpp"

namespace ge::hub {

inline constexpr int64_t kFinerAgainS = 60;
// A pack's entry holds a name this long (vfs/pak.hpp); a file with a longer one is left out.
inline constexpr size_t kMostFinerName = 55;

class Finer {
 public:
  // `dir`: the archive's, whose content folder the packs are in. `worker` false: nothing is asked
  // until `ask_waiting` (tests).
  Finer(const HubSpec& spec, std::string dir, bool worker = true);
  Finer(const Finer&) = delete;
  Finer& operator=(const Finer&) = delete;
  ~Finer();  // waits for the pack in hand

  // The list of `sha`'s finer files into `out`; `now_s` paces the asking (any steady clock).
  void answer(std::string_view sha, const Site& site, int64_t now_s, Answer& out);
  // Every pack waiting asked now, on this thread; how many. The worker's own step.
  int ask_waiting();
  // A line for each pack that got files or lost some, since the last call: the hub's log.
  std::vector<std::string> take_said();

 private:
  struct Pack {
    std::string game;
    std::string list;  // the newest list ("": none yet)
    bool none = false, more = true, queued = false, asked = false;
    int64_t asked_s = 0;
  };
  void work();
  void ask(const std::string& sha, const std::string& game);

  std::string dir_;
  std::function<bool(std::string_view, std::span<const std::string>,
                     std::vector<std::pair<std::string, std::vector<uint8_t>>>&, bool&)>
      files_;
  std::mutex lock_;
  std::condition_variable wake_;
  std::map<std::string, Pack, std::less<>> packs_;
  std::vector<std::string> queue_, said_;
  std::thread worker_;
  bool threaded_ = true, stop_ = false;
};

// `/content/<sha>.finer` answered into `out`; false for any other path.
bool finer_answer(std::string_view path, const Site& site, Answer& out);
// The pack `sha` under `dir` is of `game`: kept beside it, written once.
void note_pack_game(const std::string& dir, std::string_view sha, std::string_view game);

}  // namespace ge::hub
