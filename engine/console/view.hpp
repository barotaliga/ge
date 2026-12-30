// THE DROP-DOWN CONSOLE: what a player sees and types when they press the key above Tab (the
// backquote, under the tilde: `bind ` toggleconsole` is every game's default). It slides down
// from the top of the screen over the game, holding everything that happened: the console's own
// output, the commands typed, the chat (to all, to the team, whispers), the server's messages and
// the game's events, each line kept with its kind and the time it came. Closed, the newest few
// lines show at the top of the screen for a few seconds (the notify lines).
//
// THE INPUT LINE. Typed text is edited in place (left, right, home, end, backspace, delete), Tab
// completes a name (twice: lists every match), and so does Right at the end of the line, Down and
// Up walk the suggestions (AUTOCOMPLETE) or else the history, Page Up, Page Down and the wheel
// scroll the lines (the other keys: docs/console.md § The drop-down console). Enter submits it:
//   - a line starting with `/` or `\` is a command (that character dropped): `/r_bloom 0`;
//   - a line starting with `//` is a note: shown in the scrollback, never run or said;
//   - any other line is a CHAT message (`say <line>`) while `con_chat` is 1 (a multiplayer game
//     sets it), a command while it is 0 (single player: there is nobody to chat to), with 2
//     a command when its first word names a command, alias or setting (any case), else chat, and
//     with 3 said to the team. A game with its own setting for it (`game_chat`) rules over it.
//
// CHAT goes out through the game's `Chat` sender (net/session.hpp's chat in a multiplayer game);
// with none set, a line is shown locally as said. The chat COMMANDS (`say`, `say_team`,
// `say_near`, `whisper`, the `messagemode` family) and the voice buttons are not the view's: a
// multiplayer game opts into them with console/talk.hpp's `add_talk`, so a single-player game
// has none.
//
// THE CHAT LINE (`open_chat`): the one-line prompt a `messagemode` opens over the game (the
// console stays up). While it is open the typed text and the edit keys are its, Enter says it
// to whom it was opened for and closes it, Escape closes it unsaid. `typing()` is true while
// either the console or the chat line has the keyboard.
//
// THE VIEW HOLDS NO PIXELS: it is the model a renderer draws (the 2D layer's text pass in the
// app, the CPU raster in the `console` lab), so it is tested and pictured headless. Its cvars:
// con_height (the share of the screen it covers), con_speed (screens a second it slides),
// con_lines (the scrollback kept), con_notify (0: no notify lines), con_notify_lines,
// con_notify_time, con_clearnotify (1: opening or closing the console lets the notify lines so
// far go), con_chat, con_suggest (how
// many suggestions the list under the input line holds), con_bgalpha (how much of the game the
// panel hides); and con_font, the charset its text is written in
// (docs/charsets.md: terminal, mono, ...; "" the 2D layer's own UI font); con_history (typed lines
// kept, in .conhistory); con_scroll (scrolled back, 1 a new line and 2 a key typed bring the newest
// lines back).
//
// `clearnotify` lets the notify lines so far go. `remotemode [address [password]]` sends each line
// typed without a slash to the game's `rcon` command, the prompt `#` (the address and password set
// `rcon_address` and `rcon_password` when the game has them); again, it ends. con_scale sizes the
// text (0: as drawn). A game shows what it is loading on the console's foot (`set_foot`).
//
// `condump [name]` writes the scrollback's text to `<folder>/<name>.txt` (`condump` the name when
// none is given; the folder is the game's, `set_dump_folder`), a line a line.
//
// ge:summary The drop-down console: scrollback by kind, the input line, history, / commands, chat
// ge:keywords console view drop-down tilde backquote toggleconsole scrollback history input-line
// ge:keywords chat say say_team say_near proximity whisper message server event notify
// ge:keywords chat-line messagemode chat-prompt typing value-suggestions synonym-note autocomplete
// ge:keywords completion tab con_height con_chat con_speed con_lines slash-command loading full
// ge:keywords background gradient colour con_bgalpha con_font
// ge:keywords suggestion suggestions hint con_suggest condump game_chat
// ge:keywords con_history con_scroll scroll-back overstrike insert paste ctrl-l ctrl-c wheel
// ge:keywords clearnotify remotemode rcon con_scale foot loading download-bar
// ge:skill console
// ge:test tests/console_view_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "console/console.hpp"
#include "console/find_names.hpp"

namespace ge::console {

// What a scrollback line is, which is how it is coloured.
enum class LineKind : uint8_t {
  output,   // the console's own printing (a cvar's value, a list, a problem)
  command,  // a command the player submitted, echoed
  chat,     // said to everyone
  team,     // said to the team
  whisper,  // said to one player, or by one to this one
  nearby,   // said to the players near the speaker
  server,   // the server's message (a player joined, the map changes)
  event,    // the game's (a gate missed, a record, a crash)
};

std::string_view line_kind_name(LineKind k);

struct ViewLine {
  LineKind kind = LineKind::output;
  std::string text;
  double time_s = 0;  // the view's clock when it came
  uint64_t n = 0;     // its number, counted from the view's first line
  // The local time it came, as `ConsoleView::stamp_format` wrote it when stamps were on ("":
  // none): drawn before the text in `stamp_colour` on the console (not on the notify lines) and
  // written by condump, but no part of `text` (search and selection never see it).
  std::string stamp;
  // False for a line kept for the scrollback alone (`add_quiet`): never a notify line, and a host's
  // own notify feed skips it too.
  bool notify = true;
};

// A place in the scrollback: a line by its number (ViewLine::n) and a byte in its text.
struct TextSpot {
  uint64_t line = 0;
  size_t column = 0;
  bool operator<(const TextSpot& o) const {
    return line != o.line ? line < o.line : column < o.column;
  }
};

// Where a chat line goes.
enum class ChatTo : uint8_t { all, team, one, nearby };

// Sends a chat line: `to` is the nick for ChatTo::one. True when it went (a game with a network
// prints it when the server echoes it back); false prints the reason.
using ChatSender = std::function<bool(ChatTo to, std::string_view nick, std::string_view text)>;

// A colour, 0..255 a channel.
struct Rgb {
  uint8_t r = 0, g = 0, b = 0;
  bool operator==(const Rgb&) const = default;
};

// What the panel is drawn on: a vertical gradient from `top` to `bottom` (today one colour: a flat
// fill) at `alpha` (con_bgalpha), under the game's own picture when it hands one to the drawing.
struct Background {
  Rgb top{16, 20, 28}, bottom{16, 20, 28};
  double alpha = 0.85;
};

// One match for what is being typed, as the list under the input line shows it.
struct Suggestion {
  // `value`: one of the few values the cvar typed before it takes (words.hpp's value_choices).
  enum class Kind : uint8_t { cvar, command, alias, value };
  std::string name;
  Kind kind = Kind::command;
  std::string detail;   // a cvar's value, a command's help, an alias's body, a value's meaning
  int uses = 0;         // how often it was submitted from this console
  std::string choices;  // a cvar's few values, "classic, modern" ("" when it takes many)
  // How it stands to another name: "alias of r_tone" (a game's spelling of ours), "alias gl_tone"
  // (ours, and the game's spellings of it); or what a cvar's help says of the typed word, when
  // that is how it was found; "" none.
  std::string note;
};

// The keys the input line answers, besides typed text.
enum class EditKey : uint8_t {
  enter,
  backspace,
  del,
  left,
  right,
  home,
  end,
  tab,
  up,
  down,
  page_up,
  page_down,
  escape,
  clear_screen,     // the scrollback emptied (Ctrl-L)
  clear_line,       // the typed line emptied (Ctrl-C with nothing selected)
  history_back,     // the line typed before, whatever the suggestions (Ctrl-P, Shift-wheel up)
  history_forward,  // the line typed after it (Ctrl-N, Shift-wheel down)
  insert,           // typing over the line instead of into it, and back (Insert)
  top,              // the scrollback at its oldest line (Ctrl-Home)
  bottom            // the scrollback at its newest line (Ctrl-End)
};

// The file the typed lines are kept in across runs (beside the config).
inline constexpr std::string_view kHistoryFile = ".conhistory";

class ConsoleView {  // NOLINT(clang-analyzer-optin.performance.Padding): fields by subject
 public:
  // Registers the view's cvars and commands on `c` (toggleconsole, clear) and takes `c`'s printing
  // into the scrollback.
  explicit ConsoleView(Console& c);
  // The console it shows (its settings: the text markup's colour codes, markup.hpp).
  const Console& console() const { return c_; }

  // SLIDING. `frame` moves the drop toward open or closed at con_speed and advances the clock.
  // Opening or closing it lets the notify lines so far go while `con_clearnotify` is 1.
  void toggle() { set_open(!open_); }
  // A line typed into the console as a player would and Enter pressed, the console opened first:
  // the line echoed, its answer under it, the line in the history; it runs next, before the rest
  // of the buffer. A recipe's `con_type` (the console's typist, console.hpp) reaches it.
  void type_line(std::string_view line);
  void set_open(bool open);
  bool open() const { return open_; }
  void frame(double dt_s);
  // LOADING: the whole screen covered at once (a game loading, as the classic games start); let go,
  // it slides up at con_speed to where open() puts it.
  void set_full(bool full);
  bool full() const { return full_; }
  // How far down it is: 0 closed .. 1 at con_height.
  double drop() const { return drop_; }
  // The screen's share it covers now: drop() × con_height.
  double cover() const;
  double clock() const { return clock_; }

  // LINES.
  void add(LineKind kind, std::string_view text);
  // The same, but only into the scrollback: the lines never show as notify lines (a game's
  // print marked for the console alone).
  void add_quiet(LineKind kind, std::string_view text);
  const std::deque<ViewLine>& lines() const { return lines_; }
  void clear() { lines_.clear(); }
  // The `rows` lines a page shows, oldest first, ending `scroll` lines above the newest.
  std::vector<const ViewLine*> page(int rows) const;
  int scroll() const { return scroll_; }
  // Lets the notify lines so far go (a demo's jump), the scrollback keeping them.
  void clear_notify() { notify_from_ = added_; }
  // The newest lines younger than con_notify_time, at most con_notify_lines: shown while closed.
  // None when the host draws its own feed (`set_host_notify`).
  std::vector<const ViewLine*> notify() const;
  // A HOST'S OWN NOTIFY FEED (a game's HUD showing every printed line): the console's notify lines
  // are not drawn as well, and the host's feed reads con_notify, con_notify_lines and
  // con_notify_time from `notify_settings`.
  struct NotifySettings {
    bool on = true;
    int lines = 4;
    double time_s = 4;
  };
  void set_host_notify(bool own) { host_notify_ = own; }
  NotifySettings notify_settings() const { return {notify_on_, notify_lines_, notify_time_}; }

  // A LINE REWRITTEN IN PLACE (a load's "Loading base1... 3.6s" ticking): the newest line's
  // number, and its text replaced by `n`; false when line `n` has scrolled out (print it again).
  uint64_t newest() const { return lines_.empty() ? 0 : lines_.back().n; }
  bool rewrite(uint64_t n, std::string_view text);

  // SELECTING the scrollback's text (the mouse dragged over it, ui/console.hpp's `console_spot`):
  // from where it went down to where it is, either way round; the text copied is the lines' text
  // between them, a line break between lines. A line that scrolled out of the scrollback ends it.
  void select_begin(TextSpot at) { select_from_ = select_to_ = at, selecting_ = true; }
  void select_to(TextSpot at) {
    if (selecting_) select_to_ = at;
  }
  void select_clear() { selecting_ = false; }
  bool has_selection() const;
  // The selection's ends, the first first (meaningful when has_selection()).
  TextSpot selection_first() const { return select_to_ < select_from_ ? select_to_ : select_from_; }
  TextSpot selection_last() const { return select_to_ < select_from_ ? select_from_ : select_to_; }
  std::string selected_text() const;

  // TYPING: into the chat line while it is open, else into the console's input line.
  void type(std::string_view text);
  void key(EditKey k);
  // The wheel: `notches` up (positive) scroll back that many steps of three lines, down forward.
  void wheel(int notches);
  // Typing over the characters under the cursor (Insert switches it); the cursor is drawn so.
  bool overstrike() const { return overstrike_; }
  const std::string& input() const { return input_; }
  size_t cursor() const { return cursor_; }
  const std::vector<std::string>& history() const { return history_; }
  // KEPT ACROSS RUNS: the typed lines in `kHistoryFile` (one a line, oldest first) beside the
  // config. `load_history` once the player's config has run, `save_history` whenever the
  // settings are saved; neither with con_history 0. False: the file could not be written.
  void load_history();
  bool save_history() const;

  // AUTOCOMPLETE. While the first word is typed (after a `/`, or bare when con_chat is 0), every
  // command, cvar, alias and game spelling (a synonym) it starts is a suggestion, the most
  // submitted first (then the shortest, then by name), at most con_suggest of them; a cvar with a
  // few values lists them (`choices`), and a synonym and its setting name each other (`note`).
  // Once a cvar with a few values is typed and a space, its values are the suggestions instead
  // (those the typed text starts, in their own order, each with what it does). Down steps into
  // them and down them (stopping at the last), Up back up and, from the first, out to the typed
  // line, where typing goes on; Up with none selected walks the history, and a line recalled
  // from it lists nothing until it is edited. In the rows left under the names it starts come the
  // names it finds more widely (find_names.hpp): those that contain it, those with its letters in
  // order, those whose help text says it (the row shows where), each name once. Tab takes the
  // selected one, or the only match; with several it completes the word to what every match starts
  // with and keeps the list open, and when that adds nothing, or no name starts with it, it selects
  // the first row (under a game's own Tab, `list_mode`, it only takes a selected one). Enter on a
  // cvar fills it in for a value and on a command or a value runs it. Typing lets the selection go.
  // `hint` is the rest Tab would add, drawn after the cursor; `suggest_at` is where in the input
  // line that word starts.
  std::vector<Suggestion> suggestions() const;
  size_t suggest_at() const;
  int selected() const { return selected_; }
  std::string hint() const;

  // What the panel is drawn on (its colour, at con_bgalpha).
  Background background() const;
  // con_font: the charset the text is written in ("": the 2D layer's UI font).
  const std::string& font() const { return font_; }

  // A game's own rule for what a line typed without a slash is: 0 a command, 1 said to everyone, 2
  // said to the team; -1 (none): con_chat rules.
  int game_chat = -1;
  // A game's stamps on every line (Quake II's `con_timestamps`): on, each line added from then on
  // keeps the local time in `stamp_format` (strftime's words; "" none) as its `stamp`, drawn in
  // `stamp_colour` (ui/paint.hpp's colour_from_text; light grey when it does not read).
  bool stamps = false;
  std::string stamp_format = "%H:%M:%S ";
  std::string stamp_colour = "#aaa";
  // How Tab lists (`con_completion_mode`, `con_completion_threshold`; a game's own spelling is a
  // synonym): -1 ours (the
  // top suggestion taken); 0, 1 or 2 the word completed to what every match shares and, with more
  // than one, the line echoed and the matches listed: 0 one a line, 1 in columns, 2 in columns
  // under a heading for each kind (commands, settings, aliases). Past `list_threshold` matches the
  // first Tab only asks ("Press TAB again to display all N possibilities.").
  int list_mode = -1;
  int list_threshold = 50;
  // What a line typed without a slash is now, in con_chat's values (3: said to the team).
  int chat_mode() const;
  // Where `condump` writes ("": it refuses, saying so).
  void set_dump_folder(std::string folder) { dump_folder_ = std::move(folder); }
  // The scrollback written to `<folder>/<name>.txt`; false with the reason in `why`.
  bool dump(std::string_view name, std::string& why) const;
  // con_scale: the text's size against the console's own (0, the default: 1).
  double text_scale() const { return scale_ > 0 ? scale_ : 1; }
  // THE FOOT: a line the game shows under the scrollback while it joins a game (the file coming
  // and its share, what is loading); `progress` 0..1 draws a bar and its percentage after it,
  // below 0 none; "" takes it away.
  void set_foot(std::string text, double progress = -1) {
    foot_ = std::move(text);
    foot_progress_ = progress;
  }
  const std::string& foot() const { return foot_; }
  double foot_progress() const { return foot_progress_; }
  // REMOTE MODE (`remotemode`): a line typed without a slash runs as `rcon <line>`, a server's
  // console from this one; the prompt is `#`.
  bool remote() const { return remote_; }
  // What the input line begins with: "] ", or "# " in remote mode.
  std::string_view prompt() const { return remote_ ? "# " : "] "; }

  // The game's chat; none: a line is shown as said by `name`.
  void set_chat(ChatSender send) { chat_ = std::move(send); }
  // `text` said to `to` (`nick`: ChatTo::one's player) through the game's chat; a `"..."` round
  // the whole text is dropped, an empty text says nothing.
  void say(ChatTo to, std::string_view nick, std::string_view text);

  // THE CHAT LINE. Opened for `to` (a `messagemode`), empty; opening it again re-aims it.
  void open_chat(ChatTo to);
  // The chat line opened for ONE player (ChatTo::one): Enter hands `who` to the game's chat as
  // the nick (a name, or a client slot the game's sender reads), and the prompt names `shown`
  // ("Tell Visor:"; `who` itself when empty). For a chat aimed by the game: the player under the
  // crosshair, the last attacker.
  void open_chat_to(std::string_view who, std::string_view shown = {});
  void close_chat();
  bool chatting() const { return chatting_; }
  ChatTo chat_to() const { return chat_to_; }
  // The player the chat line was opened for by `open_chat_to` ("" otherwise).
  const std::string& chat_who() const { return chat_who_; }
  const std::string& chat_input() const { return chat_input_; }
  size_t chat_cursor() const { return chat_cursor_; }
  // The words before the typed text, as a player reads them ("Say:", "Team:", "Nearby:",
  // "Tell <player>:").
  std::string_view chat_prompt() const;
  // The console or the chat line has the keyboard.
  bool typing() const { return open_ || chatting_; }

 private:
  void add_line(LineKind kind, std::string_view text, bool notify);
  void submit();
  // Whether `line`'s first word names a command, alias or setting (con_chat 2).
  bool names_something(std::string_view line) const;
  bool accept();  // the selected or top suggestion into the input line; false: none
  void tab();     // our Tab: the one match or the row chosen taken, else the shared part
  std::vector<Suggestion> matches() const;  // what the typed text starts, uncapped
  // Every name `word` finds, in the list's order (find_names, the most submitted first in a step).
  const std::vector<FoundName>& found(const std::string& word) const;
  mutable std::vector<FoundName> found_;  // found's last answer, for these:
  mutable std::string found_word_;
  mutable std::array<size_t, 5> found_names_{};
  std::string shared() const;  // the part every match starts with
  void tab_list();             // list_mode's Tab (above)
  std::string tab_asked_;      // the line the last Tab asked about (list_threshold)
  std::string head() const;    // the first word being typed, or "" when no suggestion applies
  // The cvar whose value is being typed ("<name> <part>", a cvar with a few values), its choices,
  // the part typed and where it starts; false when the line is not one.
  bool value_typed(const Cvar*& cvar, std::vector<std::string>& choices, std::string& part,
                   size_t& at) const;
  void chat_key(EditKey k);
  Console& c_;
  std::deque<ViewLine> lines_;
  TextSpot select_from_, select_to_;  // select_begin's and select_to's
  bool selecting_ = false;
  std::vector<std::string> history_;
  void remember(const std::string& line);  // a typed line kept (con_history)
  std::string input_;
  size_t cursor_ = 0;
  bool overstrike_ = false;  // Insert: typed characters replace the ones under the cursor
  int history_at_ = -1;      // -1: the line being typed; else an index into history_
  std::string typed_;        // the line being typed while the history is walked
  int scroll_ = 0;
  bool open_ = false;
  int selected_ = -1;  // the suggestion Up and Down moved to; -1: none
  int32_t suggest_ = 8;
  std::map<std::string, int> uses_;  // submissions by command name
  double drop_ = 0, clock_ = 0;
  bool full_ = false;
  double over_ = 0;  // the share of the screen held past the drop: 1 while full, then sliding up
  double height_ = 0.5, speed_ = 3;
  int32_t keep_ = 1024, notify_lines_ = 4;
  bool notify_on_ = true, clear_notify_ = true;  // con_notify, con_clearnotify
  bool host_notify_ = false;                     // set_host_notify
  uint64_t added_ = 0;                           // the lines added so far
  uint64_t notify_from_ = 0;                     // the first line the notify area may show
  double notify_time_ = 4;
  int chat_default_ = 0;   // con_chat
  int history_max_ = 128;  // con_history: the typed lines kept, the oldest dropped first
  int scroll_back_ = 0;    // con_scroll: 1 a new line, 2 a key typed, brings the newest lines back
  bool remote_ = false;    // remotemode
  double scale_ = 0;       // con_scale
  std::string foot_;
  double foot_progress_ = -1;
  std::string dump_folder_;
  std::string font_ = "mono";
  double bg_alpha_ = 0.85;
  ChatSender chat_;
  bool chatting_ = false;
  ChatTo chat_to_ = ChatTo::all;
  std::string chat_who_, chat_tell_;  // open_chat_to's player and its prompt
  std::string chat_input_;
  size_t chat_cursor_ = 0;
};

}  // namespace ge::console
