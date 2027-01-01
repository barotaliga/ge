// THE FINER FILES OF A PACK, FETCHED WHILE THE GAME IS PLAYED (docs/hub.md § Finer files). A page
// starts on a plain content pack (web/fetch_files.hpp). The hub may keep better files beside it
// (hub/finer.hpp: larger textures, letters, pictures), often many times its size, so nothing waits
// for them: the viewer starts the fetch, polls it once a frame and mounts what it gives over the
// rest when it is whole.
//
//   Finer finer(page_finer_io());                 // Emscripten; a test hands its own
//   if (finer.kept(store.pack, store, pak)) ...   // all of it is in the browser: start finer
//   finer.start(store.pack);                      // a map's start; a new one replaces the last
//   FinerNow now = finer.poll(store);             // once a frame: never waits
//   if (now.state == FinerState::whole && finer.take(pak)) ...  // only what was not given before
//
// ONLY `kept` WAITS (it suspends the page), and briefly: it is for the time before the first
// frame. It reads files only when the browser holds every one of them.
//
// WHILE THE HUB HAS MORE it is asked again every kFinerAskS, and what came since is given as the
// next pack: `whole` again. A fetch that fails is tried again as many as kFinerTries times, then
// says `failed`; the game goes on with what it has.
//
// WHAT THE BROWSER LACKS COMES IN PAKS (web/file_pak.hpp), each read a few files a poll.
//
// EVERY FILE IS CHECKED against its hash before it is given or kept in the browser's store
// (web/unlock.hpp says how); a poll stops at the file that takes it past kPollBytes of unchecked
// bytes, so a frame is never held long.
//
// ge:summary A pack's finer files fetched in the background while the game runs, given as packs
// ge:keywords web finer background fetch poll progress second-visit cache-storage
// ge:keywords page_finer_io better-textures upscaled swap
// ge:skill net
// ge:test tests/web_finer_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "web/fetch_files.hpp"
#include "web/file_list.hpp"
#include "web/file_pak.hpp"

namespace ge::web {

inline constexpr double kFinerAskS = 30;         // between two asks for a list that is not whole
inline constexpr uint64_t kPollBytes = 1 << 20;  // unpacked and checked a poll, about
inline constexpr int kFinerTries = 5;  // a fetch that failed: tried again this often in a row

enum class FinerState : uint8_t {
  none,      // not started, or the hub has none for this pack
  waiting,   // the hub is making the first
  fetching,  // files are coming
  whole,     // a pack to `take`, or all taken
  failed,    // given up
};

struct FinerNow {
  FinerState state = FinerState::none;
  uint64_t bytes = 0, total = 0;  // of this pass: come and in all, unpacked
};

// One file looked for in the browser's store, by its place in the pass's list.
struct FinerAsk {
  size_t index = 0;
  std::string url, sha;
};
// ... and what came: the browser's copy (404: it has none), or a pak of the hub's.
struct FinerGot {
  size_t index = 0;            // the file's place, or the pak's among those asked for
  int status = 200;            // the hub's, -1 when it did not answer
  bool from_browser = false;   // plain, but not checked
  bool checked = false;        // its bytes are the hash's already (the browser worked it out)
  std::vector<uint8_t> bytes;  // plain; a pak's files plain or one zstd frame each
};

// What the fetch asks of the page; nothing here waits but `all_kept`.
struct FinerIo {
  std::function<void(const std::string& url)> ask_list;
  // The list asked for: 0 while it is coming, -1 no answer, else the status with the text.
  std::function<int(std::string& text)> list_come;
  std::function<void(const std::vector<FinerAsk>&)> ask_browser;
  std::function<void(const std::vector<std::string>& urls)> ask_paks;  // web/file_pak.hpp
  std::function<bool(FinerGot& out)> come;          // one that came, false none now
  std::function<void(std::vector<uint8_t>&)> open;  // a file of a pak, when it is locked
  std::function<void(const std::string& url, const std::vector<uint8_t>& bytes)> keep;
  std::function<void()> drop;  // what was asked for before is not wanted any more
  // Before the first frame, may suspend: the list's text (false: none), and whether the browser
  // holds every one of `urls`, read into `out` in order when it does.
  std::function<bool(const std::string& url, std::string& text)> read_list;
  std::function<bool(const std::vector<std::string>& urls, std::vector<std::vector<uint8_t>>& out)>
      all_kept;
  std::function<double()> now_s;
};

class Finer {
 public:
  explicit Finer(FinerIo io) : io_(std::move(io)) {}

  // Whether the browser holds every finer file the hub lists for the plain pack `pack_sha` now;
  // then they are in `pak` and `store`. False leaves both alone.
  bool kept(std::string_view pack_sha, FileStore& store, std::vector<uint8_t>& pak);
  void start(std::string_view pack_sha);
  void stop();  // what has come and was not taken is let go
  FinerNow poll(FileStore& store);
  // The files come since the last `take`, as a pack; false when there are none.
  bool take(std::vector<uint8_t>& pak);

 private:
  void again(double in_s);
  void fail();
  void let_go();
  void read_list(const std::string& text, int status, const FileStore& store);
  void read_files(FileStore& store);
  void read_kept(FinerGot& got, FileStore& store);
  bool read_sent(FileStore& store);
  void ask_paks();

  enum class Step : uint8_t { idle, resting, listing, fetching };
  FinerIo io_;
  Step step_ = Step::idle;
  FinerNow now_;
  std::string url_;
  double at_s_ = 0;  // resting: when the list is asked for
  int failed_ = 0;   // in a row
  bool more_ = false;
  std::vector<ListedFile> want_;
  std::vector<std::vector<uint8_t>> come_;
  size_t left_ = 0;           // files not come
  size_t unseen_ = 0;         // ... and not looked for in the browser yet
  std::vector<size_t> lack_;  // ... and not there: the hub's to send
  std::vector<PakAsk> paks_;
  size_t pak_ = 0, pak_at_ = 0;     // the pak being read, and its next file
  std::vector<uint8_t> pak_bytes_;  // ("": none)
  std::vector<std::span<const uint8_t>> pak_files_;
  std::vector<std::pair<std::string, std::vector<uint8_t>>> ready_;
};

// Whether `bytes` are the file `f` names.
bool is(const ListedFile& f, const std::vector<uint8_t>& bytes);
// `came` (as the hub sent it: plain, or packed) as `f`'s plain bytes; false when it is not `f`.
bool plain_file(const ListedFile& f, std::vector<uint8_t> came, std::vector<uint8_t>& out);

// The page's own (Emscripten builds).
FinerIo page_finer_io();

}  // namespace ge::web
