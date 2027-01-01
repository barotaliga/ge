// The recordings page's two foot lines: what the row picked is, and the keys that act now.
//
// ge:summary The recordings page's foot: what the picked recording is, and the keys that act now
// ge:keywords recordings-page demos-page foot-line key-line go-on watched series won lost
// ge:skill ui replay
// ge:test tests/replay_recordings_page_test.cpp
#include <algorithm>

#include "replay/recordings_page_state.hpp"

namespace ge::replay {

namespace {
constexpr std::string_view kGap = "   ";
// They act in a narrow window too, untold.
constexpr std::string_view kLeftOut[] = {"M MINE",  "O ORDER",      "C COLUMNS",   "V VIDEO",
                                         "X SHARE", "V STOP VIDEO", "E SHOW VIDEO"};

void add(std::string& line, std::string_view part) {
  if (part.empty()) return;
  if (!line.empty()) line += kGap;
  line += part;
}
}  // namespace

std::string RecordingsPage::foot() const {
  const State& st = *st_;
  const RecordingFacts* f = st.picked();
  if (const int lit = st.lit(); lit >= 0)
    return "Click to view " + plain(f->players[static_cast<size_t>(lit)].name) + "'s perspective";
  if (const int lit = lit_moment(); lit >= 0)
    if (const ShownPictures* all = pictures();
        all && static_cast<size_t>(lit) < all->moments.size()) {
      const ShownPicture& m = all->moments[static_cast<size_t>(lit)];
      return "Click to watch " + clock_text(m.time_ms) +
             (m.text.empty() ? "" : ": " + plain(m.text));
    }
  const RecordingFilm film = f != nullptr ? st.film_of(*f) : RecordingFilm{};
  if (film.state == RecordingFilm::State::waiting || film.state == RecordingFilm::State::making)
    return film.words;
  if (st.setup.films.line)
    if (std::string line = st.setup.films.line(); !line.empty()) return line;
  if (st.view == RecordingsView::columns) return {};
  if (st.view == RecordingsView::folders) return st.net_foot(nullptr);
  if (std::string net = st.net_foot(f); !net.empty()) return net;
  if (f == nullptr) return {};
  if (f->read == ReadState::refused) return f->why;
  const State::Found& at = st.found[st.at];
  const RecordingRows& rows = st.rows_of(at);
  std::string out = when_text(*f);
  if (st.view != RecordingsView::board) add(out, f->map_title);
  add(out, f->mode);
  add(out, length_text(*f));
  if (st.mine() != nullptr) switch (st.mine()->result(*rows.list[at.row])) {
      case MatchResult::won:
        add(out, "you won");
        break;
      case MatchResult::lost:
        add(out, "you lost");
        break;
      case MatchResult::drew:
        add(out, "you drew");
        break;
      default:
        break;
    }
  const auto group = [&](const std::vector<int32_t>& of) {
    return at.row < of.size() && of[at.row] >= 0
               ? rows.groups.all[static_cast<size_t>(of[at.row])].rows.size()
               : size_t{0};
  };
  if (const size_t n = group(rows.groups.series_of); n > 0)
    add(out, "series of " + std::to_string(n));
  if (const size_t n = st.views(at); n > 1)
    add(out, std::to_string(n) + " views");
  else if (const size_t times = group(rows.groups.copies_of); times > 0)
    add(out, "recorded " + std::to_string(times) + " times");
  if (const auto m = st.mark(at)) {
    if (m->finished)
      add(out, "watched");
    else if (st.goes_on_at(*f) > 0)
      add(out, "stopped at " + clock_text(m->watched_ms));
    for (const std::string& t : m->tags) add(out, "#" + t);
    add(out, m->note);
  }
  if (film.state == RecordingFilm::State::made) add(out, film.words);
  add(out, plain(f->server));
  if (const int site = st.site_of(*f); site >= 0)
    add(out, "at " + st.setup.net->sites()[static_cast<size_t>(site)].shown);
  return out;
}

std::vector<std::string> RecordingsPage::keys(bool few) const {
  const State& st = *st_;
  std::vector<std::string> all;
  const RecordingFacts* f = st.picked();
  const bool film = st.setup.films.make != nullptr;
  std::string_view back = "ESC BACK";
  if (st.view == RecordingsView::board) {
    all = {"ENTER PLAY"};
    if (st.scrolls) all.emplace_back("UP/DOWN SCROLL");
    back = "SPACE BACK";
  } else if (st.view == RecordingsView::folders) {
    const bool site = st.folder_at > st.folders.size() ||
                      (st.folder_at < st.folders.size() && st.folders[st.folder_at].site);
    if (typing()) {
      all = {"ENTER ADD"};
      if (!st.setup.net->known().empty()) all.emplace_back("UP/DOWN KNOWN SITES");
      back = "ESC CANCEL";
    } else {
      all = {site ? "ENTER ADDRESS" : "ENTER CHOOSE", "DELETE REMOVE"};
    }
  } else if (st.view == RecordingsView::columns) {
    all = {"LEFT/RIGHT MOVE", "ENTER HIDE"};
    back = "C DONE";
  } else if (tagging()) {
    all = {"ENTER KEEP"};
    back = "ESC CANCEL";
  } else if (typing()) {
    all = {"ENTER LIST"};
    if (!st.words.empty()) back = "ESC CLEAR";
  } else if (st.side != RecordingsSide::scores) {
    switch (st.side) {
      case RecordingsSide::moments:
        all = {"ENTER WATCH", "LEFT/RIGHT WHOSE"};
        break;
      case RecordingsSide::players:
        all = {"ENTER WATCH"};
        break;
      case RecordingsSide::record:
        all = {"ENTER LIST", st.side_opponents ? "LEFT/RIGHT MAPS" : "LEFT/RIGHT OPPONENTS"};
        break;
      case RecordingsSide::share:
        all = {"ENTER MAKE"};
        break;
      default:
        all = {"ENTER PLAY"};
        break;
    }
    if (st.side_rows.empty()) all.clear();
  } else {
    const bool goes_on = f != nullptr && st.goes_on_at(*f) > 0;
    if (f != nullptr)
      all.emplace_back(goes_on ? "ENTER GO ON" : st.on_the_net(*f) ? "ENTER FETCH" : "ENTER PLAY");
    if (goes_on) all.emplace_back("B FROM START");
    if (f != nullptr) all.emplace_back("SPACE SCORES");
    all.emplace_back("F SEARCH");
    all.emplace_back("TAB FOLDERS");
    if (f != nullptr) {
      if (st.has_side(RecordingsSide::moments)) all.insert(all.end(), {"H MOMENTS", "P PLAYERS"});
      if (st.marks() != nullptr) all.insert(all.end(), {"L FAVOURITE", "T TAGS"});
      all.emplace_back("G TOGETHER");
    }
    if (st.has_side(RecordingsSide::record)) all.emplace_back("M MINE");
    all.insert(all.end(), {"O ORDER", "C COLUMNS"});
    if (f != nullptr) {
      const RecordingFilm::State s = st.film_of(*f).state;
      if (film)
        all.emplace_back(s == RecordingFilm::State::waiting || s == RecordingFilm::State::making
                             ? "V STOP VIDEO"
                             : "V VIDEO");
      all.emplace_back("X SHARE");
    }
    if (f != nullptr && st.setup.reveal && !st.film_of(*f).file.empty())
      all.emplace_back("E SHOW VIDEO");
  }
  if (few)
    std::erase_if(all, [](const std::string& k) {
      return std::any_of(std::begin(kLeftOut), std::end(kLeftOut),
                         [&](std::string_view left) { return k == left; });
    });
  all.emplace_back(back);
  return all;
}

}  // namespace ge::replay
