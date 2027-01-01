// RECORDINGS ON THE NET, in the same list as the player's own: the sites he added (`demo_sources`,
// recording_site.hpp says what an address may be), what each of them lists, and one fetched when he
// asks for it, into the folder a game keeps for them. It is the player's file from then on: the
// library reads it like any other, and its row among the sites' is gone while the file is there.
//
//   NetRecordings net;  net.add_settings(con.cvars());
//   net.set({.folder = games_folder + "/net-demos", .reading = {...}, .library = &library});
//   net.open(now_s);  // the page is up: the sites are asked, each at most once in ten minutes
//   net.step();       // every frame of the page: what has come since is taken
//   net.look_for("9 vs dr");  // sites that are asked a question, asked this one
//   net.rows();       // what they list; a row's `path` is what `fetch` takes
//
// NOTHING IS ASKED OF ANY SITE before `open`, and nothing is sent but the request for its list or a
// file: the player's names and his files stay here. Only a site of a game's own kind
// (`SiteReading::own`), which has too many to list, is sent what he searches for. Everything that
// waits, reads a list or checks a file is done beside the game; a fetch goes on while the page is
// closed.
//
// A FETCH is one at a time, the others wait for it. The file is `.part` until its size, its digest
// (a site that gives one) and its packing are right. An archive at an item or in a repository is
// looked into where it lies, and one recording taken out of it, by asking for those bytes alone.
// One that can only come whole is a folder here, with each of its recordings in it.
//
// WHAT A SITE LISTED IS KEPT in `cache`, so a list that takes the site a minute is not asked for
// again the same day: an item's and a repository's for a day, a hub's and a relay's, which gain a
// match any minute, for ten minutes. `ask_again` passes over it. Lists alone are in it, named by
// a digest of their address, and one past its time is deleted.
//
// ge:summary The player's sites with recordings: asked for their lists, one fetched and checked
// ge:keywords demo_sources net-demos demos-from-the-net fetch download progress sites hub relay
// ge:keywords internet-archive github part-file http-proxy remote-archive ranges list-cache
// ge:skill replay net
// ge:test tests/replay_recordings_page_net_test.cpp tests/replay_net_archive_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "console/cvar.hpp"
#include "replay/library.hpp"
#include "replay/recording_site.hpp"

namespace ge::replay {

struct NetRecordingsSetup {
  std::string folder;                   // made when the first one is fetched
  SiteReading reading;                  // zip is put before its archives
  RecordingLibrary* library = nullptr;  // told to look again when one is here
  std::string agent = "ge";             // who asks, as a site sees it
  std::function<std::string()> proxy;   // "host:port"; none or "": straight to the sites
  std::function<void(const std::string& line)> say;  // the console: why a site did not answer
  std::string cache{};  // a folder of its own for the lists; "": asked each time
};

struct NetSite {
  enum class State : uint8_t { idle, asking, listed, failed };
  std::string words, shown;  // as the setting has it; for the player
  State state = State::idle;
  size_t count = 0;  // recordings it lists
  std::string why;   // of a failed one
};

struct NetFetch {
  enum class State : uint8_t { none, waiting, coming, failed };
  State state = State::none;
  uint64_t received = 0, total = 0;  // total 0: the site does not say
  std::string why{};                 // of a failed one
};

class NetRecordings {
 public:
  NetRecordings();
  ~NetRecordings();
  NetRecordings(const NetRecordings&) = delete;
  NetRecordings& operator=(const NetRecordings&) = delete;

  void add_settings(console::Cvars& cvars);  // `demo_sources`
  // Another game's after the first: its lists begin anew.
  void set(NetRecordingsSetup setup);

  void open(double now_s);
  void ask_again();  // every site, whatever is kept of its list
  // The sites of a game's own kinds are asked for these, a player's search words. What they answer
  // takes the place of what they listed before; no answer leaves that. Empty: nothing is asked.
  // What was asked in the last ten minutes is not asked again. Cheap: a page calls it each frame
  // once the words have stood still a while.
  void look_for(std::string_view words);
  void step();

  // These in place of the setting's, which stays as it is.
  void set_sites(const std::vector<std::string>& sites);
  std::vector<KnownSite> known() const;  // the game's, those in the list left out
  const std::vector<NetSite>& sites() const;
  bool asking() const;
  // Nothing is asked and `rows()` has all that came. `step` must go on until then.
  bool settled() const;
  std::shared_ptr<const RecordingRows> rows() const;  // never null; `number` tells a new list
  // Whether `path` is one of theirs, the site it is from (its place in `sites()`), or -1.
  int site_of(const std::string& path) const;

  void fetch(const std::string& path);
  NetFetch fetching(const std::string& path) const;
  std::string file_of(const std::string& path) const;  // once it is here; "" before
  // The same, of an archive with several: each, by name, `file_of`'s first.
  std::vector<std::string> files_of(const std::string& path) const;
  size_t coming() const;  // on their way or waiting

  // The setting (or what `set_sites` put in its place) changed as if typed; an `i` past the last
  // adds one. False with `why`, a line for the player.
  bool change_site(size_t i, const std::string& typed, std::string& why);
  void remove_site(size_t i);

 private:
  struct Works;
  std::unique_ptr<Works> works_;
};

}  // namespace ge::replay
