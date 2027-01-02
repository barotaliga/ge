// The deck's commands, its recording and its play-back, frame by frame (controls_deck.hpp).
//
// ge:summary Records and plays back a player's controls behind poll_input, with its commands
// ge:keywords controls_record controls_play controls_stop controls-deck snapshot-rebuilt report
// ge:skill input
// ge:test tests/platform_controls_test.cpp
#include "platform/controls_deck.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <map>
#include <sstream>

#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif

#include "core/safe_path.hpp"
#include "input/names.hpp"
#include "platform/controls_deck_words.hpp"
#include "platform/reveal.hpp"

namespace ge::platform {
namespace {

namespace fs = std::filesystem;

using deck::kEnding;
using deck::kLongest;
using deck::path_of;
using deck::path_words;
using deck::words;

constexpr std::string_view kState = ".controls-save";      // the game as it stood, beside it
constexpr uint64_t kLoadLimitNs = 120ull * 1'000'000'000;  // a map that never comes up
constexpr uint16_t kEnterKey = 40, kPadEnterKey = 88, kEscapeKey = 41;

std::string stamp() {
  const std::time_t now = std::time(nullptr);
  std::tm t{};
#ifdef _WIN32
  localtime_s(&t, &now);
#else
  localtime_r(&now, &t);
#endif
  return words("%04d%02d%02d-%02d%02d%02d", t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, t.tm_hour,
               t.tm_min, t.tm_sec);
}

std::string text_of(const fs::path& file) {
  std::ifstream in(file, std::ios::binary);
  std::ostringstream text;
  text << in.rdbuf();
  return text.str();
}

// Whether what the program prints is read in a terminal, not kept in a file or by another program.
bool from_terminal() {
#ifdef _WIN32
  return _isatty(_fileno(stdout)) != 0;
#else
  return isatty(STDOUT_FILENO) != 0;
#endif
}

std::string file_words(std::string_view name) {
  std::string out;
  for (const char c : name)
    out += (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' ||
                   c == '_'
               ? c
               : '_';
  return out;
}

// A setting a recording neither keeps nor changes: the window, the sound device, the network, the
// folders and the player's name are this machine's; a password or a path is nobody else's to see.
bool of_the_machine(const console::Cvar& v) {
  static constexpr std::array<std::string_view, 7> kKinds = {"vid_", "s_",   "fs_", "cfg_",
                                                             "net_", "con_", "sys_"};
  if (v.flags & (console::kReadOnly | console::kProgramWide)) return true;
  if (v.name == "name" || input::secret_setting(v.name)) return true;
  if (v.value.starts_with('/') || v.value.starts_with('~') || v.value.find(":\\") < 3) return true;
  return std::ranges::any_of(kKinds, [&](std::string_view k) { return v.name.starts_with(k); });
}

void json_text(std::ostream& out, std::string_view s) {
  out << '"';
  for (const char c : s) {
    if (c == '"' || c == '\\')
      out << '\\' << c;
    else if (static_cast<unsigned char>(c) < 32)
      out << ' ';
    else
      out << c;
  }
  out << '"';
}

// The snapshot as the backend would have made it from the events the game is given.
void snapshot_of(const input::InputState& s, InputSnapshot& in) {
  for (size_t k = 0; k < in.held.size(); k++) {
    in.held[k] = s.keys_held[k];
    in.pressed[k] = s.keys_pressed[k];
  }
  in.pointer_x = s.mouse.x;
  in.pointer_y = s.mouse.y;
  const auto held = static_cast<uint32_t>(s.mouse.buttons.held);
  const auto bit = [&](input::MouseButton b, uint32_t to) {
    return (held >> static_cast<unsigned>(b)) & 1u ? to : 0u;
  };
  in.pointer_buttons = bit(input::MouseButton::left, 1) | bit(input::MouseButton::middle, 2) |
                       bit(input::MouseButton::right, 4);
}

}  // namespace

ControlsDeck::ControlsDeck(console::Console& console, ControlsHost host)
    : console_(console), host_(std::move(host)) {
  using console::Args;
  using console::Console;
  console_.add_command("controls_record",
                       "[name]: records your keys, mouse and controllers from here, with the map "
                       "and your place on it. While you watch someone: the player you watch. "
                       "Again: stops.",
                       [this](Console&, const Args& a) { ask_record(a[1]); });
  // A key's own words come after the name: which key, and when.
  console_.add_command("+controls_record",
                       "[name]: records while the key is held, as controls_record does, and saves "
                       "when it is let go. Bind it to a key; every hold is a file of its own.",
                       [this](Console&, const Args& a) {
                         if (recording() || playing() || want_record_) return;
                         ask_record(a.size() == 3 ? std::string_view() : std::string_view(a[1]));
                         held_record_ = want_record_;
                       });
  console_.add_command("-controls_record", "Ends what +controls_record began.",
                       [this](Console&, const Args&) {
                         if (!std::exchange(held_record_, false)) return;
                         if (want_record_)
                           want_record_ = false;  // let go before the picture that begins it
                         else
                           want_stop_ = recording();
                       });
  console_.add_command("controls_stop",
                       "Stops recording your controls, or gives them back to you while a "
                       "recording plays.",
                       [this](Console&, const Args&) { want_stop_ = true; });
  console_.add_command(
      "controls_play",
      "<file or last> [clock] [fast] [nolook] [nosettings] [quit] [log] [report=<file>] "
      "[record=<name>]: plays recorded controls or a movement script. The map loads and your "
      "player does what it says; log tells it line by line; record= records the run, as a film "
      "needs it of a script; ESCAPE stops it.",
      [this](Console&, const Args& a) { ask_play(a, false); });
  console_.add_command(
      "controls_play_here",
      "<file or last> [clock] [fast] [log]: plays recorded controls or a movement script from "
      "where "
      "you stand, on the map you are on. Bind it to a key to repeat a move; ESCAPE stops it.",
      [this](Console&, const Args& a) { ask_play(a, true); });
  console_.add_command("controls_at",
                       "<seconds> <command>: runs a command that far into a recording being "
                       "played, or into the next one.",
                       [this](Console& c, const Args& a) {
                         char* end = nullptr;
                         const double t = std::strtod(a[1].c_str(), &end);
                         if (a.size() < 3 || end == a[1].c_str() || t < 0) {
                           c.print("controls_at <seconds> <command>");
                           return;
                         }
                         at_.emplace_back(t, a.size() == 3 ? a[2] : a.rest(1));
                       });
  console_.add_command("controls_folder", "Shows the folder your recorded controls are in.",
                       [this](Console& c, const Args&) {
                         std::error_code ec;
                         fs::create_directories(folder(), ec);
                         c.print(path_words(folder()));
                         std::string why;
                         if (!reveal(path_words(folder()), true, &why)) c.print(why);
                       });
  for (const char* name : {"controls_record", "+controls_record", "controls_stop", "controls_play",
                           "controls_play_here", "controls_at", "controls_folder"})
    console_.set_command_related(
        name,
        "controls_record +controls_record controls_stop controls_play controls_play_here "
        "controls_at controls_folder");
}

fs::path ControlsDeck::folder() const {
  const fs::path f = (host_.folder ? host_.folder() : fs::path(".")) / "controls";
  std::error_code ec;
  const fs::path whole = fs::absolute(f, ec);
  return ec ? f : whole.lexically_normal();
}

// ---------------------------------------------------------------------------- recording

void ControlsDeck::ask_record(std::string_view name) {
  if (playing()) return;  // the recording's own key for it, played back
  if (recording()) {
    want_stop_ = true;
    return;
  }
  name_ = name;
  want_record_ = true;
}

fs::path ControlsDeck::new_file(const input::ControlsStart& start) const {
  std::string stem = file_words(name_);
  std::string who = file_words(start.fact("player"));
  if (!who.empty()) who += "-";
  if (stem.empty()) {
    const std::string map = file_words(start.fact("map"));
    stem = (map.empty() ? "menu" : map) + "-" + who + stamp();
  }
  std::error_code ec;
  fs::create_directories(folder(), ec);
  fs::path file = folder() / path_of(stem + std::string(kEnding));
  for (int n = 2; fs::exists(file, ec); n++)
    file = folder() / path_of(stem + "-" + std::to_string(n) + std::string(kEnding));
  return file;
}

void ControlsDeck::begin_record(uint64_t clock, const InputSnapshot& in) {
  want_record_ = false;
  if (host_.to_game) host_.to_game();
  input::ControlsStart start;
  if (host_.describe) host_.describe(start);
  std::vector<uint8_t> state;
  if (host_.state) state = host_.state();
  start.set_fact("window", words("%dx%d", in.width_px, in.height_px));
  if (host_.place) start.place = host_.place();
  for (const console::Cvar* v : std::as_const(console_).cvars().sorted())
    if (!of_the_machine(*v) && v->value != v->own_default())
      start.settings.emplace_back(v->name, v->value);
  for (int m = 0; m < console::kBindModes; m++) {
    const auto mode = static_cast<console::BindMode>(m);
    for (const auto& [key, command] : console_.binds().table(mode))
      start.binds.push_back({std::string(console::mode_name(mode)), key, command});
  }
  for (const auto& [name, alias] : console_.aliases()) start.aliases.emplace_back(name, alias.body);

  path_ = new_file(start);
  if (!state.empty()) {
    std::ofstream save(fs::path(path_).replace_extension(kState), std::ios::binary);
    save.write(reinterpret_cast<const char*>(state.data()),
               static_cast<std::streamsize>(state.size()));
  }
  file_.open(path_, std::ios::binary);
  if (!file_.is_open()) {
    console_.print("Your controls can't be recorded: " + path_words(path_) +
                   " could not be written.");
    return;
  }
  // The ENTER that ran the command from the console is no part of what follows.
  input::InputState held = live_;
  held.keys_held[kEnterKey] = held.keys_held[kPadEnterKey] = false;
  recorder_.begin(start, held, clock);
  if (!playing()) console_.print("Recording your controls. Type controls_stop when you are done.");
}

void ControlsDeck::record_frame(const InputSnapshot& in, const input::Queue& q) {
  if (!file_.is_open()) return;
  std::optional<input::ControlsPlace> place;
  if (host_.place) place = host_.place();
  const input::WindowMoment window{in.focus_lost, in.focus_gained, in.resized ? in.width_px : 0,
                                   in.resized ? in.height_px : 0};
  recorder_.frame(clock_, q, window, place ? &*place : nullptr);
  file_ << recorder_.take();
  file_.flush();  // kept though the game stops here
}

void ControlsDeck::end_record() {
  if (watch_) {
    end_watch("");
    return;
  }
  if (!recording()) return;
  const auto place = host_.place ? host_.place() : std::nullopt;
  recorder_.end(place ? &*place : nullptr);
  file_ << recorder_.take();
  file_.close();
  bool whole = !file_.fail();
  // Written as it went, so nothing was lost to a crash; now once more without the noise.
  input::ControlsFile f;
  std::string text = text_of(path_), error;
  if (whole && input::read_controls(text, f, error)) {
    input::tidy_controls(f, console::usage_key);
    text = input::write_controls(f);
    std::ofstream out(path_, std::ios::binary);
    out << text;
    out.close();
    whole = !out.fail();
  }
  last_ = path_;
  console_.print(words("Your controls were recorded: %.1f seconds, in", recorder_.seconds()));
  console_.print(path_words(path_));
  if (!whole) console_.print("The disk may be full: the end of the recording is missing.");
  if (recorder_.typed())
    console_.print("It holds everything you typed meanwhile, chat and console too.");
  print_whole(text);
}

// One block to copy out of the terminal the game was started from: it plays as it is.
void ControlsDeck::print_whole(const std::string& text) const {
  if (host_.terminal ? host_.terminal() : from_terminal()) {
    std::fflush(stdout);
    std::fwrite(text.data(), 1, text.size(), stdout);
    std::fflush(stdout);
  }
}

// ---------------------------------------------------------------------------- playing

void ControlsDeck::ask_play(const console::Args& a, bool here) {
  if (playing()) return;
  if (a.size() < 2) {
    console_.print(a[0] + " <file or last>: which recording? controls_folder shows them.");
    return;
  }
  if (recording()) {
    console_.print("Your controls are being recorded. Type controls_stop first.");
    return;
  }
  pace_ = input::ControlsPace::frames;
  settings_ = look_ = true;
  quit_ = false;
  here_ = here;
  report_.clear();
  record_as_.clear();
  log_.reset();
  follow_.reset();
  std::optional<bool> follow;  // asked for either way
  const bool operators = console::operators_words(a.source, a.where);
  for (size_t i = 2; i < a.size(); i++) {
    const std::string& w = a[i];
    if (w == "clock")
      pace_ = input::ControlsPace::clock;
    else if (w == "fast")
      pace_ = input::ControlsPace::fast;
    else if (w == "follow" || w == "exact")
      follow = w == "follow";
    else if (w == "nolook")
      look_ = false;
    else if (w == "nosettings")
      settings_ = false;
    else if (w == "quit")
      quit_ = true;
    else if (w == "log")
      log_.emplace();
    else if (w.starts_with("log=") && std::atof(w.c_str() + 4) >= 0)
      log_.emplace(std::atof(w.c_str() + 4));
    else if (w.starts_with("report=") && operators)
      report_ = path_of(w.substr(7));
    else if (w.starts_with("record=") && w.size() > 7)
      record_as_ = w.substr(7);
    else {
      console_.print(a[0] + " does not know \"" + w +
                     "\". It takes follow, exact, clock, fast, nolook, nosettings, quit, log, "
                     "report=<file> and record=<name>.");
      return;
    }
  }

  fs::path file;
  std::error_code ec;
  if (a[1] == "last") {
    file = last_;
    fs::file_time_type newest{};
    if (file.empty())
      for (const auto& e : fs::directory_iterator(folder(), ec))
        if (e.path().extension() == kEnding && (file.empty() || e.last_write_time(ec) > newest)) {
          file = e.path();
          newest = e.last_write_time(ec);
        }
  } else if (operators || core::stays_inside(a[1])) {
    const fs::path named = path_of(a[1]);
    std::vector<fs::path> places = {folder() / named,
                                    folder() / path_of(a[1] + std::string(kEnding))};
    if (operators) places.push_back(named);
    for (const fs::path& p : places)
      if (file.empty() && fs::is_regular_file(p, ec)) file = p;
  }
  // What stops it before it began ends the program all the same when asked to: nobody is there.
  const auto fail = [&](const std::string& why) {
    console_.print(why);
    if (quit_) console_.append("quit");
  };
  if (file.empty()) {
    fail(a[1] == "last" ? "There are no recorded controls in " + path_words(folder()) + "."
                        : "There are no recorded controls called " + a[1] + ".");
    return;
  }
  std::string error;
  const std::string text = text_of(file);
  tape_ = {};
  script_.reset();
  if (input::is_moves(text) ? !input::read_moves(text, script_.emplace(), error)
                            : !input::read_controls(text, tape_, error)) {
    fail(path_words(file.filename()) + ": " + error);
    return;
  }
  if (script_) {
    tape_.start = script_->start;
    if (!host_.sense) {
      fail("This game can't play movement scripts.");
      return;
    }
  } else if (tape_.frames.empty()) {
    fail(path_words(file.filename()) + " holds no controls: it was stopped at once.");
    return;
  }
  const std::string no = host_.refuses_play && host_.load && host_.ready
                             ? host_.refuses_play()
                             : "This game can't play recorded controls.";
  if (!no.empty()) {
    fail(no);
    return;
  }
  if (here_ && !(host_.place && host_.place())) {
    fail("You are not on a map.");
    return;
  }
  if (!script_ && host_.sense && follow.value_or(tape_.start.fact("play") == "follow")) {
    if (const std::string why = here_ ? no_way_from_here() : ""; !why.empty()) {
      fail(why);
      return;
    }
    follow_.emplace();
  }
  const std::string save = text_of(fs::path(file).replace_extension(kState));
  state_.assign(save.begin(), save.end());
  path_ = file;
  phase_ = Phase::asked;
}

// A way is only that on its own map and from its start; "" when he stands there.
std::string ControlsDeck::no_way_from_here() const {
  input::ControlsStart now;
  if (host_.describe) host_.describe(now);
  const std::string_view map = tape_.start.fact("map");
  if (!map.empty() && !now.fact("map").empty() && map != now.fact("map"))
    return "This way is on " + std::string(map) + ".";
  const auto& start = tape_.start.place;
  const auto is = host_.place();
  if (!start || !is) return "";
  const double off = input::apart(*start, *is);
  if (off <= input::kFollowStart) return "";
  return words("This way starts at %.0f %.0f %.0f, %.0f units from here.", start->at[0],
               start->at[1], start->at[2], off);
}

bool ControlsDeck::borrows(const console::Cvar& v) const {
  if (of_the_machine(v)) return false;
  if (here_ && (v.flags & (console::kServer | console::kServerInfo | console::kCheat)))
    return false;
  return (look_ && !here_) || !v.name.starts_with("r_");
}

void ControlsDeck::borrow_settings() {
  loan_.take(console_);
  set_borrowed();
}

void ControlsDeck::set_borrowed() {
  if (!settings_) return;
  // Every setting as the recording had it: the value it names, or the default when it names none.
  std::map<std::string, std::string> to;
  for (const console::Cvar* v : std::as_const(console_).cvars().sorted())
    if (borrows(*v) && (v->flags & (console::kArchive | console::kServer)))
      to[v->name] = v->own_default();
  for (const auto& [name, value] : tape_.start.settings) {
    const console::Cvar* v = std::as_const(console_).cvars().find(name);
    if (v != nullptr && borrows(*v)) to[v->name] = value;
  }
  for (const auto& [name, value] : to) loan_.set(console_, name, value);
  // Over the player's own: a recording names the keys it presses, and one a person added to it by
  // hand does what it does for them.
  for (const auto& b : tape_.start.binds) {
    console::BindMode mode = console::BindMode::game;
    if (!console::parse_mode(b.mode, mode)) continue;
    if (b.command.empty())
      console_.binds().remove(mode, b.key);
    else
      console_.binds().set(mode, b.key, b.command);
  }
  for (const auto& [name, body] : tape_.start.aliases) console_.set_alias(name, body, true);
  loan_.lent(console_);
}

// The keys down now that no bind gives a meaning, for the line that says he is stuck.
std::string ControlsDeck::bound_to_nothing() const {
  std::string out;
  std::istringstream keys(holding_);
  for (std::string key; keys >> key;) {
    const auto usage = input::key_from_name(key);
    const std::string_view bound = usage ? console::usage_key(*usage) : std::string_view{};
    if (!bound.empty() && console_.binds().get(console::BindMode::game, bound).empty())
      out += (out.empty() ? "" : ", ") + key;
  }
  return out;
}

void ControlsDeck::begin_play(uint64_t clock, const InputSnapshot& in) {
  if (host_.to_game) host_.to_game();
  // A script with no place starts where the map puts him.
  if (host_.put && !here_ && (!script_ || tape_.start.place)) host_.put(tape_.start);
  // What the game holds is what it was given, not what the devices hold.
  const uint64_t wall = now_ns();
  if (script_)
    runner_.begin(*script_, pace_, given_, clock, wall);
  else
    player_.begin(tape_, pace_, given_, clock, wall);
  if (follow_) follow_->begin(tape_, pace_);
  holding_.clear();
  held_names_.clear();
  played_ = 0;
  slowest_ = {};
  left_ns_ = 0;
  phase_ = Phase::playing;
  if (!record_as_.empty()) {
    name_ = record_as_;
    begin_record(clock, in);
  }
  std::ranges::stable_sort(at_, {}, &std::pair<double, std::string>::first);
}

void ControlsDeck::run_due() {
  while (!at_.empty() && at_.front().first <= played_seconds()) {
    console_.append(at_.front().second);
    at_.erase(at_.begin());
  }
}

// A recording's presses, by the file's line.
void ControlsDeck::log_tape(const input::ControlsFrame& f) {
  if (!log_) return;
  std::string words;
  for (const input::Event& e : f.q.events) {
    const bool key = e.type == input::EventType::key && e.aux == 0;
    if (!key && e.type != input::EventType::mouse_button) continue;
    const std::string name =
        key ? std::string(input::key_name(e.code))
            : "mouse_" +
                  std::string(input::mouse_button_name(static_cast<input::MouseButton>(e.code)));
    words += (words.empty() ? "" : "; ") + std::string(e.v[0] != 0 ? "press " : "release ") + name;
    std::erase(held_names_, name);
    if (e.v[0] != 0) held_names_.push_back(name);
  }
  if (words.empty()) return;
  holding_.clear();
  for (const std::string& n : held_names_) holding_ += (holding_.empty() ? "" : " ") + n;
  log_->say(player_.seconds(), "line " + std::to_string(f.line) + ": " + words);
}

std::optional<input::ControlsSense> ControlsDeck::sense() const {
  return host_.sense ? host_.sense() : std::nullopt;
}

void ControlsDeck::log_frame(const std::optional<input::ControlsSense>& sense) {
  if (!log_) return;
  if (sense && log_->frame(played_seconds(), *sense, holding_))
    if (const std::string keys = bound_to_nothing(); !keys.empty())
      log_->say(played_seconds(), "bound to nothing: " + keys);
  for (const std::string& line : log_->take()) console_.print(line);
}

void ControlsDeck::play_script(uint64_t now, input::Queue& q) {
  wait_until_ns(runner_.due_ns());
  const std::optional<input::ControlsSense> sense = this->sense();
  if (!sense) return;  // between two maps: the picture passes without a step
  clock_ = std::max(clock_, runner_.frame(std::max(now, now_ns()), q, *sense));
  if (log_) {
    for (const std::string& line : runner_.began()) log_->say(runner_.seconds(), line);
    holding_ = runner_.holding();
  }
  log_frame(sense);
  for (const std::string& c : runner_.commands()) console_.append(c);
}

void ControlsDeck::play_frame(uint64_t now, InputSnapshot& in, input::Queue& q) {
  // This frame's own work, without the wait for the next one's time.
  const double here =
      left_ns_ != 0 && now > left_ns_ ? static_cast<double>(now - left_ns_) * 1e-9 : 0;
  if (here > slowest_.here) {
    slowest_.here = here;
    slowest_.at = player_.seconds();
    const auto& f = tape_.frames;
    slowest_.recorded = played_ > 0 && played_ < f.size()
                            ? static_cast<double>(f[played_].t_ns - f[played_ - 1].t_ns) * 1e-9
                            : 0;
  }
  if (script_) {
    play_script(now, q);
    run_due();
    left_ns_ = now_ns();
    return;
  }
  wait_until_ns(player_.due_ns());
  std::optional<input::ControlsPlace> place;
  if (host_.place && !here_) place = host_.place();
  input::WindowMoment window;
  const uint64_t wall = std::max(now, now_ns());
  const auto stands = follow_ ? sense() : std::nullopt;
  clock_ = std::max(clock_, stands && follow_
                                ? follow_->frame(player_, wall, q, window, *stands)
                                : player_.frame(wall, q, window, place ? &*place : nullptr));
  for (; played_ < tape_.frames.size() &&
         static_cast<double>(tape_.frames[played_].t_ns) * 1e-9 <= player_.seconds();
       played_++)
    log_tape(tape_.frames[played_]);
  log_frame(log_ ? sense() : std::nullopt);
  in.focus_lost = window.focus_lost;
  in.focus_gained = window.focus_gained;
  run_due();
  left_ns_ = now_ns();
}

void ControlsDeck::report_script(std::string_view how) {
  const std::string& why = runner_.failed();
  if (!why.empty()) console_.print("The movement script failed at " + why);
  if (!here_ || log_)
    console_.print(words("Movement script %.*s after %.2f seconds.", static_cast<int>(how.size()),
                         how.data(), runner_.seconds()));
  if (report_.empty()) return;
  std::ofstream out(report_, std::ios::binary);
  out << "{\"file\": ";
  json_text(out, path_words(path_.filename()));
  out << ", \"map\": ";
  json_text(out, tape_.start.fact("map"));
  out << ", \"how\": ";
  json_text(out, how);
  out << ", \"why\": ";
  json_text(out, why);
  out << words(", \"line\": %d", runner_.failed_line());
  out << words(", \"seconds\": %.3f", runner_.seconds());
  if (const auto s = sense())
    out << words(
        ", \"at\": [%.6g, %.6g, %.6g], \"look\": [%.6g, %.6g], \"health\": %.6g, \"ground\": %s, "
        "\"dead\": %s",
        s->place.at[0], s->place.at[1], s->place.at[2], s->place.angles[0], s->place.angles[1],
        s->health, s->on_ground ? "true" : "false", s->dead ? "true" : "false");
  out << "}\n";
  if (!out) console_.print("The report could not be written to " + path_words(report_) + ".");
}

void ControlsDeck::report(std::string_view how) {
  if (script_) {
    report_script(how);
    return;
  }
  if (follow_ && follow_->lost())
    if (const auto s = sense())
      console_.print(
          words("Your player lost the way at %.1f seconds, %.0f units off it at "
                "%.0f %.0f %.0f. Something may have been in the way.",
                player_.seconds(), follow_->off(), s->place.at[0], s->place.at[1], s->place.at[2]));
  if (here_ && report_.empty()) return;  // a move on a key says nothing
  const input::ControlsDrift& d = player_.drift();
  const input::ControlsSummary s = input::summarize(tape_);
  console_.print(words("Recorded controls %.*s after %.1f of %.1f seconds.",
                       static_cast<int>(how.size()), how.data(), player_.seconds(), s.seconds));
  if (d.places > 0 && follow_)
    console_.print(
        words("Your player kept within %.0f units of the way, and was %.0f from it at "
              "the end.",
              d.worst, d.last));
  else if (d.places > 0)
    console_.print(
        d.left_at < 0
            ? words("Your player kept to the recorded path (%.2f units off at most).", d.worst)
            : words("Your player left the recorded path at %.1f seconds: %.0f units off "
                    "at most, %.0f at the end.",
                    d.left_at, d.worst, d.last));
  console_.print(words("Longest picture here: %.0f ms, at %.1f seconds (%.0f ms when recorded).",
                       slowest_.here * 1e3, slowest_.at, slowest_.recorded * 1e3));
  console_.print(
      words("Longest when recorded: %.0f ms, at %.1f seconds.", s.longest * 1e3, s.longest_at));
  if (report_.empty()) return;
  std::ofstream out(report_, std::ios::binary);
  out << "{\"file\": ";
  json_text(out, path_words(path_.filename()));
  out << ", \"map\": ";
  json_text(out, tape_.start.fact("map"));
  out << ", \"how\": ";
  json_text(out, how);
  out << words(", \"seconds\": %.3f, \"recorded_seconds\": %.3f, \"frames\": %d", player_.seconds(),
               s.seconds, s.frames)
      << words(
             ", \"places\": %d, \"worst\": %.6g, \"worst_at\": %.3f, \"last\": %.6g, "
             "\"left_at\": %.3f",
             d.places, d.worst, d.worst_at, d.last, d.left_at)
      << words(", \"followed\": %s, \"lost\": %s", follow_ ? "true" : "false",
               follow_ && follow_->lost() ? "true" : "false")
      << words(", \"slowest_ms\": %.2f, \"slowest_at\": %.3f, \"slowest_recorded_ms\": %.2f",
               slowest_.here * 1e3, slowest_.at, slowest_.recorded * 1e3)
      << words(", \"recorded_slowest_ms\": %.2f, \"recorded_slowest_at\": %.3f}\n", s.longest * 1e3,
               s.longest_at);
  if (!out) console_.print("The report could not be written to " + path_words(report_) + ".");
}

void ControlsDeck::end_play(std::string_view how, input::Queue* q) {
  if (phase_ == Phase::off) return;
  const bool began = phase_ == Phase::playing;
  phase_ = Phase::off;
  if (began && q != nullptr) {
    if (script_)
      runner_.end(now_ns(), *q);
    else
      player_.end(now_ns(), *q);
  }
  end_record();
  loan_.give_back(console_);
  at_.clear();
  if (began) report(how);
  if (quit_) console_.append("quit");
}

// ---------------------------------------------------------------------------- the frame

uint64_t ControlsDeck::frame(uint64_t now, InputSnapshot& in, input::Queue& q) {
  input::update(live_, q);
#ifdef __APPLE__
  if (held_.see(q))
    console_.print(
        "Your clicks reach the game late. Another program may be holding them, such as one that "
        "snaps windows into place. Quit it and see. More under Troubleshooting in the README.");
#endif
  const auto ran_on = [&] {
    clock_ = std::max(clock_, static_cast<uint64_t>(static_cast<int64_t>(now) + ahead_));
  };

  if (phase_ == Phase::off) {
    const uint64_t before = clock_ != 0 ? clock_ : now;
    ran_on();
    if (watch_) watch_frame();
    if (file_.is_open() && (want_stop_ || recorder_.seconds() > kLongest)) end_record();
    want_stop_ = false;
    if (want_record_) {
      const auto seen = host_.watched ? host_.watched() : std::vector<input::Watched>{};
      if (seen.empty())
        begin_record(before, in);
      else
        begin_watch(seen.back());
    }
    record_frame(in, q);
    input::update(given_, q);
    return clock_;
  }

  // The player's own hands: only ESCAPE is theirs while the recording has the controls.
  const bool escape = live_.keys_pressed[kEscapeKey];
  std::string stop = want_stop_ || escape ? "stopped" : "";
  want_stop_ = false;
  if (stop.empty()) {
    if (const std::string no = host_.refuses_play(); !no.empty()) {
      console_.print(no);
      stop = "stopped";
    }
  }
  q.clear();
  q.read_ns = now;
  in.focus_lost = in.focus_gained = false;

  if (stop.empty() && phase_ == Phase::asked) {
    borrow_settings();
    std::string why;
    asked_ns_ = now;
    ran_on();
    phase_ = Phase::loading;
    if (here_) {
      begin_play(clock_, in);
    } else if (!host_.load(tape_.start, state_, why)) {
      console_.print(why.empty() ? "The recording's map could not be loaded." : why);
      stop = "stopped";
    }
  } else if (stop.empty() && phase_ == Phase::loading) {
    ran_on();
    if (host_.ready()) {
      // A game that opened its data folder meanwhile has read the player's config over ours.
      loan_.renew(console_);
      set_borrowed();
      const std::string size = words("%dx%d", in.width_px, in.height_px);
      if (!script_ && tape_.start.fact("window") != size)
        console_.print("Recorded in a window of " + std::string(tape_.start.fact("window")) +
                       ", played in one of " + size + ": clicks in menus may miss.");
      begin_play(clock_, in);
    } else if (now - asked_ns_ > kLoadLimitNs) {
      console_.print("The recording's map did not come up.");
      stop = "stopped";
    }
  } else if (stop.empty()) {
    play_frame(now, in, q);
    if (script_ ? runner_.done() : player_.done())
      stop = script_ && !runner_.failed().empty() ? "failed" : "played";
    else if (follow_ && follow_->lost())
      stop = "given up";
    if (stop.empty()) record_frame(in, q);
  }
  if (!stop.empty()) {
    end_play(stop, &q);
    ahead_ = static_cast<int64_t>(clock_) - static_cast<int64_t>(now_ns());
  }
  input::update(given_, q);
  snapshot_of(given_, in);
  return clock_;
}

void ControlsDeck::close() {
  end_record();
  quit_ = false;
  end_play("stopped", nullptr);
}

}  // namespace ge::platform
