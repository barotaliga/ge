// The loaded game's recordings for DEMOS (demo_library.hpp).
//
// ge:summary The library's reader, the page's story, and the packs' recordings read
// ge:keywords demo-library recording_reader show_game packed demos side-work thread
// ge:skill replay shooter
// ge:test tests/shooters_edge_demo_library_test.cpp
#include "shooters_edge/client/demos/demo_library.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <utility>

#include "shooter/match_timeline.hpp"
#include "shooters_edge/classic/glyph_caption.hpp"
#include "shooters_edge/client/demos/demo_beside.hpp"
#include "shooters_edge/client/demos/demo_facts.hpp"
#include "shooters_edge/client/demos/demo_pack.hpp"
#include "shooters_edge/client/demos/demo_sites.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/menu/game_menu.hpp"

namespace shooters_edge::client {

namespace gr = ge::replay;

namespace {

// Another number when what is read off a recording changes: every one is then read again.
constexpr const char* kReader = "metadata 3";
constexpr std::chrono::seconds kReadWait{10};  // for the window's next frame
constexpr double kEndS = 10;                   // watched to this near its end: to its end

}  // namespace

gr::RecordingReader recording_reader(const GameAdapter& game) {
  return [game = std::make_shared<const GameAdapter>(game)](
             const std::string& path, gr::RecordingFacts& out, std::string& why) {
    const ListedDemo told = list_demo_file(path, game.get(), out, why);
    if (told == ListedDemo::other_game) out.read = gr::ReadState::elsewhere;
    return told == ListedDemo::read;
  };
}

std::string tell_library(const GameAdapter& game, const std::string& own_folder,
                         const std::string& index, gr::LibrarySettings& settings,
                         gr::NetRecordings& net, gr::NetRecordingsSetup sites) {
  const std::string id(game.game->id);
  std::error_code ec;
  const std::filesystem::path whole =
      std::filesystem::absolute(own_folder.empty() ? "." : own_folder, ec);
  std::string own = ec ? own_folder : whole.lexically_normal().string();
  // Its own endings alone. Those two games share (`.ged`) are told apart by what the file holds.
  const std::vector<std::string> kinds(game.game->demo_extensions.begin(),
                                       game.game->demo_extensions.end());
  gr::RecordingLibrary& library = *settings.library;
  settings.own = {own};
  library.set_plain_name([](std::string_view name) { return ge::classic::plain_text(name); });
  library.set_extensions(kinds);
  library.set_beside(&beside_number);
  library.set_reader(recording_reader(game), std::string(kReader) + " " + id);
  library.set_index(index, id);
  gr::apply_folders(settings);
  sites.folder = (std::filesystem::path(own) / "net-demos").string();
  sites.cache = (std::filesystem::path(index) / "sites").string();
  sites.reading = site_reading(id, kinds);
  sites.library = &library;
  net.set(std::move(sites));
  return own;
}

void add_demo_settings(ge::console::Console& con, gr::LibrarySettings& settings,
                       gr::NetRecordings& net, std::string& my_names) {
  con.cvars().bind({.name = "demo_my_names",
                    .fallback = "",
                    .flags = ge::console::kArchive,
                    .help = "Names you have played under besides your name, for DEMOS' my matches.",
                    .kind = ge::console::CvarKind::text,
                    .values = "TEXT: names, a semicolon between them: anna; anna|away"},
                   &my_names);
  gr::add_library_settings(con, settings);
  net.add_settings(con.cvars());
}

std::vector<std::string> player_names(const std::string& name, const std::string& more) {
  std::vector<std::string> names;
  std::istringstream words(name + ";" + more);
  for (std::string n; std::getline(words, n, ';');) {
    const size_t from = n.find_first_not_of(' '), to = n.find_last_not_of(' ');
    if (from != std::string::npos) names.push_back(n.substr(from, to - from + 1));
  }
  return names;
}

// The recordings in the packs, theirs to read: `facts[i]` of `bytes[i]`.
struct DemoLibrary::Packed {
  std::vector<gr::RecordingFacts> facts, unread;  // `unread`: what is told until they are read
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
  add_demo_settings(con, settings_, net_, my_names_);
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
    s.packed = packed_->thread.joinable() ? packed_->unread : packed_->facts;
  }
  s.story = [this](const gr::RecordingFacts& f) { return story(f); };
  s.write_packed = [this](const std::string& path, const std::string& target, std::string& why) {
    return write_packed(path, target, why);
  };
  return s;
}

const gr::RecordingStory* DemoLibrary::story(const gr::RecordingFacts& facts) {
  page_story(stories_.of(facts.path, packed(facts.path)), told_);
  return &told_;
}

bool DemoLibrary::packed(const std::string& path) const {
  return packed_ != nullptr && std::ranges::find(packed_->names, path) != packed_->names.end();
}

void page_story(const ge::shooter::MatchStory& s, gr::RecordingStory& out) {
  using From = ge::shooter::MatchStory::State;
  using To = gr::RecordingStory::State;
  const auto ms = [](double at_s) { return static_cast<int64_t>(at_s * 1000); };
  out = {};
  out.state = s.state == From::ready    ? To::ready
              : s.state == From::failed ? To::failed
                                        : To::reading;
  for (const ge::shooter::StoryMoment& m : s.moments)
    out.moments.push_back(
        {ms(m.at_s), ms(m.from_s), m.who, m.what, static_cast<float>(m.worth), m.slot});
  for (const ge::shooter::StoryPlayer& p : s.players)
    out.players.push_back({p.slot, p.name, p.team, p.score});
  out.one_view = s.players.empty();
  if (!ge::shooter::has_timeline(s)) return;
  out.graph = [&s](ge::ui::DrawList& list, const ge::ui::Rect& box, int64_t picked_ms) {
    const double lit = picked_ms < 0 ? -1 : static_cast<double>(picked_ms) / 1000;
    ge::shooter::draw_timeline(list, box, s, lit, std::max(1.0f, std::floor(box.h / 60)));
  };
  out.graph_time = [&s, ms](const ge::ui::Rect& box, ge::ui::Vec2 at) {
    return box.w > 0 ? ms((at.x - box.x) / box.w * s.length_s) : int64_t{-1};
  };
  for (size_t i = 0; i < s.sides.size(); i++) {
    const ge::shooter::StorySide& side = s.sides[i];
    out.sides.push_back({side.name, side.scores.empty() ? gr::kNoFigure : side.scores.back().score,
                         ge::shooter::side_color(s, i)});
  }
}

bool DemoLibrary::write_packed(const std::string& path, const std::string& target,
                               std::string& why) {
  const auto want = std::make_shared<Wanted>();
  want->path = path;
  std::future<std::vector<uint8_t>> coming = want->bytes.get_future();
  {
    const std::lock_guard use(wanted_use_);
    wanted_.push_back(want);
  }
  std::vector<uint8_t> bytes;
  if (coming.wait_for(kReadWait) == std::future_status::ready) bytes = coming.get();
  if (bytes.empty()) {
    why = "The copy could not be made: the demo is no longer in the game's files.";
    return false;
  }
  std::ofstream out(target, std::ios::binary);
  out.write(reinterpret_cast<const char*>(bytes.data()),
            static_cast<std::streamsize>(bytes.size()));
  out.close();
  if (!out) why = "The copy could not be made: there is no room for it on this disk.";
  return static_cast<bool>(out);
}

void DemoLibrary::read_names() {
  const ge::console::Cvar* name = con_ != nullptr ? con_->cvars().find("name") : nullptr;
  const std::string named = name != nullptr ? name->value : std::string();
  const std::string now = named + ";" + my_names_;
  if (now == named_) return;
  named_ = now;
  mine_.set_names(player_names(named, my_names_), library_.plain_name());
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
  const std::vector<std::string> kinds(game.game->demo_extensions.begin(),
                                       game.game->demo_extensions.end());
  gr::NetRecordingsSetup sites;
  sites.proxy = [this] {
    const ge::console::Cvar* v = con_ != nullptr ? con_->cvars().find("cl_http_proxy") : nullptr;
    return v != nullptr ? v->value : std::string();
  };
  sites.say = [this](const std::string& line) {
    if (con_ != nullptr) con_->print("demos: " + line);
  };
  const std::string own = tell_library(game, folder, index_, settings_, net_, std::move(sites));

  packed_ = std::make_shared<Packed>();
  for (const ge::vfs::FolderEntry& e : packed_demos(files, kinds)) {
    packed_->names.push_back(e.path);
    gr::RecordingFacts f;
    f.path = e.path;
    f.name = e.name;
    f.bytes = e.bytes;
    packed_->facts.push_back(std::move(f));
  }
  packed_->unread = packed_->facts;
  // The page of another game's recordings is not gone back to.
  if (std::string now = id + "|" + own; now != shown_) {
    shown_ = std::move(now);
    if (menu_ != nullptr) menu_->set_demos([this] { return visit(); });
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
    std::vector<uint8_t> others(p.facts.size(), 0);
    ge::core::run_pieces(p.facts.size(), {.beside_a_game = true}, p.job.leg(), [&](size_t i) {
      if (p.job.given_up()) return;
      gr::RecordingFacts& f = p.facts[i];
      const ListedDemo told =
          list_demo_bytes(std::exchange(p.bytes[i], {}), f.name, game, f, f.why);
      f.read = told == ListedDemo::read ? gr::ReadState::ok : gr::ReadState::refused;
      others[i] = told == ListedDemo::other_game ? 1 : 0;
    });
    size_t kept = 0;  // another game's is no row of this one's
    for (size_t i = 0; i < p.facts.size(); i++)
      if (others[i] == 0) std::swap(p.facts[kept++], p.facts[i]);
    p.facts.resize(kept);
    p.done.store(true, std::memory_order_release);
  });
}

void DemoLibrary::frame(bool playing) {
  if (playing != playing_) {
    library_.pause(playing_ = playing);
    if (playing) stories_.stop();  // what is known stays known
  }
  read_names();
  std::vector<std::shared_ptr<Wanted>> wanted;
  {
    const std::lock_guard use(wanted_use_);
    wanted.swap(wanted_);
  }
  for (const std::shared_ptr<Wanted>& w : wanted) {
    std::vector<uint8_t> bytes;
    std::string why;
    const ge::vfs::FileRef* f = files_ != nullptr ? ge::vfs::find(*files_, w->path) : nullptr;
    if (f != nullptr && !ge::vfs::read(*files_, *f, &bytes, &why)) bytes.clear();
    w->bytes.set_value(std::move(bytes));
  }
  if (packed_ != nullptr && packed_->thread.joinable() &&
      packed_->done.load(std::memory_order_acquire))
    show_packed();
}

void DemoLibrary::show_packed() {
  packed_->thread.join();
  if (menu_ != nullptr) menu_->demos().set_packed(packed_->facts);
}

void DemoLibrary::finish_packed() {
  if (packed_ == nullptr) return;
  if (!packed_->begun) read_packed();
  if (packed_->thread.joinable()) show_packed();
}

}  // namespace shooters_edge::client
