// A GAME'S HUB SPEC: the only thing a game gives the engine's hub (docs/hub.md § One hub for every
// game). Its words (the title, the score's column), its protocol (which nodes are its own), its
// modes with the weight each carries in the order of the cards, and, for a game whose servers
// already run a status protocol of their own, that protocol's query (the browse). Everything else,
// the poller, the index, the API and later the pages and the archive, is the engine's. A game's hub
// binary is a three-line main that calls `hub_main` with its spec (`ge_add_hub`, cmake/Hub.cmake).
//
// THE INTEREST RULE (§ The status record and modes): matches full of humans first, more humans
// first, the mode's weight, divided down by the share of bots, and nothing for a match that has sat
// in its intermission too long or a node that has not answered.
//
// THE DEMO'S CONTENT (`demo_files`, content.hpp): a game that can say which of its files a demo
// draws from (its map, the models and sounds it lists, what every picture needs) lets the hub send
// a viewer a small pack of only those instead of every pack it holds; `file_needs_in` adds what a
// file found names in turn (a map whose textures are files of their own). `map_files` does the same
// for playing a map in the page (the Play page).
//
// ge:summary A game's hub spec (words, protocol, modes and weights) and the interest rule
// ge:keywords hub spec hubspec mode weight interest order cards score-column game words
// ge:skill net
// ge:test tests/hub_api_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "hub/poller.hpp"
#include "movie/pack.hpp"
#include "net/server_list.hpp"
#include "net/shared_servers.hpp"
#include "vfs/search.hpp"

namespace ge::hub {

struct DemoRow;       // archive.hpp
struct CardLook;      // card.hpp
struct CardPicture;   // card.hpp
struct GameSkin;      // skin.hpp
struct RelayAsk;      // relays.hpp
struct BoardSheet;    // board.hpp
struct RelayDemoRow;  // relay_demos.hpp

// A MAP THE HUB LACKS (map_backends.hpp): what the game's map fetch says of one map.
enum class MapWant : uint8_t {
  none,      // no web map source for that game: the page says the hub does not have it
  fetching,  // on its way: the page waits and opens by itself
  ready,     // in the game's fetched folder now: the content pack is made again
  failed,    // the sources were asked and it did not come: the page says why
};
struct MapWanted {
  MapWant state = MapWant::none;
  int64_t bytes = 0;   // fetching: the bytes come so far
  std::string source;  // fetching: where from, as the page names it ("maps.example.org")
  std::string reason;  // failed: why, in a player's words
  int64_t total = 0;   // fetching: the file's size (0: the source did not say)
};

// A MAP'S STILL AND A MATCH'S CARD (card.hpp, stills.hpp): what a game gives for the front page's
// pictures. Each hook reads the game's own content under `content` (the hub's --content folder;
// the game decides its layout). Unset `render`: no stills; an empty charset from `look`: no cards.
struct HubStills {
  // The game a record's match is of ("q1", "q2"): which content its map and its charset are read
  // from. Unset: "".
  std::function<std::string(const net::Status& s)> game_of;
  // The still's cache key for `map` of `game` at `width` x `height`: a digest of the map's file
  // and of the code and the settings that draw it, so a changed map or a changed renderer makes a
  // new still. "" when the content holds no such map (no still is made).
  std::function<std::string(std::string_view content, std::string_view game, std::string_view map,
                            int width, int height)>
      key;
  // The still drawn into `out` at `width` x `height` (RGBA). False with the reason.
  std::function<bool(std::string_view content, std::string_view game, std::string_view map,
                     int width, int height, CardPicture& out, std::string& error)>
      render;
  // The board's look for `game`: its charset and its style.
  std::function<bool(std::string_view content, std::string_view game, CardLook& out)> look;
  // The pages' look for `game` (skin.hpp): its letters, its console's picture, a tile and its
  // colours. False (or unset): the game's matches are shown on the plain pages.
  std::function<bool(std::string_view content, std::string_view game, GameSkin& out)> skin;
  // `skin`, as the hook above gave it, with its letters and its board's pictures as fine as the
  // game has them by now; `more` set while finer ones are still being made. Asked on the stills'
  // worker as the hub starts, before any still: long work goes on a thread of the game's own, which
  // keeps what it made. The letters stay 16 x 16 cells, any whole number
  // of times larger; a picture that was as large as the letters (a second sheet) stays so. False:
  // nothing finer yet. After false or `more` it is asked again every `StillsConfig::lacking_s`.
  // Unset: the skin is shown as is.
  std::function<bool(std::string_view content, std::string_view game, GameSkin& skin, bool& more)>
      fine_skin;
  // `game`'s scoreboard for `s`, laid out as the game lays it out (board.hpp), drawn over the
  // map's picture in the skin's letters. Asked at every page view: a pure function of the record,
  // no file read. False (or unset): the plain board.
  std::function<bool(std::string_view game, const net::Status& s, BoardSheet& out)> board;
  // `folder` holds maps of `game` too (`<folder>/maps/...`: those the hub fetched,
  // map_backends.hpp): `key` and `render` look there after the content. Said once a game, before
  // the first still; more maps come into it while the hub runs.
  std::function<void(std::string_view game, std::string_view folder)> also_read;
};

struct HubMode {
  std::string name;  // as the game's record says it ("4on4", "race")
  int weight = 1;    // its place among the cards: higher first
};

// How the pages show one of the game's own report columns (net/report.hpp's `columns`): its words
// and its value over `scale` with `digits` after the point. A negative value is shown as "-" (a
// measure that could not be taken). A column with no hint is shown as its name and a whole number.
struct HubColumn {
  std::string name;   // as the report names it ("aim_spread_min")
  std::string label;  // what the pages call it ("aim spread")
  int64_t scale = 1;  // the value is this many to one ("1000": thousandths)
  int digits = 0;     // after the point
  std::string about;  // one sentence under the table: what the number says
};

// ONE GAME OF A HUB THAT SHOWS SEVERAL (`HubSpec::plays`): what differs from one to the next. The
// hub asks each one's servers and masters in its own protocol, takes each one's maps from its own
// files and gives each a tab on every page (docs/hub.md § Several games on one hub).
struct HubGame {
  std::string id;    // one of `HubSpec::games` ("q2"): what `game_of`, `demo_game` and ?game= say
  std::string name;  // the tab's word ("Quake II")
  // Its servers' own status query (no `status`: its servers are not browsed) and the masters its
  // own install names for its browser, asked beside the shared folder's of this game.
  net::ServerQuery browse;
  std::function<std::vector<std::string>()> known_masters;
  // The game's own files mounted into `out`, found from the hub's `--content` word: a folder, or a
  // word the game knows, handed on unread. False with the reason in a visitor's words when this
  // computer has none: the game then has a tab only while a match of it is on. Called once, off
  // the pages' thread; what it mounts is read from that thread and the pages' alike.
  std::function<bool(std::string_view content, vfs::SearchPath& out, std::string& error)> open;
  // As `HubSpec::map_files` and `map_shown`, for this game's maps.
  std::function<bool(std::string_view map, const vfs::SearchPath& files,
                     std::vector<std::string>& names, std::string& error)>
      map_files;
  // As `HubSpec::preview_files`, for this game's maps.
  std::function<bool(std::string_view map, const vfs::SearchPath& files,
                     std::vector<std::string>& names, std::string& error)>
      preview_files;
  std::function<bool(std::string_view map)> map_shown;
  // The Play page's order (map_groups.hpp): the maps played most, the most played first, then those
  // that came with the game, as it lists them; any other map follows by name. Names as the files
  // have them, lower case; one the hub lacks is passed over, so the lists name all there are.
  std::vector<std::string> popular_maps, built_in_maps;
  // Whether a match of this game can be played in a page. False (only watched): the Play page and
  // its form for a visitor's own map leave the game out.
  bool played_in_page = true;
  // The folders of its install that hold its packs, lower case, in the order it mounts them
  // ("baseq2"): what the Your files page takes of a visitor's own copy (files_page.hpp). Empty: the
  // packs lie in the picked folder itself.
  std::vector<std::string> own_folders;
};

// A line a row writes along with its own, so two settings that mean one thing move together: when
// the row is put to `when` (`other`: to any other value), `name` is put to `value`; with `was`
// set, only if it stood at that.
struct HubAlong {
  std::string when;
  bool other = false;
  std::string name, value;
  std::string was;
};

// A row of the Settings page (settings_page.hpp): one setting of the game's console.
struct HubSetting {
  enum class Kind : uint8_t { slider, toggle, choice };
  std::string name;   // the setting as the console knows it ("sensitivity")
  std::string label;  // what the page calls it
  Kind kind = Kind::slider;
  std::string value;                                         // the game's default
  double min = 0, max = 1, step = 0.01;                      // slider
  std::string off = "0", on = "1";                           // toggle: the value each way
  std::vector<std::pair<std::string, std::string>> choices;  // choice: value, label
  std::string about;  // a few words beside the label ("" none)
  std::vector<HubAlong> along;
  // The toggle row that turns this one off: while that one is on, this is dimmed, cannot be changed
  // and keeps its own value, which the page goes on showing ("": none).
  std::string off_by;
  // A choice shown in a window over the page, a card for each with its picture
  // (`HubSpec::setting_pictures`); the row says the one chosen.
  bool pictures = false;
  std::vector<std::string> games;  // the games it concerns (empty: all): whose pictures are shown
};

// THE PICTURES OF A SETTING'S CHOICES (pick_window.hpp): what `setting` at `value` looks like in
// `game`, drawn by the game out of its own content (the hub's --content word, as HubStills has it).
struct HubSettingPictures {
  // The picture's cache key: a digest of everything that draws it. "" when there is none.
  std::function<std::string(std::string_view content, std::string_view game,
                            std::string_view setting, std::string_view value, int width,
                            int height)>
      key;
  // Drawn into `rgba` at `width` x `height`, off the pages' thread and never beside a map's still
  // (`HubStills::render`). False with the reason.
  std::function<bool(std::string_view content, std::string_view game, std::string_view setting,
                     std::string_view value, int width, int height, std::vector<uint8_t>& rgba,
                     std::string& error)>
      draw;
};

// What a film needs of one game: its content paths, named as `HubSpec::demo_files` names them.
struct FilmShare {
  std::string game;  // one of `HubSpec::games` ("" on a hub of one game)
  std::vector<std::string> names;
  // Files the game made for the film, written into the pack as they are (where the map's own things
  // stand before anyone has come). They hold nothing of the game's files: a hub that sends only
  // free content (docs/hub.md) sends them too.
  struct Made {
    std::string name;
    std::vector<uint8_t> bytes;
  };
  std::vector<Made> made;
};
// What the game is asked about a film with.
struct FilmAsk {
  const movie::FilmFiles& film;   // its text, and the recordings and models it brings
  std::span<const uint8_t> pack;  // all of it: the `.gesz`
  std::string_view content;       // the hub's --content word, as `open` has it ("" none)
  // A game's own files; null when this hub has none, or is still opening them. They stay as they
  // are until the answer is given.
  std::function<const vfs::SearchPath*(std::string_view game)> files;
};

struct HubSpec {
  std::string game;                // the game's name, on every answer ("Shooter's Edge")
  std::string id;                  // a short lower-case name for files and links ("shooters_edge")
  uint32_t protocol = 0;           // the game's (net/packet.hpp's protocol_id)
  std::vector<HubMode> modes;      // the filter buttons, in this order
  std::string score = "score";     // what a player's score column is called ("frags", "time")
  bool score_low_first = false;    // a time sorts lowest first
  bool score_ms = false;           // a score is a time in milliseconds, shown as m:ss.cc
  std::vector<HubColumn> columns;  // how its own report columns read (unhinted: name, number)
  // The pages' look (style.cpp): "" the engine's own, "arena" (warm charcoal and ember), "alpine"
  // (glacier and night sky). Only colours change; every page has the same shapes.
  std::string look;
  std::vector<std::string> own_folders;  // as `HubGame::own_folders`, for a hub of one game
  // What a game's place is called on the pages ("map"; Fall Line's runs name a "seed"): the Demos
  // page's column and search field, and the word before a place that is only a number.
  std::string map_word = "map";
  uint16_t http_port = 28080;  // the hub's web port when none is given
  // THE GAMES, EACH WITH ITS OWN SERVERS AND FILES. Filled, it stands in for `browse`,
  // `browse_game`, `known_masters`, `map_files`, `map_shown` and the maps' order below, which are
  // read only when it is empty (a hub of one game). `games` still lists every id `hub_games` takes.
  std::vector<HubGame> plays;
  // The game's own status protocol (net/server_list.hpp), when its servers speak one the engine's
  // status record does not: `--browse-master` and `--browse-server` list them (browse.hpp). Empty:
  // the hub reads only the engine's masters.
  net::ServerQuery browse;
  std::string browse_game;  // the game that query is of, as the shared files name it ("": any)
  // THE SHARED MASTERS (`shared`, net/shared_servers.hpp): the player's data folder, whose servers
  // folder the game's browser keeps its masters in, and the masters the game's own install names
  // for its browser, asked as well. Unset: none.
  std::function<std::string()> data_folder;
  std::function<std::vector<std::string>()> known_masters;
  std::span<const net::ShippedServer> shipped;  // the masters the game ships
  // FINER FILES FOR A PLAIN PACK (finer.hpp): better ones the game makes of its own files (larger
  // textures, letters, pictures), for a page to take over once it draws. `names`: the plain pack's
  // files, of `game` ("" on a hub of one game). `out` gets every finer file made so far under the
  // name the game's viewer looks for (relative, at most 55 characters); the hub never reads one.
  // `more`: some are still being made; it is asked again after a minute while a page wants them.
  // False: none, now or later. Asked on a thread of the hub's, one pack at a time, so it may take
  // its time; work of minutes goes on a thread of the game's own and says so (core/busy.hpp: the
  // pages show it). Unset: no page offers finer pictures.
  std::function<bool(std::string_view game, std::span<const std::string> names,
                     std::vector<std::pair<std::string, std::vector<uint8_t>>>& out, bool& more)>
      finer_files;
  // The content paths a demo (its replay file's bytes) needs, '/'-separated, lower case; a name
  // ending in '/' takes the whole folder. False with the reason when the demo does not read.
  std::function<bool(std::span<const uint8_t> demo, std::vector<std::string>& names,
                     std::string& error)>
      demo_files;
  // The files a file in the pack draws from in turn (a map's textures kept beside it), appended to
  // `more` as `demo_files` names them; each is looked at once. `files` is the content the pack is
  // made from, for a name another file explains (a map's material is a script's name, which says
  // what pictures it draws). Unset: the demo's names alone.
  std::function<void(std::string_view name, std::span<const uint8_t> bytes,
                     const vfs::SearchPath& files, std::vector<std::string>& more)>
      file_needs_in;
  // The content paths a match on `map` needs (docs/hub.md § Playing in a browser), read out of
  // `files` (the packs beside the viewer, the map among them) as `demo_files` names them; false
  // with the reason when the map does not play. Unset: the hub has no Play page.
  std::function<bool(std::string_view map, const vfs::SearchPath& files,
                     std::vector<std::string>& names, std::string& error)>
      map_files;
  // THE FILMS DRAWN IN THE PAGE (film_page.hpp): what the film needs of each game it is made with:
  // first the game whose viewer plays it, then the ones it only borrows figures from. False with
  // the reason in a visitor's words. Asked once a film file (by its hash), and again when a map it
  // lacked has come, ON A THREAD OF ITS OWN while the other hooks answer pages. Unset: the viewer
  // plays no films, and their pages offer the film itself to take home.
  std::function<bool(const FilmAsk& ask, std::vector<FilmShare>& needs, std::string& error)>
      film_files;
  // The hub keeps player stats (it runs the account service, `--accounts`): the nav bar links the
  // Leaders page (stats_page.hpp). The hub's main sets it; a game leaves it false.
  bool stats = false;
  // Whether the hub reads classic servers, so the pages link their Results (results.hpp).
  bool results = false;
  // Whether the folder of films is there, so the pages link Movies (movies.hpp); the hub's main.
  bool movies = false;
  // THE VISITOR'S SETTINGS (settings_page.hpp) for the games shown in the page: the Settings
  // page's rows, and the console lines the buttons under a game played there send. Empty: no
  // Settings page, no such button.
  std::vector<HubSetting> page_settings;
  HubSettingPictures setting_pictures;  // of the rows with `pictures`
  // THE SETTINGS SEEN AS THEY CHANGE (settings_preview.hpp): the map the page draws beside its rows
  // for a visitor who comes from none: a name among `game`'s maps ("" on a hub of one game), one
  // that shows much at a small download. "": that game's viewer draws no preview. Unset: none does.
  std::function<std::string(std::string_view content, std::string_view game)> preview_map;
  // The content paths that preview draws from, named as `map_files` names a match's: the map and
  // what stands in the picture, without the other players, their sounds and the rest. Unset: the
  // match's own (`map_files`), which a visitor may find a long wait for a settings page.
  std::function<bool(std::string_view map, const vfs::SearchPath& files,
                     std::vector<std::string>& names, std::string& error)>
      preview_files;
  std::string page_add_bot;            // adds a bot to the visitor's own match
  std::string page_ready, page_break;  // the player is ready, is not (both or neither)
  // Whether a map the packs hold is one to play (a game keeps some models as maps). Unset: all.
  std::function<bool(std::string_view map)> map_shown;
  // As `HubGame::popular_maps` and `built_in_maps`, for a hub of one game.
  std::vector<std::string> popular_maps, built_in_maps;
  // A run's input log read into its archive row (archive.hpp § Runs): the game's map, mode,
  // racers and times. Unset: the hub keeps replay files only.
  std::function<bool(std::span<const uint8_t> log, DemoRow& out, std::string& error)> run_row;
  // The front page's pictures: each map's still under each match's live board (HubStills).
  HubStills stills;
  // THE GAMES IT SHOWS (`hub_games`, config.hpp): a game that plays several games of its own
  // names them ("q1", "q2", "q3") and says which one a server's record (`game_of`) and a demo's
  // row (`demo_game`) is of; a hub set to some shows only theirs. Empty: one game, no choice.
  std::vector<std::string> games;
  std::function<std::string(const net::Status& s)> game_of;
  std::function<std::string(const DemoRow& row)> demo_game;
  // THE LOCAL MACHINE (`hub_servers local`, `hub_demos local`): the game's own servers on this
  // machine as host:port words (a range "127.0.0.1:27500-27505" asks each port), and the folders
  // a player's own recordings are kept in. Unset: "local" names nothing.
  std::string local_servers;
  std::function<std::vector<std::string>()> local_demos;
  // A game's own recordings in those folders (their file endings, ".qwd"; a ".gz" after one is
  // taken too) packed into a replay file for the archive, `name` the file's (its ending says
  // which game made it); false with the reason. Unset: only replay files (.ged) and runs
  // (.inputs) are taken.
  std::vector<std::string> demo_endings;
  std::function<bool(std::string_view name, std::span<const uint8_t> recording,
                     std::vector<uint8_t>& out, std::string& error)>
      demo_pack;
  // ANOTHER RELAY'S BROADCAST (relays.hpp): a server the browse reads may name relays carrying its
  // match on the game's own stream protocol. The game's TV node program (found beside the hub)
  // and its arguments for one, so the hub starts it when a visitor asks to watch; it must report
  // the server's address as its record's `source`, and take `--bind=<ip>`, where it listens (a hub
  // kept to this machine keeps its nodes here too). Unset: no Watch for those.
  std::string relay_program;
  std::function<std::vector<std::string>(const RelayAsk& ask)> relay_args;
  // Whether the TV node can watch this server itself, as a spectator (`RelayAsk::direct`): asked
  // for a match no relay carries. Null: only relays' broadcasts are carried.
  std::function<bool(const net::Status& s)> watch_server;
  // THE RELAYS' RECORDINGS (relay_demos.hpp): a relay's list names each recording by its file
  // name; the game reads what it can from one into the row (its mode, map, sides and recording
  // time); false (or unset) lists it by its name alone.
  std::function<bool(std::string_view name, RelayDemoRow& row)> relay_demo;
  // MAPS THE HUB LACKS (map_backends.hpp, `hub_map_backends_<game>`): the game's web map sources.
  // `map_backends` is called once at start for each game with its setting's text (the engine
  // reads none of it) and the folder fetched maps are written into, laid out as a game folder
  // (`<cache_dir>/maps/<map>.<ending>`, or a map's own pack beside it); false with the reason (a
  // warning line). `map_wanted` is asked when a content pack lacks `maps/<map>.*`: asked again for
  // the same map it starts no second fetch. `map_step` runs every turn of the hub's loop and steps
  // the fetches without blocking. The game checks what it fetches (size caps, only maps' kinds,
  // plain names). All unset: a lacking map is only said.
  std::function<bool(std::string_view game, std::string_view text, const std::string& cache_dir,
                     std::string& error)>
      map_backends;
  std::function<MapWanted(std::string_view game, std::string_view map)> map_wanted;
  // The endings a map's own file has under `maps/` (lower case, the dot with it): a content pack
  // lacking `maps/<map><ending>` lacks that map.
  std::vector<std::string> map_endings = {".bsp"};
  std::function<void(int64_t now_us)> map_step;
};

// The hub's games, each with its own servers and files: `plays`, or one row made of the fields a
// hub of one game fills (its id and name "").
std::vector<HubGame> hub_plays(const HubSpec& spec);

// A score as the page shows it: the number, or a time (`score_ms`) as m:ss.cc.
std::string score_text(const HubSpec& spec, int64_t score);
// A row's place as a page shows it: the map's name, or "seed 38" when the game's word is not "map".
std::string map_text(const HubSpec& spec, std::string_view map);

// How long a match may sit in its intermission before it drops to the bottom.
constexpr int64_t kStaleIntermissionUs = 300000000;

// The order of the cards: higher first; 0 for a node with no record.
int64_t interest(const HubSpec& spec, const HubNode& node, int64_t now_us);
// The weight the spec gives `mode` (1 when it names no such mode).
int mode_weight(const HubSpec& spec, std::string_view mode);

}  // namespace ge::hub
