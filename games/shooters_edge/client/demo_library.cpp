// The loaded game's recordings for DEMOS (demo_library.hpp).
//
// ge:summary A demo's board as the library's facts, the reader, and the packs' recordings read
// ge:keywords demo-library recording_of recording_reader show_game packed demos side-work thread
// ge:skill replay shooter
// ge:test tests/shooters_edge_demo_library_test.cpp
#include "shooters_edge/client/demo_library.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <sstream>
#include <utility>

#include "shooter/match_timeline.hpp"
#include "shooters_edge/classic/glyph_caption.hpp"
#include "shooters_edge/client/demo_board.hpp"
#include "shooters_edge/client/demo_pack.hpp"
#include "shooters_edge/client/demo_sites.hpp"
#include "shooters_edge/client/game_adapter.hpp"
#include "shooters_edge/menu/game_menu.hpp"

namespace shooters_edge::client {

namespace gr = ge::replay;

namespace {

// Another number when what is read off a recording changes: every one is then read again.
constexpr const char* kReader = "board 1";
constexpr double kEndS = 10;  // watched to this near its end: to its end

}  // namespace

void recording_of(DemoBoard board, gr::RecordingFacts& out) {
  out.format = board.game;
  out.game = board.game;
  out.map = std::move(board.map);
  out.map_title = std::move(board.title);
  out.mode = std::move(board.mode);
  out.server = std::move(board.server);
  out.recorder = std::move(board.recorder);
  out.start_s = board.start_s;
  out.duration_ms = static_cast<int64_t>(board.length_s * 1000);
  out.teamplay = board.board.teamplay && !board.teams.empty();
  for (size_t i = 0; i < board.board.rows.size(); i++) {
    menu::ScoreRow& r = board.board.rows[i];
    const menu::RowColours c = board.board.colour(i);
    gr::RecordedPlayer p;
    p.name = std::move(r.name);
    p.team = std::move(r.team);
    p.score = r.score;
    p.ping = r.ping_ms;
    p.minutes = r.minutes;
    p.spectator = r.spectator;
    p.top = static_cast<uint8_t>(c.top);
    p.bottom = static_cast<uint8_t>(c.bottom);
    out.players.push_back(std::move(p));
  }
  for (DemoTeamScore& t : board.teams) out.teams.push_back({std::move(t.name), t.score});
}

gr::RecordingReader recording_reader(const GameAdapter& game) {
  return [game = std::make_shared<const GameAdapter>(game)](
             const std::string& path, gr::RecordingFacts& out, std::string& why) {
    DemoBoard board;
    if (!read_demo_board_file(path, board, why, game.get())) return false;
    recording_of(std::move(board), out);
    return true;
  };
}

// The recordings in the packs, theirs to read: `facts[i]` of `bytes[i]`.
struct DemoLibrary::Packed {
  std::vector<gr::RecordingFacts> facts;
  std::vector<std::string> names;  // each one's path, never written while they are read
  std::vector<std::vector<uint8_t>> bytes;
  ge::core::SideJob job;
  std::atomic<bool> done{false};
  std::thread thread;
  bool begun = false;
};

void DemoLibrary::attach(ge::console::Console& con, menu::GameMenu& menu,
                         const std::string& prefs) {
  menu_ = &menu;
  if (!prefs.empty()) index_ = (std::filesystem::path(prefs) / "recordings").string();
  library_.set_plain_name([](std::string_view name) { return ge::classic::plain_text(name); });
  if (!prefs.empty()) marks_.set_file(std::filesystem::path(prefs) / "recordings.marks");
  settings_.library = &library_;
  settings_.marks = &marks_;
  settings_.mine = &mine_;
  con_ = &con;
  con.cvars().bind({.name = "demo_my_names",
                    .fallback = "",
                    .flags = ge::console::kArchive,
                    .help = "Names you have played under besides your name, for DEMOS' my matches.",
                    .kind = ge::console::CvarKind::text,
                    .values = "TEXT: names, a semicolon between them: anna; anna|away"},
                   &my_names_);
  gr::add_library_settings(con, settings_);
  net_.add_settings(con.cvars());
  read_names();
  menu.set_demos([this] { return visit(); });
}

gr::RecordingsSetup DemoLibrary::visit() {
  gr::RecordingsSetup s = hands_;
  s.library = &library_;
  s.settings = &settings_;
  s.net = &net_;
  s.cvars = con_ != nullptr ? &con_->cvars() : nullptr;
  if (packed_ != nullptr) {
    if (!packed_->begun) read_packed();
    if (!packed_->thread.joinable()) s.packed = packed_->facts;
  }
  s.story = [this](const gr::RecordingFacts& f) { return story(f); };
  return s;
}

const gr::RecordingStory* DemoLibrary::story(const gr::RecordingFacts& facts) {
  page_story(stories_.of(facts.path, packed(facts.path)),
             menu_ != nullptr ? &menu_->demos() : nullptr, told_);
  return &told_;
}

bool DemoLibrary::packed(const std::string& path) const {
  return packed_ != nullptr && std::ranges::find(packed_->names, path) != packed_->names.end();
}

void page_story(const ge::shooter::MatchStory& s, const gr::RecordingsPage* page,
                gr::RecordingStory& out) {
  using From = ge::shooter::MatchStory::State;
  using To = gr::RecordingStory::State;
  const auto ms = [](double at_s) { return static_cast<int64_t>(at_s * 1000); };
  out = {};
  out.state = s.state == From::ready    ? To::ready
              : s.state == From::failed ? To::failed
                                        : To::reading;
  for (const ge::shooter::StoryMoment& m : s.moments)
    out.moments.push_back({ms(m.at_s), ms(m.from_s), m.who, m.what, static_cast<float>(m.worth)});
  for (const ge::shooter::StoryPlayer& p : s.players)
    out.players.push_back({p.slot, p.name, p.team, p.score});
  out.one_view = s.players.empty();
  if (!ge::shooter::has_timeline(s)) return;
  out.graph = [&s, page, ms](ge::ui::DrawList& list, const ge::ui::Rect& box) {
    double lit = -1;
    if (page != nullptr && page->side() == gr::RecordingsSide::moments &&
        page->side_selected() < page->side_rows().size()) {
      const gr::RecordingsPage::SideRow& on = page->side_rows()[page->side_selected()];
      for (const ge::shooter::StoryMoment& m : s.moments)
        if (gr::clock_text(ms(m.at_s)) == on.lead && m.what == on.words) lit = m.at_s;
    }
    ge::shooter::draw_timeline(list, box, s, lit, std::max(1.0f, std::floor(box.h / 60)));
  };
  out.graph_time = [&s, ms](const ge::ui::Rect& box, ge::ui::Vec2 at) {
    return box.w > 0 ? ms((at.x - box.x) / box.w * s.length_s) : int64_t{-1};
  };
}

void DemoLibrary::read_names() {
  const ge::console::Cvar* name = con_ != nullptr ? con_->cvars().find("name") : nullptr;
  const std::string now = (name != nullptr ? name->value : std::string()) + ";" + my_names_;
  if (now == named_) return;
  named_ = now;
  std::vector<std::string> names;
  std::istringstream words(now);
  for (std::string n; std::getline(words, n, ';');) {
    const size_t from = n.find_first_not_of(' '), to = n.find_last_not_of(' ');
    if (from != std::string::npos) names.push_back(n.substr(from, to - from + 1));
  }
  mine_.set_names(names, library_.plain_name());
}

void DemoLibrary::watched(const std::string& path, double at_s, double length_s, bool end) {
  gr::RecordingFacts asked;
  asked.path = path;
  asked.name = std::filesystem::path(path).filename().string();
  const gr::RecordingFacts* of = &asked;
  const auto rows = library_.rows();
  if (rows != nullptr)
    for (const gr::RecordingRef& r : rows->list)
      if (r->facts.path == path) of = &r->facts;
  if (packed_ != nullptr && !packed_->thread.joinable())
    for (const gr::RecordingFacts& f : packed_->facts)
      if (f.path == path) of = &f;
  marks_.change(*of, [&](gr::RecordingMark& m) {
    const bool ended = end || (length_s > 0 && at_s >= length_s - kEndS);
    m.watched_ms = ended ? 0 : static_cast<int64_t>(at_s * 1000);  // from the start next time
    m.seen_s = std::chrono::duration_cast<std::chrono::seconds>(
                   std::chrono::system_clock::now().time_since_epoch())
                   .count();
    m.finished = m.finished || ended;  // seen once, it stays seen
  });
}

void DemoLibrary::drop_packed() {
  if (packed_ == nullptr) return;
  packed_->job.give_up();
  if (packed_->thread.joinable()) packed_->thread.join();
  packed_.reset();
}

void DemoLibrary::show_game(const GameAdapter& game, const ge::vfs::SearchPath& files,
                            const std::string& folder) {
  drop_packed();
  game_ = std::make_shared<const GameAdapter>(game);
  files_ = &files;
  stories_.show_game(game, files);
  const std::string id(game.game->id);
  std::error_code ec;
  const std::filesystem::path whole = std::filesystem::absolute(folder.empty() ? "." : folder, ec);
  const std::string own = ec ? folder : whole.lexically_normal().string();
  const std::vector<std::string> kinds = listed_extensions(game.game->demo_extensions);
  settings_.own = {own};
  library_.set_extensions(kinds);
  library_.set_reader(recording_reader(game), std::string(kReader) + " " + id);
  library_.set_index(index_, id);
  gr::apply_folders(settings_);
  net_.set({.folder = (std::filesystem::path(own) / "net-demos").string(),
            .reading = site_reading(id, kinds),
            .library = &library_,
            .proxy =
                [this] {
                  const ge::console::Cvar* v =
                      con_ != nullptr ? con_->cvars().find("cl_http_proxy") : nullptr;
                  return v != nullptr ? v->value : std::string();
                },
            .say =
                [this](const std::string& line) {
                  if (con_ != nullptr) con_->print("demos: " + line);
                }});

  packed_ = std::make_shared<Packed>();
  for (const ge::vfs::FolderEntry& e : packed_demos(files, kinds)) {
    packed_->names.push_back(e.path);
    gr::RecordingFacts f;
    f.path = e.path;
    f.name = e.name;
    f.bytes = e.bytes;
    packed_->facts.push_back(std::move(f));
  }
}

void DemoLibrary::read_packed() {
  Packed& p = *packed_;
  p.begun = true;
  if (p.facts.empty()) return;
  p.bytes.resize(p.facts.size());
  for (size_t i = 0; i < p.facts.size(); i++) {
    std::string error;
    const ge::vfs::FileRef* f = ge::vfs::find(*files_, p.facts[i].path);
    if (f != nullptr && !ge::vfs::read(*files_, *f, &p.bytes[i], &error)) p.bytes[i].clear();
  }
  p.thread = std::thread([&p, game = game_.get()] {
    ge::core::run_pieces(p.facts.size(), {.beside_a_game = true}, p.job.leg(), [&](size_t i) {
      if (p.job.given_up()) return;
      DemoBoard board;
      gr::RecordingFacts& f = p.facts[i];
      if (read_demo_board_bytes(std::exchange(p.bytes[i], {}), f.name, board, f.why, game)) {
        recording_of(std::move(board), f);
        f.read = gr::ReadState::ok;
      } else {
        f.read = gr::ReadState::refused;
      }
    });
    p.done.store(true, std::memory_order_release);
  });
}

void DemoLibrary::frame(bool playing) {
  if (playing != playing_) {
    library_.pause(playing_ = playing);
    if (playing) stories_.stop();  // what is known stays known
  }
  read_names();
  if (packed_ != nullptr && packed_->thread.joinable() &&
      packed_->done.load(std::memory_order_acquire))
    show_packed();
}

void DemoLibrary::show_packed() { packed_->thread.join(); }

void DemoLibrary::finish_packed() {
  if (packed_ == nullptr) return;
  if (!packed_->begun) read_packed();
  if (packed_->thread.joinable()) show_packed();
}

}  // namespace shooters_edge::client
