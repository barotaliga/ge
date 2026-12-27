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
constexpr std::string_view kLeftOut[] = {"M MY MATCHES", "O ORDER", "C COLUMNS",
                                         "V VIDEO",      "X SHARE", "E SHOW THE VIDEO"};

void add(std::string& line, std::string_view part) {
  if (part.empty()) return;
  if (!line.empty()) line += kGap;
  line += part;
}
}  // namespace

std::string RecordingsPage::foot() const {
  const State& st = *st_;
  if (st.setup.films.line)
    if (std::string film = st.setup.films.line(); !film.empty()) return film;
  if (st.view == RecordingsView::columns) return {};
  if (st.view == RecordingsView::folders) return st.net_foot(nullptr);
  const RecordingFacts* f = st.picked();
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
  if (const size_t n = group(rows.groups.copies_of); n > 0)
    add(out, "recorded " + std::to_string(n) + " times");
  if (const RecordingMark* m = st.mark(*f)) {
    if (m->finished)
      add(out, "watched");
    else if (st.goes_on_at(*f) > 0)
      add(out, "stopped at " + clock_text(m->watched_ms));
    for (const std::string& t : m->tags) add(out, "#" + t);
    add(out, m->note);
  }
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
    all = {"ENTER PLAY", "UP/DOWN SCROLL"};
  } else if (st.view == RecordingsView::folders) {
    const bool site = st.folder_at > st.folders.size() ||
                      (st.folder_at < st.folders.size() && st.folders[st.folder_at].site);
    if (typing()) {
      all = {"ENTER ADD IT"};
      back = "ESC LEAVE IT";
    } else {
      all = {site ? "ENTER TYPE AN ADDRESS" : "ENTER CHOOSE A FOLDER",
             "DELETE TAKES IT OFF THE LIST"};
    }
  } else if (st.view == RecordingsView::columns) {
    all = {"LEFT/RIGHT MOVE", "ENTER SHOW OR HIDE"};
    back = "ESC DONE";
  } else if (tagging()) {
    all = {"ENTER KEEP", "#WORD IS A TAG, THE REST A NOTE"};
    back = "ESC LEAVE IT";
  } else if (typing()) {
    all = {"ENTER TO THE LIST", "A MAP, PLAYER, TEAM, SCORE OR DATE"};
    if (!st.words.empty()) back = "ESC CLEARS";
  } else if (st.side != RecordingsSide::scores) {
    switch (st.side) {
      case RecordingsSide::moments:
        all = {"ENTER WATCH FROM THERE", "LEFT/RIGHT WHOSE"};
        break;
      case RecordingsSide::players:
        all = {"ENTER WATCH THROUGH THEM"};
        break;
      case RecordingsSide::record:
        all = {"ENTER LIST THEM", "LEFT/RIGHT MAPS OR OPPONENTS"};
        break;
      case RecordingsSide::share:
        all = {"ENTER MAKE IT"};
        break;
      default:
        all = {"ENTER PLAY"};
        break;
    }
    if (st.side_rows.empty()) all.clear();
  } else {
    const bool goes_on = f != nullptr && st.goes_on_at(*f) > 0;
    if (f != nullptr)
      all.emplace_back(goes_on             ? "ENTER GO ON"
                       : st.on_the_net(*f) ? "ENTER FETCH AND PLAY"
                                           : "ENTER PLAY");
    if (goes_on) all.emplace_back("B FROM THE START");
    if (f != nullptr) all.emplace_back("SPACE SCORES");
    all.emplace_back("F FIND");
    all.emplace_back("TAB FOLDERS");
    if (f != nullptr) {
      if (st.has_side(RecordingsSide::moments)) all.insert(all.end(), {"H MOMENTS", "P PLAYERS"});
      if (st.marks() != nullptr) all.insert(all.end(), {"L FAVOURITE", "T TAGS"});
      all.emplace_back("G TOGETHER");
    }
    if (st.has_side(RecordingsSide::record)) all.emplace_back("M MY MATCHES");
    all.insert(all.end(), {"O ORDER", "C COLUMNS"});
    if (f != nullptr) {
      if (film) all.emplace_back("V VIDEO");
      all.emplace_back("X SHARE");
    }
    if (st.setup.reveal && st.setup.films.file && !st.setup.films.file().empty())
      all.emplace_back("E SHOW THE VIDEO");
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
