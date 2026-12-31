// THE RECORDINGS LIBRARY: every recording in the folders a player named, found, read and kept known
// while the game runs, for a menu that lists and searches them (library_search.hpp). A game says
// what a recording is called and how one is read; folders, threads, the index on disk and the list
// are the same for all.
//
//   RecordingLibrary lib;
//   lib.set_extensions({".rec"});
//   lib.set_reader(read_facts, "facts 3");      // called on the library's threads, several at once
//   lib.set_index(prefs / "recordings", "my-game");
//   lib.set_folders({own, "/home/me/matches"});
//   lib.start();
//   ... a frame of the menu ...
//   const auto rows = lib.rows();               // the same list until there is more to show
//   if (rows->number != shown) ...
//
// THE CALLER NEVER WAITS for the disk or for a reader. The walk and the reading are the library's
// own threads', at the lowest priority (core/side_work.hpp), and `rows()` and `state()` answer with
// what there was a moment ago when the library is busy putting in more. `stop()`, and with it the
// end of the program, waits for the files being read just then and no more.
//
// NEWEST FIRST: the walk lists everything it finds at once, by name, and then reads it by the
// file's time, so what was just recorded is known first. A file written within the last seconds may
// still be growing: it is listed and waits, and is read once it is still.
//
// KNOWN FILES ARE NOT READ AGAIN while their size and time are the same; a refused one is not tried
// again either. Another reader version, or `refresh(true)`, forgets it all. A recording that is
// gone from its folder leaves the index; a folder that does not open now (a stick pulled out) keeps
// its recordings there, unlisted, until it does.
//
// ANOTHER GAME'S FILES, where games share an ending or a folder: the reader says `elsewhere` and
// the file is known, unread from then on like a refused one, and in no list, no search and no
// count. In a folder that has shown one, a file not read yet is listed only once it is known to be
// this game's.
//
// WHAT LIES BESIDE A FILE can change what a reader says of it (a description kept as a file of its
// own, a list for the folder): `set_beside` gives a number that stands for it, kept with the file,
// and a file whose number changed is read again. Asked of every file at every look, so it should
// cost no more than asking the disk for a time or two.
//
// `pause(true)` while a match is played: no file is begun; one being read is finished.
//
// ge:summary The recordings library: folders walked, recordings read beside the game, kept known
// ge:keywords demo demos recordings library folders scan index background newest-first refresh
// ge:keywords another-game elsewhere shared-folder set_beside sidecar metadata-file
// ge:keywords pause recording-library set_reader set_folders rows snapshot run_now demo-browser
// ge:skill replay
// ge:test tests/replay_library_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "replay/library_rows.hpp"

namespace ge::replay {

// Fills the reader's fields of `out` from the file at `path`. False with `why`, one line for a
// player; false with `out.read` set to ReadState::elsewhere, the file is another game's. Several
// run at once.
using RecordingReader =
    std::function<bool(const std::string& path, RecordingFacts& out, std::string& why)>;

// A number standing for what lies beside the file at `path` (its description's time and size, say):
// 0 for nothing. The same while nothing there changed. Called on the library's own thread.
using BesideNumber = std::function<uint64_t(const std::string& path)>;

struct LibraryState {
  size_t found = 0;      // recordings, less those that proved another game's
  size_t read = 0;       // of those, read
  size_t refused = 0;    // and those the reader refused
  bool at_work = false;  // walking or reading
  bool paused = false;
};

class RecordingLibrary {
 public:
  RecordingLibrary();
  ~RecordingLibrary();  // stop()
  RecordingLibrary(const RecordingLibrary&) = delete;
  RecordingLibrary& operator=(const RecordingLibrary&) = delete;

  // Any of these may be called again while it runs: it starts over with what it already knows.
  void set_folders(std::vector<std::string> folders);        // each with all under it
  void set_extensions(std::vector<std::string> extensions);  // as vfs::named_as takes them
  void set_reader(RecordingReader reader, std::string version);
  void set_beside(BesideNumber beside);  // none: 0 for every file
  void set_plain_name(PlainName plain);
  PlainName plain_name() const;  // as last set; none: names are plain as they are
  // The index is `folder`/`game`.recordings; the folder is made when missing. "": none is kept.
  void set_index(const std::filesystem::path& folder, const std::string& game);
  // Files read at once. A reader may unpack a whole match, so not one for every core.
  void set_threads(size_t most);      // 4
  void set_settling(double seconds);  // 5: how long a file must be still before it is read

  void start();
  void stop();
  // Looks again now. `everything`: as if nothing were known.
  void refresh(bool everything = false);
  void pause(bool paused);
  // One look, done when it returns and heedless of `pause`. Not while started.
  void run_now();

  // From one thread, the game's.
  LibraryState state() const;
  std::shared_ptr<const RecordingRows> rows();  // never null

 private:
  struct Works;
  std::unique_ptr<Works> works_;
};

}  // namespace ge::replay
