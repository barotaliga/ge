// A TV NODE (docs/tv.md § TV): a match's replay file stream taken from a source, held back by a
// delay in game time, and fanned out to viewers, each of which may be another TV node (a relay).
// No socket here: the caller moves the messages (net_link.hpp runs a node over engine/net's nodes,
// on UDP, TCP or the simulated network).
//
// THE SOURCE is the replay file version 2's bytes as they are written (engine/replay/stream.hpp): a
// game's server appending blocks, a file read out, or the stream another TV node sends (a relay).
// `tv_feed` takes them in any pieces and splits them into the header and whole blocks; a block
// that fails its sum stops the source with the reason in `error`.
//
// THE DELAY is in game time: the first block anchors the source's clock to the node's, and a
// block goes out once its start plus the delay has come on the node's clock, so a source that
// runs ahead (a file read out) is paced to the match's own speed. `delay_ms` 0 sends a block as
// soon as it is whole. A source that falls behind is not held back twice: a late block goes out as
// it arrives.
//
// A VIEWER says hello (its name and whether it relays), gets the header, then the blocks from the
// newest keyframe block already out (a late joiner starts there: a keyframe is where the game's
// models start over), then each block as it goes out, then `ended` when the source has finished
// and everything is out. A viewer whose link refuses a message (its window is full) keeps its
// place and is sent the rest later, so a slow viewer slows no one else. Blocks no viewer still
// needs and older than the newest keyframe out are let go.
//
// BEFORE THE FIRST BLOCK is out a viewer has the header and nothing to draw, so the node tells it
// how long is left (`starts`), or that it is not known yet (no match has begun). Said once, and
// again when it changes; a relay adds its own delay to what its source said. Only a viewer whose
// hello asked for it is told, so one that does not know the message is never sent it.
// `watch_starts` counts it down on the viewer's clock, starts.hpp has the words for it.
//
// CHAT goes up (a relay passes its viewers' lines on to its own source) and every line the first
// node sees is sent down to every viewer. THE VIEWER LIST: each relay reports how many watch under
// it, so the first node knows the whole tree's count, and every node tells its viewers that count.
//
// A PLAYLIST (playlist.hpp): a node may broadcast a list of its library's recordings on a shared
// clock instead of a source. A greeted viewer asks for it and is sent the entries and where the
// broadcast stands on the node's clock at that update; it fetches the entry's file and plays it.
//
// FINISHED FILES: a node may hold a library of finished replay files (library.hpp). Any greeted
// viewer may ask for the list and for a file by its SHA-256; a viewer that said hello for files
// only (the hub's archive, a download) gets no live stream and is not counted as watching.
//
// ge:summary A TV node: a replay stream from a source, held by a delay, fanned out to viewers
// ge:keywords tv television broadcast spectate relay fan-out delay catch-up late-joiner keyframe
// ge:keywords starts-in countdown waiting before-first-block
// ge:keywords viewer chat viewer-count tv_feed tv_join tv_receive tv_update watch
// ge:skill replay net
// ge:test tests/tv_node_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "replay/stream.hpp"
#include "tv/library.hpp"
#include "tv/playlist.hpp"

namespace ge::tv {

inline constexpr uint8_t kWireVersion = 1;

// THE WIRE: one message a reliable, ordered link carries; the first byte is its kind.
enum class Msg : uint8_t {
  hello = 1,      // up: the wire version, 1 when the viewer relays, its name, then what it takes
                  // beside version 1 (`kTakes...` bits; absent from an older viewer, passed over
                  // by an older node)
  header = 2,     // down: the replay file's header bytes
  block = 3,      // down: a piece of a block's bytes as the file holds them; the byte after the
                  // kind is 1 while more pieces follow
  chat = 4,       // up: the line; down: who said it and the line
  viewers = 5,    // down: how many watch the whole tree; up (from a relay): how many under it
  ended = 6,      // down: the source finished and every block is out
  refused = 7,    // down: why the viewer was turned away
  list = 8,       // up: the library's files, please
  files = 9,      // down: how many, then each file's hash, name, bytes and game
  get = 10,       // up: a file by its SHA-256
  file = 11,      // down: a piece of that file; the byte after the kind is 1 while more follow, 0
                  // on the last, 2 when the node has no such file
  playlist = 12,  // up: the playlist and where it stands, please; down: how many entries, each
                  // one's hash, name, title, game, map, bytes and length in ms, then the entry
                  // on the air (-1 as 0, else its number plus 1) and how far into it, ms
  shelf = 13,     // up: the playlists to browse, please; down: how many, each one's id, title,
                  // description and entries (how many, each as in `playlist`; none for a long
                  // one), then its count, its length in ms and the key its entries are fetched by
                  // ("": they came here)
  part = 14,      // down: a piece of a message above that no one link message holds (a library's
                  // long list, a big header); the byte after the kind is 1 while more follow, and
                  // the pieces joined are that message whole
  starts = 15,    // down, to a viewer that takes it, while no block is out: ms until the first one
                  // is due, plus 1; 0 while that is not known
};

// The bits at the end of a hello: messages later than version 1's that the viewer takes.
inline constexpr uint64_t kTakesStarts = 1;

// What a viewer's hello says it is.
enum class Role : uint8_t { viewer = 0, relay = 1, files = 2 };

// The largest piece of a block one message carries: under engine/net's biggest reliable message.
inline constexpr size_t kPiece = size_t{60} * 1024;
// The largest message a viewer joins from `part`s.
inline constexpr size_t kMostJoined = size_t{16} << 20;

struct Config {
  std::string name = "tv";  // in the chat lines it passes up for its viewers
  int64_t delay_ms = 0;     // game time held back
  int max_viewers = 0;      // 0: no cap
  std::string game;         // "": any; else a source of another game is refused
  // For a TV that shows several games: whether it shows this one (`game` then only names the TV's
  // own in the refusal). Null: `game` decides.
  bool (*shows)(std::string_view game) = nullptr;
  bool relay = false;  // its source is another node: chat goes up, not down
};

struct Held {
  std::vector<uint8_t> bytes;  // the block as the file holds it
  int64_t time_ms = 0;         // its start, game time
  bool keyframe = false;
};

struct Viewer {
  int link = -1;
  std::string name;
  bool relay = false;
  bool files_only = false;     // it came for the library alone: no stream, not counted
  bool greeted = false;        // its hello came
  bool started = false;        // its header went
  int64_t next = -1;           // the next block (by number) it is sent; -1: not placed yet
  size_t piece = 0;            // of that block, the bytes already sent
  int64_t under = 0;           // a relay's viewers under it
  int64_t told = -1;           // the viewer count it was last sent
  bool takes_starts = false;   // it understands `starts`
  bool starts_told = false;    // it was sent one
  int64_t starts_due_ms = -1;  // the due time that said, on the node's clock; -1: not known
  bool ended = false;          // `ended` went
  bool want_list = false;      // a `list` came
  std::vector<uint8_t> fetch;  // the file a `get` asked for, sent from `fetch_at`
  size_t fetch_at = 0;
  bool fetching = false;
  bool fetch_missing = false;  // the asked file is not here: say so
  bool want_playlist = false;  // a `playlist` came
  bool want_shelf = false;     // a `shelf` came
  std::vector<uint8_t> big;    // a message going out as `part`s, sent from `big_at`
  size_t big_at = 0;
  std::string waiting;  // a `get` for a file the node fetches first (`Node::remote`)
};

struct ChatLine {
  std::string who, text;
};

struct Node {
  Config config;
  // The source.
  std::vector<uint8_t> pending;  // bytes not yet split into the header or a whole block
  bool have_header = false;
  std::vector<uint8_t> header;
  replay::StreamHeader parsed;
  bool finished = false;  // the source ended (its trailer came, or `tv_end`)
  std::string error;      // the source stopped: why
  std::deque<Held> blocks;
  int64_t first = 0;     // the number of `blocks.front()`
  int64_t released = 0;  // blocks numbered below this are out
  bool anchored = false;
  int64_t anchor_game_ms = 0, anchor_clock_ms = 0;
  int64_t source_due_ms = -1;  // a relay's: when its source's first block is due, as the source
                               // said, on this node's clock; -1: not known
  // Viewers.
  std::vector<Viewer> viewers;
  std::vector<ChatLine> chat;  // lines that reached this node, oldest first; the caller clears
  std::vector<ChatLine> down;  // lines to send every viewer (the first node's echo)
  std::vector<ChatLine> up;    // lines a relay passes to its own source (net_link sends them)
  int64_t tree = -1;           // the whole tree's count a relay heard from above; -1: count its own
  std::vector<LibraryFile> library;  // finished files a viewer may list and fetch
  // The recordings on the air in order (playlist.hpp), its epoch on `tv_update`'s clock; each
  // entry's file is in `library`. Empty: the node broadcasts its source alone.
  Playlist playlist;
  // Playlists a viewer browses and plays from the start (playlist.hpp); their files in `library`.
  std::vector<NamedPlaylist> shelf;
  // Files the caller fetches on demand (a demo source's recordings, by key): a viewer that asks
  // for one waits while the caller fetches it, and is sent it once it is in `library` (by that
  // key), or told the node has no such file once it is in `unfetched`. `wanted` is what viewers
  // asked for and the node does not hold yet; the caller takes it.
  std::set<std::string> remote, unfetched;
  std::vector<std::string> wanted;
  // Counters.
  int64_t bytes_in = 0, bytes_out = 0, blocks_in = 0;
};

// The source's bytes, in any pieces; `now_ms` is the node's clock. False once the source failed.
bool tv_feed(Node& node, std::span<const uint8_t> bytes, int64_t now_ms);
// The source ended: no more blocks; viewers get `ended` once everything is out.
void tv_end(Node& node);

void tv_join(Node& node, int link);
void tv_leave(Node& node, int link);
// A viewer's message. False when the viewer broke the wire (the caller drops the link).
bool tv_receive(Node& node, int link, std::span<const uint8_t> msg);
// Send what is due: `send(link, message)` returns false when the link will take no more now.
using Send = std::function<bool(int link, std::span<const uint8_t> msg)>;
void tv_update(Node& node, int64_t now_ms, const Send& send);
// The number of blocks out that a viewer joining now is sent first (from the newest keyframe).
int64_t tv_catch_up_blocks(const Node& node);
// When the first block goes out, on `tv_update`'s clock; -1 while that is not known.
int64_t tv_first_due_ms(const Node& node);
// Whether a link has said hello and has its place here (not one a full TV turned away).
bool tv_greeted(const Node& node, int link);
// Everyone watching through this node: its viewers that do not relay and every relay's count.
int64_t tv_viewer_count(const Node& node);

struct WatchFile {
  std::string sha256, name, game;
  uint64_t bytes = 0;
};

// THE VIEWER'S END: the messages a node sends turned back into the replay file's bytes.
struct Watch {
  bool keep = true;             // keep the stream (a relay passes it on instead)
  std::vector<uint8_t> stream;  // the header and every whole block so far: a replay file
  std::vector<uint8_t> piece;   // a block's pieces joined so far
  std::vector<uint8_t> parts;   // a big message's `part`s joined so far
  bool have_header = false;
  bool ended = false;
  bool starts_said = false, starts_fresh = false;  // of `starts_ms` below
  int64_t blocks = 0;
  int64_t viewers = 0;  // the tree's count, as the node last said
  int64_t bytes = 0;    // every message's bytes taken in
  // The node's last `starts` (`watch_starts` reads it): one came, the ms it said (-1: not known),
  // and the due time on the viewer's clock, set at the first look after it came.
  int64_t starts_ms = -1, starts_due_ms = -1;
  std::vector<ChatLine> chat;
  std::string refused;  // why the node turned this viewer away
  std::string error;    // a message that broke the wire
  bool have_list = false;
  std::vector<WatchFile> files;  // the library, as the node last listed it
  std::vector<uint8_t> fetched;  // the file asked for, so far
  bool fetch_done = false;
  bool fetch_missing = false;
  // The node's playlist as it last sent it (`playlists` counts the answers, so a viewer sees a
  // new one): the entries, and where the broadcast stood when the answer was written.
  Playlist playlist;
  PlaylistAt on_air;
  int64_t playlists = 0;
  // The node's playlists to browse as it last sent them, and how many such answers came.
  std::vector<NamedPlaylist> shelf;
  int64_t shelves = 0;
};

std::vector<uint8_t> tv_hello(std::string_view name, bool relay);
std::vector<uint8_t> tv_hello_files(std::string_view name);  // files only: no stream
std::vector<uint8_t> tv_list();
std::vector<uint8_t> tv_get(std::string_view sha256);
std::vector<uint8_t> tv_playlist_ask();
std::vector<uint8_t> tv_shelf_ask();
std::vector<uint8_t> tv_chat(std::string_view who, std::string_view text);
std::vector<uint8_t> tv_count(int64_t viewers);
// A node's message taken in; `fresh` (may be null) gets the stream bytes it added (the header or
// a whole block), which a relay feeds to its own node. False when the message broke the wire.
bool watch_receive(Watch& w, std::span<const uint8_t> msg, std::vector<uint8_t>* fresh = nullptr);

// What a viewer with no picture yet is waiting for: the first block, `left_ms` away (0 when it is
// due any moment, -1 while the node does not know). Not waiting once a block came, the match
// ended, or with a node that says nothing of it.
struct StartWait {
  bool waiting = false;
  int64_t left_ms = -1;
};
// Call it every frame with the viewer's own clock, ms.
StartWait watch_starts(Watch& w, int64_t now_ms);

// A playlist's entries as a file (a long playlist's, fetched by its `entries_key`), and read back.
std::vector<uint8_t> playlist_entries_bytes(const Playlist& list);
bool playlist_entries_read(std::span<const uint8_t> bytes, Playlist& list);

}  // namespace ge::tv
