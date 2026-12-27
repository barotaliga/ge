// SHOOTER'S EDGE'S DEMOS PAGE (the main menu's DEMOS, `menu_demos`): every recording in the folders
// the player picked, searched and listed by what it is of, with the scoreboard it ended with. The
// recordings are the engine's library (replay/library.hpp), filled beside the menu and the game
// by the loaded game's reader (client/demo_library.hpp); this page only asks it.
//
// - WHAT IS LISTED: a row a recording: its day, map, mode and how it ended ("koff 203 - 187 =sa=").
//   One not read yet, or that names nobody, has its file's name. The newest first; `menu_demo_sort`
//   (Quake II spells it `ui_sortdemos`) lists them by name, age or size, either way round, and O
//   turns through those orders.
// - THE PLACES: LEFT and RIGHT turn ALL DEMOS, each folder, and IN THE GAME: the recordings inside
//   its packs, which are no files in any folder and come with their facts from the window
//   (`set_packed`). They are part of ALL DEMOS too.
// - THE SEARCH: the row over the list (F, a click, or UP from the first recording). What is typed
//   narrows the list at once: maps, players, teams, servers, modes, dates and scores, in the
//   library's words (`map:dm3 player:x 2004`). DOWN or ENTER goes to the list.
// - THE FOLDERS: SELECT FOLDER over the list opens the folders: ENTER on one changes it and on ADD
//   FOLDER adds one, each through the system's own folder window (`DemosAction::pick_folder`, the
//   window's answer to `folder_picked`); DELETE takes one off the list, its files left alone. The
//   game's own folder is always there.
// - THE BOARD: the selected recording's scoreboard stands small beside or under the list, a picture
//   of its map behind it; SPACE
//   shows it over the whole screen in the game's own board, and SPACE or ESCAPE takes it down.
// - PLAYING: ENTER (or a click on the selected one) asks the window's check (`set_check`,
//   client/demo_check.hpp): a file that is no demo says why at the foot and nothing starts. One
//   that is gives `play` with its path (`chosen`).
// - THE MOMENTS: H lists the selected recording's highlights beside the list
// (shooter/match_story.hpp),
//   everyone's or, with LEFT and RIGHT, one player's; ENTER watches from the one picked. P lists
//   its players: ENTER watches the match through the eyes of the one picked.
// - THE MARKS (replay/library_marks.hpp): L makes the selected recording a favourite (a star before
//   it) or no longer one, T types its tags and note over the search row (`#final #4on4 a note`),
//   and the search finds them (`tag:final is:new`). How far one was watched is kept: ENTER goes on
//   from there, B plays it from its start.
// - HIS OWN MATCHES (replay/library_record.hpp): M sums those the player played in, won and lost by
//   map or, with LEFT and RIGHT, by opponent; ENTER on one lists them (`is:mine map:dm3`). He goes
//   by `name` and the names in `demo_my_names`.
// - WHAT BELONGS TOGETHER (replay/library_groups.hpp): a match recorded several times is one row,
//   the fullest recording of it; matches one after another between the same two sides stand joined.
//   G lists them: each map of the series and who won it, then the match's other recordings.
// - DEMOS ON THE NET (client/demo_net.hpp): what the player's sites keep stands in the list beside
//   his own. ENTER on one fetches it, the foot says how far it is, and it plays once it is here if
//   he stayed on it; H, P, V and X fetch it first too, then do what they do. ADD FROM THE NET in
//   the folders' list types a site's address there.
// - TO SHARE (X, demos_share.cpp): a copy of the recording under a name that says who played, where
//   and when, or a video of its best moment (`DemosAction::share`; client/demo_share.hpp).
// - A VIDEO: V asks for the selected recording as a video (`DemosAction::video`; the window makes
//   it beside the game, client/video_save.hpp), the foot says how far it is, V again stops it, and
//   E shows the finished file in its folder.
//
// Drawn in the modern menu's look (demos_modern.cpp), in the loaded classic game's letters
// (demos_classic.cpp), or whole by a game's own look (own_look.hpp `demos`), each from the same
// `line`s; the look hands back its boxes (`set_boxes`).
//
// ge:summary The DEMOS page: every recording in the player's folders, searched, with its scoreboard
// ge:keywords demos page demo-browser menu_demos search folders add-folder change-folder scoreboard
// ge:keywords library places packed menu_demo_sort space-board final-score
// ge:keywords my-matches won lost series duplicates copies demo_my_names
// ge:keywords moments highlights-panel players-panel watch-from favourite tags note resume marks
// ge:skill ui shooter
// ge:test tests/shooters_edge_menu_demos_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "replay/library.hpp"
#include "replay/library_marks.hpp"
#include "replay/library_record.hpp"
#include "shooter/match_story.hpp"
#include "shooters_edge/menu/classic_art.hpp"
#include "shooters_edge/menu/list_columns.hpp"
#include "shooters_edge/menu/scoreboard.hpp"
#include "ui/draw.hpp"
#include "ui/menu.hpp"
#include "ui/menu_view.hpp"

namespace ge::console {
class Console;
}

namespace shooters_edge::menu {

// `into` and `out`: another list or the board came up or went (the menu's sounds).
enum class DemosAction : uint8_t {
  none,
  into,
  out,
  leave,
  play,
  pick_folder,
  video,
  show_video,
  share
};

// Where watching begins, asked of the window with the recording (`DemosPage::watch_from`).
struct DemosStart {
  double at_s = 0;
  int slot = -1;  // the player watched; -1: the recording's own choice
};

// What a click does on a box a look drew (`set_boxes`).
enum class DemosPress : uint8_t {
  back,
  play,
  prev_place,
  next_place,
  search,
  folders,
  board,
  video,
  columns,
  moments,
  players
};
struct DemosButton {
  ge::ui::Rect box;
  DemosPress press = DemosPress::back;
};

// One recording as every look writes it, in plain letters.
struct DemoLine {
  std::string day;       // "2008-02-24"
  std::string map;       // "dm2", "" unknown
  std::string mode;      // "4on4"
  std::string who;       // "SR vs TST", "ada and 5 more", or the file's name
  std::string score;     // "524-345", the best's where many played, "" none told
  std::string ended;     // both in one: "SR vs TST 524-345"
  bool named = false;    // `who` is the file's name
  bool refused = false;  // no recording this game reads
  bool watched = false;  // to its end
};

// THE LIST'S COLUMNS (list_columns.hpp), arranged by the player and kept in `menu_demo_columns`.
struct DemosColumn {
  enum : uint8_t { date, who, map, score, mode };
};
inline constexpr int kDemosColumns = 5;
const ListColumnsSpec& demos_columns();
// What a line writes in a column.
const std::string& demos_cell(const DemoLine& line, int column);

// One row of the folders' list: a folder, a site on the net (`path` its address), or, last and with
// no `path`, ADD FOLDER and ADD FROM THE NET.
struct DemoFolder {
  std::string name, path;
  bool own = false;   // the game's own: always searched
  bool site = false;  // on the net
};

// What X asks for of the selected recording, under a name that says what it is.
struct DemosShare {
  enum class What : uint8_t { copy, moment } what = What::copy;
  std::string path;             // the recording's file, or its name in the game's packs
  bool packed = false;          // the latter
  std::string name;             // the file's to be, without its extension
  double from_s = 0, to_s = 0;  // a moment
  int slot = -1;                // whose; -1 nobody's in particular
};

// THE LIST BESIDE THE RECORDINGS, where the board stands otherwise: the selected one's moments, its
// players, what it belongs with (its series and other recordings of it), or the player's own
// record.
enum class DemosPanel : uint8_t { none, moments, players, match, mine, share };
struct DemosPanelRow {
  std::string at;     // "12:07", a player's score, a map's number, how many matches
  std::string words;  // "quad, 5 kills"; his name; "dm3 103-88"; "dm3"
  std::string who;    // the player; his team; who won; "12-4"
};

class DemosPage {
 public:
  // The rows over the list, as `selected()` names them.
  static constexpr int kSearch = -2, kFolders = -1;

  // Registers `menu_demo_sort` and `menu_demo_columns` on `con`, which must outlive the page.
  void add_cvars(ge::console::Console& con);
  // The recordings searched; null: only the packs'. It must outlive the page.
  void set_library(ge::replay::RecordingLibrary* library) { library_ = library; }
  // The player's marks; null: none are kept. They must outlive the page.
  void set_marks(ge::replay::RecordingMarks* marks) { marks_ = marks; }
  // The names the player goes by, his own matches found by them; null: they are not known. They
  // must outlive the page.
  void set_mine(const ge::replay::MyMatches* mine) { mine_ = mine; }
  // The game's own folder, always searched.
  void set_own_folder(std::string path) { own_folder_ = std::move(path); }
  // The recordings inside the game's packs, `path` the name each plays by.
  void set_packed(std::vector<ge::replay::RecordingFacts> demos);
  // The window's check of a picked file: true with its facts line, false with why it is no demo.
  using Check = std::function<bool(const std::string& path, std::string& facts, std::string& why)>;
  void set_check(Check check) { check_ = std::move(check); }

  // VIDEOS (client/video_save.hpp): how the video of a recording stands ("" nothing to tell), and
  // the file it was saved as ("" none). V asks for one or takes it back, E shows the file.
  struct Videos {
    std::function<std::string(const std::string& path)> words, saved;
  };
  void set_videos(Videos videos) { videos_ = std::move(videos); }

  // THE SITES ON THE NET (client/demo_net.hpp), each call by a site's address or by the path its
  // recording has here: a site added ("" or why not) and taken off, a recording fetched, the file
  // it then is on this computer ("" not yet), how that stands, and whether a site is being asked.
  struct Net {
    std::function<std::vector<std::string>()> sites;
    std::function<std::string(const std::string& address)> add;
    std::function<void(const std::string& site)> remove;
    std::function<void(const std::string& path)> fetch;
    std::function<std::string(const std::string& path)> file, words;
    std::function<bool()> listing;
  };
  void set_net(Net net) { net_ = std::move(net); }
  // The sites' recordings not on this computer yet.
  void set_net_rows(std::vector<ge::replay::RecordingFacts> demos);
  int times_opened() const { return times_opened_; }
  bool up() const { return up_; }
  void tell(std::string words) { note_ = std::move(words); }
  // After DemosAction::share.
  const DemosShare& share() const { return share_; }

  // What happens in the recording at `path` (`packed`: inside the game's packs), being read when it
  // is not known yet (client/demo_story.hpp). Unset: H and P do nothing.
  using Stories =
      std::function<const ge::shooter::MatchStory&(const std::string& path, bool packed)>;
  void set_stories(Stories stories) { stories_ = std::move(stories); }
  // After DemosAction::play: where watching begins, and through whose eyes.
  const DemosStart& start() const { return start_; }

  // A map's picture, drawn dimmed behind its match's scores (client/map_pictures.hpp); null where
  // there is none, or none yet.
  using Pictures = std::function<const ge::ui::Image*(const std::string& map)>;
  void set_pictures(Pictures pictures) { pictures_ = std::move(pictures); }

  void open();
  // It has been opened since the start: what costs a moment (the packs' recordings read) begins.
  bool opened() const { return opened_; }
  DemosAction input(const ge::ui::MenuInput& in);
  // The search row has the keyboard: letters typed are its words, or the marks edited in it.
  bool wants_text() const {
    return adding_ || (!in_folders_ && !columns_.up() && !board_ && !in_panel() && typing());
  }
  // The demo to play or make a video of (after DemosAction::play and video) or the video to show
  // (after show_video), and what the check said of it.
  const std::string& chosen() const { return chosen_; }
  const std::string& facts() const { return facts_; }
  // After DemosAction::pick_folder: where the system's window starts, and its answer ("" when the
  // player cancelled; `why` when it could not open). True when a folder was added or changed.
  std::string pick_from() const;
  bool folder_picked(const std::string& path, const std::string& why);

  void draw(ge::ui::DrawList& list, int width, int height, const ge::ui::MenuStyle& style);
  void draw_classic(ge::ui::DrawList& list, const ClassicArt& art, int width, int height, double t);
  const std::vector<std::string>& problems() const { return problems_; }

  // WHAT A LOOK DRAWS. The list up: the recordings, or with `in_folders` the folders.
  bool in_folders() const { return in_folders_; }
  int count() const;
  int selected() const { return in_folders_ ? folder_at_ : at_; }
  // The first row drawn where `fits` do, the selection kept in view.
  int first_row(int fits);
  // "3-12 of 200" where `fits` rows are drawn from `first`; "" when all are.
  std::string range_words(int first, int fits) const;
  const ge::replay::RecordingFacts* row(int i) const;
  DemoLine line(int i) const;
  const std::vector<DemoFolder>& folders() const { return folders_; }
  // The columns being arranged (C, or a press on their heads) beside the list, which shows each
  // change at once: UP and DOWN pick one, LEFT and RIGHT move it, ENTER hides or shows it. The
  // boxes a look hands back (`set_boxes`) are then these rows'.
  bool in_columns() const { return columns_.up(); }
  ListColumns& columns() { return columns_; }
  const ListColumns& columns() const { return columns_; }
  // The moments or players up (H, P): the title, the rows (none while it is read: `panel_note`
  // says so) and the one picked; the first drawn where `fits` do. Their boxes are `set_boxes`' too.
  bool in_panel() const { return panel_ != DemosPanel::none; }
  DemosPanel panel() const { return panel_; }
  // Rows `i` and `i + 1` are matches of one series: a look joins them.
  bool series_goes_on(int i) const;
  std::string panel_title() const;
  std::string panel_note() const;
  const std::vector<DemosPanelRow>& panel_rows();
  int panel_selected() const { return panel_at_; }
  int panel_row(int fits);
  // The match over time, over the highlights (shooter/match_timeline.hpp): null where there is
  // none.
  const ge::shooter::MatchStory* timeline() const;
  // Drawn in `box`: a press on it watches from there.
  void draw_match(ge::ui::DrawList& list, const ge::ui::Rect& box, float unit);
  static constexpr float kBoardDark = 0.6f;  // the map's picture behind the whole scoreboard
  // The selected one's map over all of `box`, cut to its shape and darkened by `dark` (0 to 1).
  void draw_map(ge::ui::DrawList& list, const ge::ui::Rect& box, float dark, float radius) const;
  std::string place_name() const;
  // THE SEARCH ROW: what it is for ("search", "tags and note"), its words, what it says while it is
  // empty, and whether it has the keyboard.
  const std::string& search() const { return search_; }
  bool typing() const { return editing_ || (!in_folders_ && at_ == kSearch); }
  std::string typed_label() const { return editing_ ? "tags and note" : "search"; }
  const std::string& typed() const { return editing_ ? edit_ : search_; }
  // The keys at the foot, what each does now; `few`: where there is room for a few alone.
  std::vector<std::string> keys(bool few) const;
  // How far the library is ("812 of 3000 read"), or how many are listed.
  std::string state_words() const;
  // What the page has to say now: its own note, else how a video stands.
  const std::string& note() const { return note_.empty() ? video_note_ : note_; }
  // The key that shows the selected recording's video, when it has one ("E SHOW VIDEO").
  bool video_saved() const { return !video_file_.empty(); }
  // The selected recording (null on the rows over the list), its board (null: it tells no scores),
  // its day, map (its board has that as a title), mode, length and server in a line, and whether
  // the board has the whole screen.
  const ge::replay::RecordingFacts* selection() const { return row(in_folders_ ? -1 : at_); }
  bool selection_packed() const {  // it is inside the game's packs
    return selection() != nullptr && listed_[static_cast<size_t>(at_)].from == From::packs;
  }
  bool selection_on_net() const {  // and not fetched
    return selection() != nullptr && listed_[static_cast<size_t>(at_)].from == From::net &&
           local_path().empty();
  }
  // What the player keeps of a row, null nothing; and where he stopped watching the selected one,
  // s (0: it is new or was seen to its end).
  const ge::replay::RecordingMark* mark(int i) const;
  double stopped_at_s() const;
  const Scoreboard* board() const;
  std::string about() const;
  bool board_up() const { return board_ && board() != nullptr; }
  BoardView& board_view() { return board_view_; }
  // The first of `rows` players a whole-screen board with room for `fits` draws: UP and DOWN move
  // it.
  int board_row(int fits, int rows);
  // The rows' boxes from the first row drawn, the look's buttons, and what it found wrong.
  void set_boxes(std::vector<ge::ui::Rect> rows, std::vector<DemosButton> buttons,
                 std::vector<std::string> problems);

 private:
  enum class From : uint8_t { files, packs, net };
  struct Listed {
    const ge::replay::RecordingFacts* facts = nullptr;  // in `list_of` it
    From from = From::files;
    uint32_t row = 0;  // its place in that list
  };
  const ge::replay::RecordingRows& list_of(const Listed& l) const {
    return l.from == From::files ? *rows_ : l.from == From::packs ? *packed_ : *net_rows_;
  }
  // Where the selected recording's bytes are: its path, of a site's the file fetched ("" none yet).
  std::string local_path() const;
  // demos_mine.cpp: the group of `kind` a row is in, null none; what the foot says of both and of
  // how the match went for the player; the two panels.
  const ge::replay::RecordingGroup* group(int i, ge::replay::GroupKind kind) const;
  std::string belongs_words() const;
  std::string my_names() const;  // "anna, bee"
  void match_rows();
  void mine_rows();
  std::string against_words(const std::string& name) const;
  const ge::replay::RecordingRows* own_rows() const;
  DemosAction accept_match();
  DemosAction accept_mine();
  // demos_share.cpp: the rows of X, the picked one asked for, and a recording fetched.
  void share_rows();
  DemosAction accept_share();
  std::string share_name() const;
  const ge::shooter::StoryMoment* best_moment() const;
  DemosAction fetch(DemosAction then, DemosPanel panel = DemosPanel::none);
  DemosAction play_fetched();
  DemosAction go_on_fetched();
  DemosAction input_site(const ge::ui::MenuInput& in);
  void gather(bool again = false);
  void read_folders();
  int places() const, folder_places() const;
  static void mix(std::vector<Listed>& rows, int order);
  void turn_place(int by);
  void select(int at);
  DemosAction input_list(const ge::ui::MenuInput& in);
  DemosAction open_panel(DemosPanel panel);
  DemosAction input_panel(const ge::ui::MenuInput& in);
  const ge::shooter::MatchStory* story() const;
  DemosAction go_on();  // demos_marks.cpp
  void change_mark(const std::function<void(ge::replay::RecordingMark&)>& how);
  void begin_marks_edit();
  DemosAction input_marks_edit(const ge::ui::MenuInput& in);
  std::string mark_words() const;
  // What was typed put in `row`, `most` bytes at most; false: nothing was.
  static bool type_in(std::string& row, const ge::ui::MenuInput& in, size_t most);
  DemosAction input_folders(const ge::ui::MenuInput& in);
  DemosAction press(DemosPress p);
  DemosAction play();
  DemosAction play(const ge::replay::RecordingFacts& f, From from);
  DemosAction video();
  bool playable(const std::string& path, From from, std::string& facts);
  void read_videos();
  DemosAction show_board();

  ge::console::Console* con_ = nullptr;
  ge::replay::RecordingLibrary* library_ = nullptr;
  Check check_;
  std::string own_folder_;
  std::shared_ptr<const ge::replay::RecordingRows> packed_, net_rows_;
  Net net_;
  std::string awaited_;  // the recording being fetched, while it is the selected one,
  DemosAction awaited_for_ = DemosAction::play;  // and what was asked of it: played, a video,
  DemosPanel awaited_panel_ = DemosPanel::none;  // or this panel opened
  bool adding_ = false;                          // a site's address being typed in `edit_`
  bool up_ = false;
  bool opened_ = false, in_folders_ = false, board_ = false;  // what is up
  bool editing_ = false;                                      // the tags and the note, in `edit_`
  bool by_opponent_ = false;                                  // the player's record, else by map
  DemosPanel panel_ = DemosPanel::none;
  int times_opened_ = 0;
  DemosShare share_;
  int order_ = -2;  // menu_demo_sort

  ListColumns columns_{demos_columns()};

  const ge::replay::MyMatches* mine_ = nullptr;
  ge::replay::MyRecord record_;        // as M opened on it
  std::vector<std::string> panel_go_;  // what each row of it searches for
  std::vector<uint32_t> panel_match_;  // each row's recording in the list the match is in

  ge::replay::RecordingMarks* marks_ = nullptr;
  std::string edit_;

  Pictures pictures_;
  Stories stories_;  // demos_panel.cpp
  DemosStart start_;
  int panel_at_ = 0, panel_first_ = 0;
  ge::ui::Rect time_box_;               // the timeline's, as drawn
  int panel_who_ = -1;                  // the moments' player, an index into the story's; -1 all
  std::vector<DemosStart> panel_from_;  // where each row begins
  std::vector<DemosPanelRow> panel_rows_;

  std::shared_ptr<const ge::replay::RecordingRows> rows_;  // the library's list `listed_` is off
  std::vector<Listed> listed_;
  uint64_t made_from_ = 0, marked_from_ = 0;
  std::string made_for_;  // the search, place and order `listed_` answers
  std::string search_;
  int place_ = 0;  // 0 all, then the folders and sites of `folders_`, then the packs
  int at_ = 0, first_ = 0;

  std::vector<DemoFolder> folders_;
  int folder_at_ = 0, folder_first_ = 0;
  int picking_ = -1;  // the folder being changed; -1 one added

  int board_first_ = 0;
  BoardView board_view_;
  mutable const ge::replay::RecordingFacts* board_of_ = nullptr;
  mutable Scoreboard board_rows_;

  std::string chosen_, facts_, note_;
  Videos videos_;
  std::string video_note_, video_file_;  // of the selected recording, read each frame
  std::vector<ge::ui::Rect> cells_;
  std::vector<DemosButton> buttons_;
  std::vector<std::string> problems_;
};

// What a recording's end reads as: the two teams or duellers, the winner first, and their scores;
// else the best, how many more played, and the best's score; "" when it tells nobody.
struct EndedWords {
  std::string who, score;
};
EndedWords ended_words(const ge::replay::RecordingFacts& f);
// The board a recording's facts hold, for the games' own boards.
Scoreboard kept_board(const ge::replay::RecordingFacts& f);
// "10:18".
std::string length_words(int64_t duration_ms);

// What a recording was played on: its map's own title, else the map's name.
std::string played_on(const ge::replay::RecordingFacts& f);

}  // namespace shooters_edge::menu
