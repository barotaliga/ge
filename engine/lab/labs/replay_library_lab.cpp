// LAB `recordings`: the recordings library (engine/replay/library.hpp) with as many recordings as
// a player who never deletes one. Made-up matches (players, teams, maps, dates over twenty years)
// are put in an index, read back, made into a list and searched; how many each search finds is in
// the digest, how long each step takes is MEASURED. Run it on the release preset: among ten
// thousand a word is to cost about 1 ms, and reading their index less than 100 ms.
//
// Then the page a player sees them on (engine/replay/recordings_page.hpp) in pictures: the list,
// a search, a match's scores and the folders, on a desktop, and the list on a phone held upright;
// and a match whose file carries small pictures (engine/replay/pictures.hpp);
// and the same with two sites on the net, one of them a file server the lab runs on this machine.
//
// ge:summary Lab: ten thousand recordings indexed, read back and searched, each step timed
// ge:keywords lab bench recordings demo library search index ten-thousand timing demos-page
// ge:skill replay labs perf ui
// ge:test tests/replay_library_search_test.cpp
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "core/num_text.hpp"
#include "core/prng.hpp"
#include "lab/lab.hpp"
#include "net/file_server.hpp"
#include "replay/library_index.hpp"
#include "replay/library_search.hpp"
#include "replay/pictures.hpp"
#include "replay/recordings_page.hpp"
#include "ui/raster.hpp"

namespace {

using namespace ge::replay;
using ge::lab::Det;
using Clock = std::chrono::steady_clock;

double ms_since(Clock::time_point t0) {
  return std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
}

template <class Fn>
double best_ms(int times, const Fn& fn) {
  double best = 1e9;
  for (int i = 0; i < times; i++) {
    const auto t0 = Clock::now();
    fn();
    best = std::min(best, ms_since(t0));
  }
  return best;
}

std::string a_name(ge::core::Rng& rng) {
  constexpr const char* kParts[] = {"ra", "mi", "to", "Ka", "el", "vor", "Ny", "å", "x", "zed"};
  std::string out;
  for (int i = 0, n = 2 + static_cast<int>(ge::core::next(rng) * 3); i < n; i++)
    out += kParts[static_cast<size_t>(ge::core::next(rng) * 10)];
  return out;
}

KeptRecording a_match(ge::core::Rng& rng, size_t i, const std::vector<std::string>& people) {
  const auto pick = [&](size_t n) { return static_cast<size_t>(ge::core::next(rng) * double(n)); };
  KeptRecording k;
  k.stamp = static_cast<int64_t>(i) * 977;
  RecordingFacts& f = k.facts;
  f.map = "map" + std::to_string(pick(60));
  f.map_title = "The Halls of " + people[pick(60)];
  f.server = "server" + std::to_string(pick(40)) + ".example";
  f.start_s = 1072915200 + static_cast<int64_t>(ge::core::next(rng) * 20 * 365 * 86400.0);
  f.written_s = f.start_s + 1200;
  f.duration_ms = 600000 + static_cast<int64_t>(pick(600000));
  f.bytes = 1000000 + pick(20000000);
  f.format = "sample";
  f.game = "sample";
  f.read = ReadState::ok;
  f.teamplay = pick(2) == 1;
  const size_t players = f.teamplay ? 8 : 2;
  f.mode = f.teamplay ? "4on4" : "duel";
  if (f.teamplay)
    f.teams = {{"red", static_cast<int32_t>(pick(250))}, {"blue", static_cast<int32_t>(pick(250))}};
  for (size_t p = 0; p < players; p++) {
    RecordedPlayer who;
    who.name = people[pick(people.size())];
    who.team = f.teamplay ? (p % 2 == 0 ? "red" : "blue") : "";
    who.score = static_cast<int32_t>(pick(80)) - 3;
    f.players.push_back(std::move(who));
  }
  f.name = f.mode + "_" + f.players[0].name + "_vs_" + f.players[1].name + "_" + f.map + ".rec";
  f.path = "/recordings/" + std::to_string(i) + "/" + f.name;
  return k;
}

struct Screen {
  int w, h;
};
constexpr Screen kDesk{1280, 720}, kPhone{390, 844};

void picture(ge::lab::Lab& lab, RecordingsPage& page, Screen screen, const std::string& id,
             const std::string& title, const std::string& look) {
  ge::ui::DrawList out;
  out.begin(screen.w, screen.h);
  page.draw(out, ge::ui::MenuStyle{});
  if (const std::vector<std::string>& found = page.problems(); !found.empty())
    lab.fail(id + ": " + found[0],
             "make it fit in engine/replay/recordings_page_look.cpp; skill: ui");
  ge::ui::Image img = ge::ui::make_image(screen.w, screen.h, ge::ui::hex(0x26415c));
  ge::ui::render(out, img);
  // Measured: the dates are the player's own clock's.
  lab.shot({id, title, "The engine's DEMOS page over made-up matches.", look, {}},
           {img.width, img.height, std::move(img.rgba)}, Det::measured);
}

void pictures(ge::lab::Lab& lab, std::vector<RecordingFacts> matches) {
  ge::console::Console con;
  RecordingLibrary library;
  LibrarySettings settings{.library = &library, .own = {"/games/sample/demos"}, .folders = ""};
  add_library_settings(con, settings);
  add_recording_folder(con.cvars(), "/home/player/Downloads/old matches");
  matches[1].read = ReadState::refused;
  matches[1].why = "This demo is cut short.";
  RecordingStory story;
  story.state = RecordingStory::State::ready;
  for (int i = 0; i < 9; i++) {
    const std::string& who = matches[0].players[static_cast<size_t>(i) % 2].name;
    story.moments.push_back({i * 61'000 + 40'000, i * 61'000 + 34'000, who,
                             std::to_string(i % 4 + 2) + " in a row", static_cast<float>(i % 4)});
  }
  story.graph = [](ge::ui::DrawList& out, const ge::ui::Rect& box, int64_t picked_ms) {
    for (int i = 0; i < 40; i++) {
      const float high = box.h * (0.2f + 0.02f * static_cast<float>((i * 7) % 40));
      out.rect({box.x + box.w * static_cast<float>(i) / 40, box.bottom() - high, box.w / 48, high},
               ge::ui::hex(0x7fb2e5));
    }
    if (picked_ms >= 0)
      out.rect({box.x + box.w * static_cast<float>(picked_ms) / 600'000, box.y, 2, box.h},
               ge::ui::hex(0xffffff));
  };
  for (const RecordedPlayer& p : matches[0].players)
    if (story.sides.size() < 2)
      story.sides.push_back(
          {p.name, p.score, ge::ui::hex(story.sides.empty() ? 0x7fb2e5 : 0xe59b7f)});
  RecordingsPage page;
  page.add_settings(con.cvars());
  RecordingsSetup setup{.library = &library, .settings = &settings, .cvars = &con.cvars()};
  setup.packed = std::move(matches);
  setup.story = [&](const RecordingFacts&) { return &story; };
  setup.films.make = [](const RecordingFacts&, int64_t, int64_t, const std::string&, int) {};
  page.open(std::move(setup));
  const auto press = [&](bool RecordingsInput::*key) {
    RecordingsInput in;
    in.*key = true;
    page.input(in);
  };
  const auto type = [&](const char* text) {
    RecordingsInput in;
    in.typed = text;
    page.input(in);
  };
  picture(lab, page, kDesk, "demos", "EVERY DEMO, THE PICKED ONE TOLD OF",
          "every column in line, the winner first; the panel's players by score");
  picture(lab, page, kPhone, "demos-phone", "THE SAME ON A PHONE HELD UPRIGHT",
          "nothing cut off but by dots, the keys on the screen");
  type("h");
  picture(lab, page, kDesk, "demos-moments", "WHAT HAPPENED IN IT",
          "the match as a graph, then its moments with who did them; one of them picked");
  picture(lab, page, kPhone, "demos-moments-phone", "THE SAME ON A PHONE",
          "the moments under the list");
  press(&RecordingsInput::back);
  type("c");
  picture(lab, page, kDesk, "demos-columns", "THE COLUMNS",
          "each column with whether it is shown; the one picked can be moved");
  press(&RecordingsInput::back);
  type("f");
  type("4on4 red");
  picture(lab, page, kDesk, "demos-search", "A SEARCH", "the words typed, team games alone");
  press(&RecordingsInput::down);  // to the list
  press(&RecordingsInput::down);
  type(" ");
  picture(lab, page, kDesk, "demos-scores", "ONE MATCH'S SCORES",
          "each team with its players under it, the better team first");
  press(&RecordingsInput::back);
  press(&RecordingsInput::folders);
  picture(lab, page, kDesk, "demos-folders", "THE FOLDERS",
          "the game's own, the player's, and a row that adds one");
}

// One match with three players' recordings of it, one of them begun late, and a name pointed at.
void joined_pictures(ge::lab::Lab& lab, std::vector<RecordingFacts> matches) {
  ge::console::Console con;
  RecordingLibrary library;
  LibrarySettings settings{.library = &library, .own = {"/games/sample/demos"}, .folders = ""};
  add_library_settings(con, settings);
  matches.resize(std::min<size_t>(matches.size(), 12));
  const auto team =
      std::find_if(matches.begin(), matches.end(), [](const auto& f) { return f.teamplay; });
  if (team == matches.end()) return;
  RecordingFacts whole = *team;
  whole.start_s = 2'000'000'000;  // the newest
  *team = whole;
  for (const size_t who : {size_t{0}, size_t{3}}) {
    RecordingFacts his = whole;
    his.recorder = his.players[who].name;
    his.path += his.recorder;
    if (who == 3) {
      his.start_s += 120;
      his.duration_ms -= 120'000;
      for (RecordedPlayer& p : his.players) p.score /= 2;
    }
    matches.push_back(his);
  }
  RecordingsPage page;
  page.add_settings(con.cvars());
  RecordingsSetup setup{.library = &library, .settings = &settings, .cvars = &con.cvars()};
  setup.packed = std::move(matches);
  page.open(std::move(setup));
  // The pointer goes down the names until it is on the third of them that is lit.
  const auto point = [&](float x) {
    ge::ui::DrawList out;
    out.begin(kDesk.w, kDesk.h);
    std::vector<int> met;
    RecordingsInput in;
    in.pointer_moved = true;
    for (in.pointer = {x, 0}; in.pointer.y < static_cast<float>(kDesk.h); in.pointer.y += 4) {
      page.draw(out, ge::ui::MenuStyle{});
      page.input(in);
      const int lit = page.lit_player();
      if (lit >= 0 && std::find(met.begin(), met.end(), lit) == met.end()) met.push_back(lit);
      if (met.size() == 3) return;
    }
    lab.fail("no name on the page is lit under the pointer", "see recordings_page_eyes.cpp");
  };
  point(static_cast<float>(kDesk.w) * 0.85f);
  picture(
      lab, page, kDesk, "demos-joined", "THREE RECORDINGS OF ONE MATCH, ONE ROW",
      "3 views in its row; the player under the pointer lit, and what a click does in the foot");
  RecordingsInput in;
  in.typed = " ";
  page.input(in);
  point(static_cast<float>(kDesk.w) * 0.5f);
  picture(lab, page, kDesk, "demos-joined-scores", "THE SAME OVER THE WHOLE WINDOW",
          "the player under the pointer lit, and what a click does in the foot");
}

// A frame somebody might have filmed: a floor, a wall, a light, and something coming through it.
ge::lab::Picture filmed(int which) {
  ge::lab::Picture p;
  p.width = 1280, p.height = 720;
  p.rgba.reserve(size_t{1280} * 720 * 4);
  for (int y = 0; y < p.height; y++)
    for (int x = 0; x < p.width; x++) {
      const int dx = x - 300 - which * 170, dy = y - 330;
      const int light = std::max(0, 220 - (dx * dx + dy * dy) / 260);
      const int brick = (y / 40 + (x + (y / 40 % 2) * 40) / 80) % 3 * 14 + (y > 480 ? 24 : 60);
      const bool body = std::abs(dx) < 46 && dy > -40 && dy < 230;
      const int r = body ? 40 : brick + light, g = body ? 36 : brick * 4 / 5 + light * 3 / 5;
      for (const int v : {r, g, body ? 52 : brick * 3 / 5 + light * which / 6, 255})
        p.rgba.push_back(static_cast<uint8_t>(std::clamp(v, 0, 255)));
    }
  return p;
}

// Recordings that carry pictures, on the disk: read as the page reads them, and one pointed at.
void embedded_pictures(ge::lab::Lab& lab, std::vector<RecordingFacts> matches) {
  namespace fs = std::filesystem;
  const fs::path folder = fs::temp_directory_path() / "ge_recordings_lab_pictures";
  fs::remove_all(folder);
  fs::create_directories(folder);
  matches.resize(std::min<size_t>(matches.size(), 3));
  matches[0].start_s = 2'000'000'000;  // the newest
  std::vector<uint8_t> file;
  ge::replay::StreamWriter w;
  ge::replay::StreamHeader head;
  head.game = "sample";
  ge::replay::stream_begin(w, head, file);
  ge::replay::stream_finish(w, {});
  std::vector<ge::replay::Picture> all{
      ge::replay::make_picture(filmed(0), 600'000, 0, ge::replay::kPictureResult, "")};
  const char* const what[] = {"three in a row", "the last flag", "five in ten seconds"};
  for (int i = 1; i < 4; i++)
    all.push_back(ge::replay::make_picture(filmed(i), int64_t{143'000} * i, 0,
                                           ge::replay::kPictureMoment, what[i - 1]));
  std::string error;
  if (!ge::replay::put_pictures(file, all, error)) {
    lab.fail("the pictures do not go in: " + error, "see engine/replay/pictures.cpp");
    return;
  }
  lab.metric("pictures.bytes", static_cast<double>(file.size()), "B");
  std::ofstream(folder / "final.ged", std::ios::binary)
      .write(reinterpret_cast<const char*>(file.data()), static_cast<std::streamsize>(file.size()));
  ge::console::Console con;
  RecordingLibrary library;
  LibrarySettings settings{.library = &library, .own = {folder.string()}, .folders = ""};
  add_library_settings(con, settings);
  library.set_extensions({".ged"});
  library.set_reader(
      [&](const std::string& path, RecordingFacts& out, std::string&) {
        out = matches[0];
        out.path = path;
        out.name = "final.ged";
        return true;
      },
      "1");
  library.set_settling(0);
  library.set_folders({folder.string()});
  library.run_now();
  matches.erase(matches.begin());
  RecordingsPage page;
  page.add_settings(con.cvars());
  RecordingsSetup setup{.library = &library, .settings = &settings, .cvars = &con.cvars()};
  setup.packed = std::move(matches);
  page.open(std::move(setup));
  const auto until = Clock::now() + std::chrono::seconds(30);
  while (page.pictures() == nullptr && Clock::now() < until)
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
  picture(lab, page, kPhone, "demos-pictures-phone", "A DEMO WITH PICTURES IN IT, ON A PHONE",
          "the scores first; the pictures where there is room for them");
  ge::ui::DrawList out;
  out.begin(kDesk.w, kDesk.h);
  page.draw(out, ge::ui::MenuStyle{});
  RecordingsInput in;
  in.pointer_moved = true;
  for (in.pointer = {kDesk.w * 0.8f, static_cast<float>(kDesk.h)};
       in.pointer.y > 0 && page.lit_moment() < 0; in.pointer.y -= 4)
    page.input(in);
  if (page.lit_moment() < 0)
    lab.fail("no moment's picture is lit under the pointer", "see recordings_page_panel.cpp");
  picture(
      lab, page, kDesk, "demos-pictures", "A DEMO WITH PICTURES IN IT",
      "its closing scores and three moments under the scores; the one under the pointer framed, "
      "and what a click does in the foot");
  fs::remove_all(folder);
}

// The page with sites on the net. The one that answers is a relay's two paths on this machine; the
// other is a port nobody listens on. Nothing outside this machine is asked.
void net_pictures(ge::lab::Lab& lab, std::vector<RecordingFacts> matches) {
  std::string names;
  for (size_t i = 0; i < 9; i++)
    names += "2003-05-0" + std::to_string(i + 1) + "_finals_map" + std::to_string(i % 4) + ".rec\n";
  ge::net::FileServer server;
  std::string why;
  if (!ge::net::file_server_open(
          server, ge::net::loopback_v4(0), {},
          [&](const std::string& path, std::vector<uint8_t>& out) {
            if (path == "demo_filenames") out.assign(names.begin(), names.end());
            if (path.starts_with("demos/")) out.assign(size_t{3} << 20, 7);
            return !out.empty();
          },
          why)) {
    lab.note("no pictures of sites on the net: " + why);
    return;
  }
  const std::filesystem::path folder = std::filesystem::temp_directory_path() / "ge_recordings_lab";
  ge::console::Console con;
  RecordingLibrary library;
  LibrarySettings settings{.library = &library, .own = {"/games/sample/demos"}, .folders = ""};
  add_library_settings(con, settings);
  NetRecordings net;
  net.add_settings(con.cvars());
  const std::string port = std::to_string(server.listener.local.port);
  con.cvars().set("demo_sources", "relay:127.0.0.1:" + port + ";relay:127.0.0.1:1",
                  ge::console::Source::local);
  NetRecordingsSetup from;
  from.folder = folder.string();
  from.reading.endings = {".rec"};
  from.reading.by_name = [](const std::string& name, RecordingFacts& f) {
    f.map = name.substr(18, 4);
    f.mode = "duel";
    f.players.resize(2);
    f.players[0].name = "ann";
    f.players[1].name = "bo";
    f.start_s = 1051700400 + 86400 * (name[9] - '0');
  };
  net.set(std::move(from));
  RecordingsPage page;
  page.add_settings(con.cvars());
  RecordingsSetup setup{.library = &library, .settings = &settings, .cvars = &con.cvars()};
  matches.resize(std::min<size_t>(matches.size(), 6));
  setup.packed = std::move(matches);
  setup.net = &net;
  page.open(std::move(setup));
  double now_s = 0;
  RecordingsResult last = RecordingsResult::none;
  const auto frames = [&](const auto& until) {
    for (int i = 0; i < 3000 && !until(); i++) {
      ge::net::file_server_step(server, now_s += 0.001);
      last = page.input({});
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
  };
  const auto press = [&](bool RecordingsInput::*key) {
    RecordingsInput in;
    in.*key = true;
    page.input(in);
  };
  frames([&] { return !net.asking() && page.count() > 9; });
  press(&RecordingsInput::home);
  press(&RecordingsInput::down);
  picture(lab, page, kDesk, "demos-net", "DEMOS ON THE NET IN THE SAME LIST",
          "the site's demos above the game's own; the foot says where the picked one is");
  press(&RecordingsInput::accept);
  const std::string wanted = page.selection() != nullptr ? page.selection()->path : "";
  frames([&] { return net.fetching(wanted).received > 0; });
  picture(lab, page, kDesk, "demos-net-coming", "ONE OF THEM ON ITS WAY",
          "how much of it is here, in the foot");
  frames([&] { return last == RecordingsResult::play; });
  press(&RecordingsInput::folders);
  press(&RecordingsInput::down);
  picture(lab, page, kDesk, "demos-net-sites", "THE SITES AFTER THE FOLDERS",
          "how many each lists, the one that does not answer, and a row that adds one");
  press(&RecordingsInput::accept);
  RecordingsInput in;
  in.typed = "archive:old-matches";
  page.input(in);
  picture(lab, page, kDesk, "demos-net-address", "AN ADDRESS BEING TYPED",
          "the address on the line above the list, the keys for it below");
  ge::net::file_server_close(server);
  std::error_code bad;
  std::filesystem::remove_all(folder, bad);
}

void run(ge::lab::Lab& lab) {
  const auto count = static_cast<size_t>(lab.arg_num("count"));
  ge::core::Rng rng{38};
  std::vector<std::string> people(400);
  for (std::string& p : people) p = a_name(rng);
  std::vector<KeptRecording> made;
  made.reserve(count);
  for (size_t i = 0; i < count; i++) made.push_back(a_match(rng, i, people));

  std::vector<const KeptRecording*> all;
  all.reserve(made.size());
  for (const KeptRecording& k : made) all.push_back(&k);
  std::vector<uint8_t> bytes;
  const double write_ms = best_ms(3, [&] { bytes = write_library_index("lab", all); });
  std::vector<KeptRecording> back;
  bool good = false;
  const double read_ms = best_ms(3, [&] { good = read_library_index(bytes, "lab", back); });
  lab.metric("index.bytes", double(bytes.size()), "B");
  lab.metric("index.read-back", good && back.size() == count ? 1 : 0, "");
  lab.metric("index.write", write_ms, "ms", Det::measured);
  lab.metric("index.read", read_ms, "ms", Det::measured);

  std::vector<RecordingFacts> shown;
  for (size_t i = 0; i < std::min<size_t>(count, 60); i++) shown.push_back(made[i].facts);
  std::vector<RecordingRef> refs;
  const double words_ms = best_ms(1, [&] {
    for (KeptRecording& k : back) refs.push_back(make_recording(std::move(k.facts), {}, 0));
  });
  std::shared_ptr<const RecordingRows> rows;
  const double list_ms = best_ms(3, [&] { rows = make_rows(refs, 1); });
  lab.metric("words.all", words_ms, "ms", Det::measured);
  lab.metric("list.make", list_ms, "ms", Det::measured);

  const double groups_ms = best_ms(3, [&] { (void)group_recordings(rows->list); });
  lab.metric("groups.found", double(rows->groups.all.size()), "");
  lab.metric("groups.make", groups_ms, "ms", Det::measured);
  ge::replay::MyMatches mine;
  mine.set_names(std::vector<std::string>{people[7]});
  ge::replay::MyRecord record;
  const double record_ms = best_ms(3, [&] { record = my_record(*rows, mine); });
  lab.metric("mine.matches", record.total.matches, "");
  lab.metric("mine.won", record.total.won, "");
  lab.metric("mine.count", record_ms, "ms", Det::measured);

  constexpr std::pair<const char*, const char*> kAsked[] = {
      {"nothing", ""},
      {"one-letter", "e"},
      {"map", "map7"},
      {"player", "player:kael"},
      {"several", "duel ra 2009 -server3"},
      {"date", "date:2004..2006"},
      {"score", "score:>200"},
      {"result", "30-12"},
      {"no-such", "zzzzz"},
      {"won", "is:won"},
      {"quoted", "\"the halls of\" team:red"}};
  ge::lab::LabTable table{"searches", {"asked", "words", "found", "ms"}, {}};
  double worst = 0;
  for (const auto& [name, words] : kAsked) {
    std::vector<RecordingHit> hits;
    const double ms = best_ms(
        5, [&, w = words] { hits = search_recordings(*rows, w, -kByDate, 20000, nullptr, &mine); });
    worst = std::max(worst, ms);
    lab.metric("found." + std::string(name), double(hits.size()), "");
    table.rows.push_back(
        {name, words, std::to_string(hits.size()), ge::core::num::to_fixed(ms, 3)});
  }
  lab.table(std::move(table), Det::measured);
  lab.metric("search.worst", worst, "ms", Det::measured);
  if (shown.size() > 1) {
    joined_pictures(lab, shown);
    embedded_pictures(lab, shown);
    net_pictures(lab, shown);
    pictures(lab, std::move(shown));
  }
}

const ge::lab::LabSpec kSpec{
    "recordings",
    ge::lab::LabKind::bench,
    "engine",
    "engine/replay/library.hpp",
    "replay",
    "How long do a player's recordings take to come off the disk's index and to be searched?",
    {{"count", "10000", "how many recordings"}},
    "--count=500",
    run,
};
GE_LAB(kSpec);

}  // namespace
