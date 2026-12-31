// DEMOS: the recordings a player has, as a menu page any game opens (docs/console.md § The
// recordings page). It lists a RecordingLibrary, searches it, tells of the row picked, and keeps
// what the player keeps: folders, favourites, tags, the columns and their order.
//
//   page.open({.library = &lib, .settings = &lib_settings, .cvars = &con.cvars(), .packed =
//   shipped}); switch (page.input(presses)) {
//     case RecordingsResult::play: play(page.chosen(), page.start()); break;
//     case RecordingsResult::pick_folder: platform::pick_folder(window, "Demos"); break;
//     ...
//   }
//   page.draw(list, style);                      // or a look of the game's own over what it reads
//
// FOUR VIEWS. `list`: the search row, the rows, and a panel beside them. `board`: one recording's
// scores over the whole page. `folders`: the game's own and the player's. `columns`: which the list
// has and in what order.
//
// THE PANEL shows the scores of the row picked, or one of its lists (`RecordingsSide`): its
// moments, its players, the player's own matches, what belongs with it, and ways to hand it on.
// While one is up, the presses that step and choose go to it.
//
// ONE MATCH, ONE ROW. Recordings of one match (library_groups.hpp) are listed once, by the best of
// them, with how many views of it there are, and share the player's marks.
//
// A PLAYER'S NAME, in the panel's scores or on the board, is a way in: with the pointer on one who
// can be watched it is lit, the foot says so, and a click plays the match through his eyes. He can
// be when one of the match's recordings is his own, or when one is everybody's view and has him.
// `chosen()` is then that recording, his own first, and `start().who` his name in it. The list P
// opens does the same without a pointer. `chosen_copies()` are the match's other files, for a game
// that lets the viewer change eyes among them.
//
// PICTURES INSIDE A RECORDING (pictures.hpp) stand under the scores in the panel: its closing
// scores, then its moments with their times. A click on a moment's plays from a few seconds before
// it. A recording without any looks as it always did.
//
// ON THE NET. With `net` handed in, the player's sites (net_recordings.hpp) are asked when the page
// opens, and what they list stands in the list beside his own files. ENTER fetches one and plays it
// if it is still the one picked when it is here; H, P, V and X fetch first too. The folders' list
// has the sites after the folders, and an address is typed there.
//
// A LETTER IS A KEY unless the player is on the search row or writing tags (`typing()`).
//
// THE LIST KEEPS THE ROW while the library reads on: more recordings come in above and below, and
// the one picked stays picked, by its path.
//
// WHAT A GAME HANDS IN it gets keys for: with no `story` there is neither H nor P, with no `films`
// no V, with no `net` no sites, and the keys told leave them out (`keys`). A page left for a
// recording it started is not opened again: it stands as it was. `open` is a new visit.
//
// ge:summary The recordings page any game opens: search, places, panel lists, marks, folders, play
// ge:keywords demos-page recordings-page watch-a-demo demo-browser search scoreboard folders
// ge:keywords menu_demo_sort menu_demo_columns add-folder change-folder space-opens-scores
// ge:keywords add-from-the-net demos-from-the-net
// ge:keywords result-picture moment-pictures embedded-pictures lit_moment
// ge:keywords view-players-perspective click-a-name joined-demos chosen_copies lit-player
// ge:keywords recordings_page moments my-matches favourite tags share-a-demo
// ge:skill ui replay
// ge:test tests/replay_recordings_page_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "console/cvar.hpp"
#include "replay/library_search.hpp"
#include "replay/library_settings.hpp"
#include "replay/net_recordings.hpp"
#include "replay/picture_shelf.hpp"
#include "ui/draw.hpp"
#include "ui/list_page.hpp"

namespace ge::replay {

// Something worth seeing in a recording. Times are from its start.
struct RecordingMoment {
  int64_t at_ms = 0;
  int64_t from_ms = 0;  // where watching it begins
  std::string who, what;
  float worth = 0;  // against the recording's other moments
  int player = -1;  // his number, for a clip through his eyes; -1 nobody's
};
// A player a recording can be watched through.
struct RecordingEyes {
  int number = 0;
  std::string name, team;
  int32_t score = kNoFigure;
};
// What happened in a recording, filled in by the game while the page is up.
struct RecordingStory {
  enum class State : uint8_t { reading, ready, failed };
  State state = State::reading;
  std::vector<RecordingMoment> moments;  // as they came
  std::vector<RecordingEyes> players;
  bool one_view = false;  // recorded by one player: there are no other eyes
  // The match as a graph drawn into a box, with the time of the moment picked (-1: none is), and
  // the time a point of that box stands for (-1 none). Null: there is none.
  std::function<void(ui::DrawList& out, const ui::Rect& box, int64_t picked_ms)> graph;
  std::function<int64_t(const ui::Rect& box, ui::Vec2 at)> graph_time;
  // Whose lines the graph has: told over it, each beside a square of its colour.
  struct Side {
    std::string name;
    int32_t score = kNoFigure;
    ui::Color colour;
  };
  std::vector<Side> sides{};
};

// How the video of one recording stands. `words`: a line for a player, "making its video, 40 %".
struct RecordingFilm {
  enum class State : uint8_t { none, waiting, making, made };
  State state = State::none;
  std::string words, file;  // `file`: once it is made
};
// Videos of recordings, made by the game one after another. V asks for the picked one's, or takes
// it back while it waits or is being made.
struct RecordingFilms {
  // From `from_ms` to `to_ms` (-1: its end), named `name` ("": the game's own way), through the
  // eyes of `player` (-1: as it was recorded). Asked only of a recording that passes `check`.
  std::function<void(const RecordingFacts& facts, int64_t from_ms, int64_t to_ms,
                     const std::string& name, int player)>
      make;
  std::function<void(const RecordingFacts& facts)> stop;
  std::function<RecordingFilm(const RecordingFacts& facts)> standing;
  std::function<std::string()> line;  // of the one being made, whichever is picked; "" none
};

// Where a look drew a player's name, for the pointer: his place in `facts.players`.
struct RecordingName {
  size_t player = 0;
  ui::Rect at;
};

// Handed over as the page opens; what it points to outlives the page's use.
struct RecordingsSetup {
  RecordingLibrary* library = nullptr;
  const LibrarySettings* settings = nullptr;  // its folders, marks and the player's names
  console::Cvars* cvars = nullptr;            // holds `demo_folders`
  std::vector<RecordingFacts> packed{};       // shipped inside the game's files; listed last
  // Run on a recording before it plays: false keeps the page up with `why`, a line for a player.
  std::function<bool(const RecordingFacts& facts, std::string& why)> check{};
  // A recording's story, answered at once and good until the next call. Null: no story.
  std::function<const RecordingStory*(const RecordingFacts& facts)> story{};
  RecordingFilms films{};
  std::function<void(const std::string& path)> reveal{};  // a file shown in its folder
  // A picture of the map drawn over the box, behind the scores; false when there is none.
  std::function<bool(ui::DrawList& out, const ui::Rect& box, const std::string& map)> map_picture{};
  NetRecordings* net = nullptr;  // the player's sites on the net; null: no such thing
  // The game's own scoreboard in the look over the whole window, drawn into the box; false: it
  // can't hold this match, and the page lists who played.
  std::function<bool(ui::DrawList& out, const ui::Rect& box, const RecordingFacts& facts)> board{};
  // The same with the players' names in it: `lit` is the one under the pointer who can be watched
  // (his place in `facts.players`, -1 none), and `names` takes where each was drawn. Asked in place
  // of `board`.
  std::function<bool(ui::DrawList& out, const ui::Rect& box, const RecordingFacts& facts, int lit,
                     std::vector<RecordingName>& names)>
      named_board{};
  // A recording inside the game's files written out to `target`, on a thread of its own; false with
  // `why`, a line for a player. Null: they are files on the disk.
  std::function<bool(const std::string& path, const std::string& target, std::string& why)>
      write_packed{};
};

enum class RecordingsView : uint8_t { list, board, folders, columns };
enum class RecordingsSide : uint8_t { scores, moments, players, record, together, share };
enum class RecordingColumn : uint8_t { date, who, score, mode, map };

struct RecordingsInput {
  bool up = false, down = false, left = false, right = false;
  bool page_up = false, page_down = false, home = false, end = false;
  bool accept = false, back = false;
  bool erase = false;    // BACKSPACE
  bool remove = false;   // DELETE: a folder leaves the list, or the search is emptied
  bool folders = false;  // TAB
  bool relist = false;   // F5
  std::string typed;     // text typed this frame, a space with it
  int wheel = 0;         // rows down
  ui::Vec2 pointer;
  bool pointer_moved = false, click = false;
};

enum class RecordingsResult : uint8_t {
  none,
  play,         // `chosen()`, from `start()`
  leave,        //
  pick_folder,  // open the system's folder chooser at `pick_from()`; answer with `folder_picked`
};

struct RecordingStart {
  int64_t from_ms = 0;
  int eyes = -1;      // the player to watch through, -1 as the recording has it
  std::string who{};  // or his name as the recording writes him, where no number is known; "" none
};

class RecordingsPage {
 public:
  RecordingsPage();
  ~RecordingsPage();
  RecordingsPage(const RecordingsPage&) = delete;
  RecordingsPage& operator=(const RecordingsPage&) = delete;

  void add_settings(console::Cvars& cvars);  // `menu_demo_sort`, `menu_demo_columns`

  void open(RecordingsSetup setup);
  RecordingsResult input(const RecordingsInput& in);
  void folder_picked(const std::string& path);  // "": the player closed the chooser
  // The recordings inside the game's files, read since the page opened, in place of those handed
  // over then. The row picked stays picked.
  void set_packed(std::vector<RecordingFacts> packed);
  void say(std::string words);  // a line in the foot until the next press
  // The recording to play, once `input` said so.
  const RecordingFacts& chosen() const;
  RecordingStart start() const;
  // It and every other file of the same match, it first: good as long as `chosen()`. Those inside
  // the game's files or still on the net are left out, bar the chosen one itself.
  const std::vector<RecordingFacts>& chosen_copies() const;
  const std::string& pick_from() const;

  // Over the whole frame, in letters a game lends (ui/list_page.hpp) over whatever it drew behind,
  // or in the engine's own over a shade. `caret`: the search's caret shows in this frame.
  // `problems`: what did not fit.
  void draw(ui::DrawList& out, const ui::PageLetters& letters, bool caret = true);
  void draw(ui::DrawList& out, const ui::MenuStyle& style, bool caret = true);
  const std::vector<std::string>& problems() const;

  // WHAT A LOOK READS. `refresh` first, once a frame: the library may have read more.
  void refresh();
  RecordingsView view() const;
  const std::string& note() const;  // a line that goes before `foot`; "" none
  std::string foot() const;         // what the row picked is
  // The keys that act now, the most needed first and the way back last. `few`: a narrow window's,
  // without those a player can do without being told.
  std::vector<std::string> keys(bool few) const;
  // The map's picture over `box`; false when there is none.
  bool map_behind(ui::DrawList& out, const ui::Rect& box, const RecordingFacts& facts) const;
  LibraryState library_state() const;
  std::string plain(std::string_view name) const;  // a decorated name as plain letters

  // The search row, or the tags being written in its place.
  bool typing() const;
  bool tagging() const;  // the row holds tags and a note
  const std::string& words() const;
  const std::string& tag_words() const;
  const std::string& address() const;  // of a site, being typed in the folders' list
  bool takes_sites() const;            // the folders' list ends in "ADD FROM THE NET"
  bool asking_the_net() const;
  std::string place() const;  // the folder listed, "ALL DEMOS" for every one
  bool on_folders() const;    // the FOLDERS button is picked

  // The rows.
  size_t count() const;
  size_t selected() const;
  const RecordingFacts& row(size_t i) const;
  const RecordingFacts* selection() const;  // null: nothing found
  const std::vector<RecordingColumn>& columns() const;
  std::string cell(size_t i, RecordingColumn column) const;
  std::string label(size_t i) const;  // the row in one text: a file not read yet, or unreadable
  // Whose recordings of the match there are, everybody's view being one: 1 for one alone, or for
  // one recording in two places.
  size_t views(size_t i) const;
  bool favourite(size_t i) const;
  bool faded(size_t i) const;         // refused, or watched to its end
  bool tied_to_next(size_t i) const;  // of one series with the row below
  // The columns' own list: all of them, shown or not.
  struct ColumnRow {
    RecordingColumn column = RecordingColumn::date;
    bool shown = true, no_room = false;
  };
  const std::vector<ColumnRow>& column_rows() const;
  size_t column_selected() const;

  // The player whose name is under the pointer, when he can be watched: his place in the facts'
  // of the row picked. -1: nobody.
  int lit_player() const;

  // The pictures inside the recording picked (pictures.hpp); null while they are read, or when it
  // is no file here. And the moment's under the pointer: its place among them, -1 none.
  const ShownPictures* pictures() const;
  int lit_moment() const;

  // The panel.
  RecordingsSide side() const;
  std::string side_title() const;
  std::string side_note() const;  // in place of rows, or under them; "" none
  struct SideRow {
    std::string lead, words, name;
  };
  const std::vector<SideRow>& side_rows() const;
  size_t side_selected() const;
  int64_t moment_picked() const;        // its time in the recording, -1 none
  const RecordingStory* story() const;  // of the row picked; null: none is handed in

  struct Folder {
    std::string path;
    bool own = false;    // the game's: it stays
    bool site = false;   // on the net: `path` is its address
    std::string says{};  // beside it
  };
  const std::vector<Folder>& folders() const;  // the row after the last adds one
  size_t folder_selected() const;

  // The first row to draw when `fits` rows fit: of the view shown, of the panel, and of the board's
  // `all` lines.
  size_t first_row(size_t fits);
  size_t first_side_row(size_t fits);
  size_t first_line(size_t all, size_t fits);

  // WHAT A LOOK GIVES BACK, for the pointer: the boxes it drew, rows from the first drawn on. A box
  // of no size: not drawn.
  struct Boxes {
    std::vector<ui::Rect> rows, side;
    ui::Rect search, folders, place, graph;
    ui::Rect scores;                   // the panel while it shows them
    std::vector<RecordingName> names;  // in it, or on the board
    std::vector<ui::Rect> moments;     // the moments' pictures in it, from the first on
    std::vector<std::pair<RecordingColumn, ui::Rect>> heads;
    std::vector<RecordingColumn> no_room;  // columns that did not fit
  };
  void take_boxes(Boxes boxes);

  struct State;

 private:
  std::unique_ptr<State> st_;
};

// A match's players as a board lists them: the best team first when they played in teams, the
// highest score first within it, spectators last. Positions in `facts.players`.
std::vector<size_t> board_order(const RecordingFacts& facts);

// "2004-03-19 21:40", "12:30".
std::string when_text(const RecordingFacts& facts);
std::string length_text(const RecordingFacts& facts);
std::string clock_text(int64_t ms);
// Who played, the winner first: "red vs blue", "ada and 5 more", "ada". And their score: "30-12",
// or the best one's alone. "" where the recording does not say.
std::vector<std::string> who_played(const RecordingFacts& facts, const PlainName& plain);
std::string who_text(const RecordingFacts& facts, const PlainName& plain);
std::string score_text(const RecordingFacts& facts);

// `menu_demo_columns` read and written: names with spaces between; one left out is hidden.
std::vector<RecordingsPage::ColumnRow> read_columns(std::string_view setting);
std::string write_columns(const std::vector<RecordingsPage::ColumnRow>& rows);
std::string_view column_name(RecordingColumn column);

}  // namespace ge::replay
