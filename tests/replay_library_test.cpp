// engine/replay/library.hpp and library_index.hpp: folders walked, recordings read once and known
// again, those that are gone or cannot be reached, the index refused when damaged, and the thread
// that is paused, told to look again and stopped.
//
// ge:summary Test: the recordings library's walk, index, re-reads, shut folders, pause and stop
// ge:keywords test demo recordings library index walk pause stop damaged symlink
// ge:skill testing replay
#include "replay/library.hpp"

#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <span>
#include <string>
#include <thread>
#include <vector>

#include "check.hpp"
#include "replay/library_index.hpp"
#include "save/fields.hpp"
#include "temp_dir.hpp"

namespace {

namespace fs = std::filesystem;
using namespace ge::replay;

// A folder of its own, and a reader that counts: a file's first word is the map, "bad" refused,
// "theirs" another game's.
struct Shelf {
  fs::path root;
  std::atomic<int> reads{0};

  explicit Shelf(const std::string& name) : root(fs::temp_directory_path() / name) {
    fs::remove_all(root);
    fs::create_directories(root / "demos");
  }
  ~Shelf() { ge::test::clear_dir(root); }
  void put(const std::string& path, const std::string& text, int minutes_old) const {
    fs::create_directories((root / path).parent_path());
    std::ofstream(root / path) << text;
    fs::last_write_time(root / path,
                        fs::file_time_type::clock::now() - std::chrono::minutes(minutes_old));
  }
  RecordingReader reader() {
    return [this](const std::string& path, RecordingFacts& out, std::string& why) {
      reads++;
      std::ifstream(path) >> out.map;
      if (out.map != "bad" && out.map != "theirs") return true;
      if (out.map == "theirs") out.read = ReadState::elsewhere;
      why = "Not a demo.";
      return false;
    };
  }
  void set_up(RecordingLibrary& lib, const std::string& version = "1") {
    lib.set_extensions({".rec"});
    lib.set_reader(reader(), version);
    lib.set_index(root / "kept", "game");
    lib.set_folders({(root / "demos").string()});
  }
};

std::string maps(RecordingLibrary& lib) {
  std::string out;
  const auto rows = lib.rows();
  for (size_t i = 0; i < rows->size(); i++) {
    const RecordingFacts& f = (*rows)[i];
    out += (i > 0 ? " " : "") + (f.read == ReadState::ok        ? f.map
                                 : f.read == ReadState::refused ? std::string("-")
                                                                : std::string("?"));
  }
  return out;
}

TEST(finds_what_is_there_newest_first_and_reads_it_once) {
  Shelf s("ge_library_once");
  s.put("demos/a.rec", "keep", 30);
  s.put("demos/deep/er/b.REC", "halls", 10);
  s.put("demos/c.rec.gz", "yard", 20);
  s.put("demos/bad.rec", "bad", 40);
  s.put("demos/note.txt", "no", 5);
  s.put("demos/.hidden/d.rec", "no", 5);
  {
    RecordingLibrary lib;
    s.set_up(lib);
    lib.run_now();
    CHECK(maps(lib) == "halls yard keep -");
    CHECK((*lib.rows())[3].why == "Not a demo.");
    const LibraryState st = lib.state();
    CHECK(st.found == 4 && st.read == 3 && st.refused == 1 && !st.at_work);
    CHECK(s.reads == 4);
    lib.run_now();
    CHECK(s.reads == 4);
  }
  // The next launch, with one file changed and one gone.
  s.put("demos/a.rec", "keep2", 1);
  fs::remove(s.root / "demos/bad.rec");
  RecordingLibrary lib;
  s.set_up(lib);
  lib.run_now();
  CHECK(maps(lib) == "keep2 halls yard");
  CHECK(s.reads == 5);
  // Words are made again for another way to read a name, the files are not.
  lib.set_plain_name([](std::string_view) { return std::string("plain"); });
  lib.run_now();
  CHECK(s.reads == 5 && maps(lib) == "keep2 halls yard");
  lib.refresh(true);
  lib.run_now();
  CHECK(s.reads == 8);
  // Another reader knows nothing of what this one read.
  lib.set_reader(s.reader(), "2");
  lib.run_now();
  CHECK(s.reads == 11);
}

// A description kept beside a recording, or a list for its folder, changes what the reader says.
TEST(a_file_is_read_again_when_what_lies_beside_it_changed) {
  Shelf s("ge_library_beside");
  s.put("demos/a.rec", "keep", 30);
  s.put("demos/b.rec", "halls", 20);
  uint64_t beside_a = 0;
  const auto number = [&](const std::string& path) {
    return fs::path(path).filename() == "a.rec" ? beside_a : 7;
  };
  {
    RecordingLibrary lib;
    s.set_up(lib);
    lib.set_beside(number);
    lib.run_now();
    lib.run_now();
    CHECK(s.reads == 2);  // the same numbers: known
    beside_a = 99;
    lib.run_now();
    CHECK(s.reads == 3);  // the one whose number changed, once
    lib.run_now();
    CHECK(s.reads == 3 && maps(lib) == "halls keep");
  }
  // The numbers are kept with the files, over a launch.
  RecordingLibrary lib;
  s.set_up(lib);
  lib.set_beside(number);
  lib.run_now();
  CHECK(s.reads == 3);
  beside_a = 0;  // taken away again
  lib.run_now();
  CHECK(s.reads == 4);
}

// The first index had no number: it is read as it stands, so nobody's recordings are read anew.
TEST(an_index_from_before_the_numbers_is_still_read) {
  ge::save::FieldOut old;
  old.whole(0x42494c52);
  old.whole(1);
  old.text("r");
  old.whole(1);
  for (const char* text : {"/x/a.rec", "a.rec"}) old.text(text);
  old.whole(5);          // bytes
  old.signed_whole(6);   // written_s
  old.signed_whole(-5);  // stamp
  KeptRecording k;       // and the rest as today's index has it
  k.facts.read = ReadState::ok;
  k.facts.map = "keep";
  const KeptRecording* const all[] = {&k};
  const std::vector<uint8_t> now = write_library_index("r", all);
  // Today's: the mark (5 bytes), the version, "r" (2), the count, two empty texts, bytes,
  // written_s, stamp and beside at 0 (6), then the rest, then the seal the writer adds.
  // Its last two bytes are the event and the folder, both empty.
  std::span<const uint8_t> body;
  CHECK(ge::save::sealed_body(now, body));
  old.bytes.insert(old.bytes.end(), body.begin() + 15, body.end() - 2);
  old.seal();
  std::vector<KeptRecording> back;
  CHECK(read_library_index(old.bytes, "r", back) && back.size() == 1);
  if (back.size() != 1) return;
  CHECK(back[0].stamp == -5 && back[0].beside == 0 && back[0].facts.map == "keep");
}

TEST(a_folder_inside_another_or_in_a_circle_is_walked_once) {
  Shelf s("ge_library_circle");
  s.put("demos/in/a.rec", "keep", 30);
  std::error_code ec;
  fs::create_directory_symlink(s.root / "demos", s.root / "demos/in/round", ec);
  RecordingLibrary lib;
  s.set_up(lib);
  lib.set_folders({(s.root / "demos/in").string(), (s.root / "demos").string() + "/"});
  lib.run_now();
  CHECK_MSG(maps(lib) == "keep", maps(lib));
}

TEST(another_games_file_is_known_and_in_nobodys_list) {
  Shelf s("ge_library_theirs");
  s.put("demos/a.rec", "keep", 30);
  s.put("demos/b.rec", "theirs", 20);
  s.put("demos/bad.rec", "bad", 40);
  s.put("demos/new.rec", "yard", 0);
  s.put("mine/c.rec", "halls", 0);
  const auto set_up = [&](RecordingLibrary& lib) {
    s.set_up(lib);
    lib.set_folders({(s.root / "demos").string(), (s.root / "mine").string()});
  };
  // Two are still growing; the one beside another game's file is not listed yet.
  {
    RecordingLibrary lib;
    set_up(lib);
    lib.set_settling(300);
    lib.run_now();
    CHECK_MSG(maps(lib) == "? keep -", maps(lib));
    const LibraryState st = lib.state();
    CHECK(st.found == 4 && st.read == 1 && st.refused == 1);
    CHECK(s.reads == 3);
  }
  // The next launch opens it no more; changed, it may be ours.
  RecordingLibrary lib;
  set_up(lib);
  lib.set_settling(0);
  lib.run_now();
  CHECK(s.reads == 5);
  const LibraryState st = lib.state();
  CHECK(st.found == 4 && st.read == 3 && st.refused == 1);
  s.put("demos/b.rec", "ours", 10);
  lib.run_now();
  CHECK(s.reads == 6 && lib.state().found == 5 && lib.rows()->size() == 5);
}

TEST(a_folder_that_is_away_keeps_its_recordings) {
  Shelf s("ge_library_away");
  s.put("demos/a.rec", "keep", 30);
  s.put("stick/b.rec", "halls", 10);
  RecordingLibrary lib;
  s.set_up(lib);
  lib.set_folders({(s.root / "demos").string(), (s.root / "stick").string()});
  lib.run_now();
  CHECK(maps(lib) == "halls keep");
  fs::rename(s.root / "stick", s.root / "pulled-out");
  lib.run_now();
  CHECK(maps(lib) == "keep");
  RecordingLibrary next;  // and over a launch without it
  s.set_up(next);
  next.set_folders({(s.root / "demos").string(), (s.root / "stick").string()});
  next.run_now();
  fs::rename(s.root / "pulled-out", s.root / "stick");
  next.run_now();
  CHECK(maps(next) == "halls keep");
  CHECK(s.reads == 2);
}

TEST(a_file_still_growing_is_listed_and_waits) {
  Shelf s("ge_library_growing");
  s.put("demos/a.rec", "keep", 0);
  RecordingLibrary lib;
  s.set_up(lib);
  lib.set_settling(3600);
  lib.run_now();
  CHECK(maps(lib) == "?");
  lib.set_settling(0);
  lib.run_now();
  CHECK(maps(lib) == "keep");
}

TEST(a_damaged_index_is_none) {
  KeptRecording k;
  k.stamp = -5;
  k.beside = 1ull << 63;
  k.facts.path = "/x/a.rec";
  k.facts.read = ReadState::ok;
  k.facts.duration_ms = 1234567;
  k.facts.players.push_back({.name = "\x01\"an\xFFna\n", .team = "red", .score = -3, .top = 4});
  k.facts.teams.push_back({"red", 7});
  const KeptRecording* const all[] = {&k};
  const std::vector<uint8_t> bytes = write_library_index("r", all);
  std::vector<KeptRecording> back;
  CHECK(read_library_index(bytes, "r", back) && back.size() == 1);
  CHECK(back[0].stamp == -5 && back[0].beside == 1ull << 63 &&
        back[0].facts.duration_ms == 1234567);
  CHECK(back[0].facts.players[0].score == -3 && back[0].facts.players[0].deaths == kNoFigure);
  CHECK(back[0].facts.players[0].name == k.facts.players[0].name);  // any bytes at all
  CHECK(back[0].facts.teams[0].score == 7);
  CHECK(!read_library_index(bytes, "another", back) && back.empty());
  for (size_t i = 0; i < bytes.size(); i++) {
    std::vector<uint8_t> hurt = bytes;
    hurt[i] ^= 0x10;
    CHECK(!read_library_index(hurt, "r", back));
    hurt.resize(i);
    CHECK(!read_library_index(hurt, "r", back));
  }
}

// Waits for what must come; a test that would wait for ever fails instead.
template <class Fn>
bool comes(const Fn& so) {
  for (int i = 0; i < 6000; i++) {
    if (so()) return true;
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
  return false;
}

TEST(beside_a_game_it_pauses_looks_again_and_stops) {
  Shelf s("ge_library_thread");
  for (int i = 0; i < 40; i++) s.put("demos/" + std::to_string(i) + ".rec", "keep", 100 + i);
  RecordingLibrary lib;
  s.set_up(lib);
  lib.pause(true);
  lib.start();
  std::this_thread::sleep_for(std::chrono::milliseconds(20));
  CHECK(s.reads == 0 && lib.state().paused);
  lib.pause(false);
  CHECK(comes([&] { return lib.state().read == 40 && !lib.state().at_work; }));
  s.put("demos/new.rec", "halls", 1);
  lib.refresh();
  CHECK(comes([&] { return maps(lib).starts_with("halls keep"); }));
  CHECK(comes([&] { return !lib.state().at_work; }));
  CHECK(s.reads == 41);

  // Stopped while every reader is busy: those end, no other begins, and what was read is kept.
  std::mutex gate;
  gate.lock();
  std::atomic<int> begun{0};
  lib.set_threads(2);
  lib.set_reader(
      [&](const std::string&, RecordingFacts& out, std::string&) {
        begun++;
        const std::lock_guard wait(gate);
        out.map = "slow";
        return true;
      },
      "slow");
  CHECK(comes([&] { return begun > 0; }));
  std::thread stopping([&] { lib.stop(); });
  std::this_thread::sleep_for(std::chrono::milliseconds(20));
  gate.unlock();
  stopping.join();
  CHECK(begun <= 41);
  CHECK(!lib.state().at_work);
}

}  // namespace
