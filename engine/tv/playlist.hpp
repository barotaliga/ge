// A TV NODE'S PLAYLIST (docs/tv.md § A playlist on the air): recordings broadcast one after another
// on a clock every viewer shares, so whoever joins sees the same recording at the same moment.
//
// THE CLOCK. Each entry has a length; the lengths in order are one round, and the broadcast stands
// `(now - epoch)` into the rounds, wrapped. `playlist_at` names the entry and how far into it. A
// node sets the epoch off the wall clock (`playlist_epoch`: the round laid on the time since
// 1970), so a node started again, or a second node with the same list, stands at the same place.
//
// THE FILES are the node's library's (library.hpp): a viewer is sent the list and where the
// broadcast stands (node.hpp's `playlist` message), fetches the entry by its hash, and plays it
// from that moment on its own clock. The viewer may leave the broadcast (another entry, a pause, a
// seek) and come back; nothing it does reaches another viewer.
//
// THE LIST'S TEXT (`playlist_parse`), a line an entry: the recording's file, then optionally a
// title for it. `#` starts a comment; a file with spaces is quoted.
//
//   # Friday's games
//   4on4_sa_vs_koff[dm2].mvd   SA vs KOFF, the decider
//   "duel on aerowalk.qwd"
//
// A VIEWER'S ORDER (`playlist_order`): the entries in the list's order, or shuffled from a seed
// with the entry now playing first, so next and previous walk one fixed order either way.
//
// A SHARED MOMENT (`share_text`, `share_parse`): `demo=<the hash's first 12>&t=<seconds>`, which a
// page keeps after the `#` of its address; `playlist_find` names the entry such a hash starts.
//
// PLAYLISTS TO BROWSE (`NamedPlaylist`): beside the one on the air a node may keep playlists a
// viewer picks from and watches from the start (a whole match, a tournament's final). Such a
// file is a list's text with a head: a line `title: <words>` and a line `description: <words>`
// (`playlist_head`); its id is the file's name without the ending, made of `a-z 0-9 - _`
// (`playlist_id`), which a shared moment names as `list=<id>`.
//
// ge:summary A TV node's playlist: recordings on one shared clock, the list's text, a viewer's
// ge:summary order, a shared moment's words
// ge:keywords tv playlist broadcast clock epoch round playlist_at playlist_parse shuffle order
// ge:keywords share link moment fragment demo-mode channel live
// ge:skill replay net
// ge:test tests/tv_playlist_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace ge::tv {

inline constexpr size_t kMostPlaylist = 4096;  // entries a list or a message may hold
inline constexpr size_t kShareHash = 12;       // a shared moment's hash, hex digits
inline constexpr size_t kMostShelf = 256;      // playlists to browse a node keeps
inline constexpr size_t kMostListId = 48;      // a playlist id's length

struct PlaylistEntry {
  std::string sha256;  // the file's, as the library lists it
  std::string name;    // the file's name
  std::string title;   // what the list calls it ("": the name)
  std::string game;
  std::string map;        // the first level's
  uint64_t bytes = 0;     // the file's
  int64_t length_ms = 0;  // the recording's timeline, start to end
};

struct Playlist {
  std::vector<PlaylistEntry> entries;
  int64_t epoch_ms = 0;  // when a round began, on the clock `playlist_at` is asked on
};

struct PlaylistAt {
  int entry = -1;  // -1: the list is empty or has no length
  int64_t offset_ms = 0;
};

// One round: every entry's length.
int64_t playlist_round_ms(const Playlist& p);
// Where the broadcast stands at `now_ms`.
PlaylistAt playlist_at(const Playlist& p, int64_t now_ms);
// The epoch, on the clock that reads `now_ms`, that lays the round on the wall clock's
// `unix_ms`: the same place for every node with this list.
int64_t playlist_epoch(const Playlist& p, int64_t now_ms, int64_t unix_ms);
// What an entry is called: its title, else its file's name.
const std::string& playlist_title(const PlaylistEntry& e);
// The entry whose hash starts with `hash` (lower-case hex, 6 digits or more), or -1.
int playlist_find(const Playlist& p, std::string_view hash);

struct PlaylistLine {
  std::string file, title;
  int line = 0;  // in the text, from 1
};
// The list's text read. False with the line and what is wrong with it.
bool playlist_parse(std::string_view text, std::vector<PlaylistLine>& out, std::string& error);

// A playlist to browse: what a viewer reads before picking it, and its recordings in order.
struct NamedPlaylist {
  std::string id;  // `a-z 0-9 - _`, unique on its node
  std::string title, description;
  Playlist list;  // no epoch: it plays from its first entry when picked
  // A long playlist's entries are not sent with the shelf: they are a file on the node fetched by
  // this key (`playlist_entries_bytes`), and `count` and `length_ms` say what the page shows
  // until they come. "": the entries come with the shelf.
  std::string entries_key;
  size_t count = 0;
  int64_t length_ms = 0;  // 0: not known (recordings not yet fetched)
};
// The entries in the shelf message at most; a longer playlist is fetched by its key.
inline constexpr size_t kShelfInline = 64;
// How many recordings and how long, whether its entries are held or not.
size_t named_count(const NamedPlaylist& p);
int64_t named_length_ms(const NamedPlaylist& p);
// A playlist file's head taken off: `title` and `description` from their lines ("" when there is
// none), and the text returned with those lines blank, for `playlist_parse` (the line numbers
// stay).
std::string playlist_head(std::string_view text, std::string& title, std::string& description);
// A file's name as an id: its ending dropped, lower case, every other character a `-`, at most
// `kMostListId` long. "" when nothing is left.
std::string playlist_id(std::string_view file_name);
// The shelf's playlist with this id, or -1.
int shelf_find(const std::vector<NamedPlaylist>& shelf, std::string_view id);

// The order a viewer walks `count` entries in: the list's own, or shuffled off `seed` with
// `first` leading (when it names an entry).
std::vector<int> playlist_order(int count, bool shuffle, uint32_t seed, int first);
// The entry `step` places on from `entry` along `order`, round and round; -1 for an empty order.
int playlist_step(const std::vector<int>& order, int entry, int step);

// A moment's words for a page's address, and read back. `share_parse` is false when `text` names
// no demo; a missing or unreadable time is 0.
std::string share_text(const PlaylistEntry& e, double t_s);
bool share_parse(std::string_view text, std::string& hash, double& t_s);
// The playlist a shared moment names (`list=<id>` among its words), or "".
std::string share_list(std::string_view text);

}  // namespace ge::tv
