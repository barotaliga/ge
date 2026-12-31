// Demos and moments saved as videos from the game (client/demos/video_save.hpp): the command line
// that makes one, what its program tells the window, the files' names, the moment V saves, and the
// queue run on a stand-in program (a shell script), so no GPU and no pack is needed.
//
// ge:summary Tests videos saved from the game: arguments, lines, names, moments, queue, stop
// ge:keywords test video_save video-saver demo_video beside part-file progress cancel moment
// ge:skill replay shooter testing
#include <chrono>
#include <filesystem>
#include <fstream>
#include <functional>
#include <string>
#include <thread>
#include <vector>

#include "check.hpp"
#include "replay/highlights.hpp"
#include "shooters_edge/client/demos/video_save.hpp"
#include "shooters_edge/client/window/args.hpp"

namespace {

namespace fs = std::filesystem;
namespace cl = shooters_edge::client;
using Kind = cl::VideoLine::Kind;

struct Folder {
  fs::path root;
  explicit Folder(const char* name) : root(fs::temp_directory_path() / name) {
    std::error_code ec;
    fs::remove_all(root, ec);
    fs::create_directories(root);
  }
  ~Folder() {
    std::error_code ec;
    fs::remove_all(root, ec);
  }
  void put(const std::string& name, const std::string& text = "x") const {
    std::ofstream(root / name) << text;
  }
  bool has(const std::string& name) const { return fs::exists(root / name); }
};

}  // namespace

TEST(what_the_program_tells_is_read_back) {
  const cl::VideoLine at = cl::read_video_line("video: " + std::string("at 12.500 of 90.000\r\n"));
  CHECK(at.kind == Kind::at && at.at_s == 12.5 && at.of_s == 90);
  for (const cl::VideoLine& l : {cl::VideoLine{.kind = Kind::saved, .words = "/a b/duel.webm"},
                                 cl::VideoLine{.kind = Kind::failed, .words = "No room: 0 left."},
                                 cl::VideoLine{.kind = Kind::at, .at_s = 1.25, .of_s = 0}}) {
    const cl::VideoLine back = cl::read_video_line(cl::video_line(l));
    CHECK(back.kind == l.kind && back.words == l.words && back.at_s == l.at_s);
  }
  for (const char* other : {"", "demovideo: picture 300 at 5 s", "video: ", "video: at soon"})
    CHECK(cl::read_video_line(other).kind == Kind::none);
}

TEST(the_command_line_opens_the_same_game_and_the_same_piece) {
  const cl::VideoAsk ask{.demo = "demos/duel.mvd.gz", .from_s = 80, .to_s = 95.5, .track = 3};
  const cl::VideoPlace place{.program = "se",
                             .game = "q2",
                             .basedir = "/games/two",
                             .folder = "ctf",
                             .home = "/home",
                             .videos = "/v",
                             .sets = {{"demo_video_size", "720p"}}};
  std::vector<std::string> words = cl::video_args(ask, place, 77);
  CHECK(words.front() == "se");
  words.erase(words.begin());
  std::vector<char*> argv = {words.front().data()};
  std::string program = "se";
  argv[0] = program.data();
  for (std::string& w : words) argv.push_back(w.data());
  cl::Args a;
  std::string why;
  CHECK_MSG(cl::parse(static_cast<int>(argv.size()), argv.data(), a, why), why);
  CHECK(a.demovideo == ask.demo && a.beside == 77 && a.game == "ctf");
  CHECK(fs::path(a.video) == fs::path("/v") / "duel");
  CHECK(a.from == 80 && a.to == 95.5);
  const auto set = [&](const std::string& name, const std::string& value) {
    for (size_t i = 0; i + 2 < a.plus.size(); i++)
      if (a.plus[i] == "+set" && a.plus[i + 1] == name && a.plus[i + 2] == value) return true;
    return false;
  };
  CHECK(set("fs_basegame", "q2") && set("fs_basedir_q2", "/games/two"));
  CHECK(set("fs_homedir", "/home") && set("demo_video_size", "720p"));
}

TEST(a_video_never_takes_a_name_that_is_taken) {
  const Folder f("ge_se_video_names");
  CHECK(cl::video_file(f.root, "duel", "webm") == f.root / "duel.webm");
  f.put("duel.webm");
  f.put("duel-2.webm");
  CHECK(cl::video_file(f.root, "duel", "webm") == f.root / "duel-3.webm");
  CHECK(cl::video_file(f.root, "duel", "mp4") == f.root / "duel.mp4");
}

TEST(half_a_video_whose_program_is_gone_is_removed_and_no_other) {
  const Folder f("ge_se_video_parts");
  const fs::path mine = cl::video_part(f.root, cl::this_process(), "webm");
  f.put(mine.filename().string());
  f.put(".video-999999999.part.webm");
  f.put("duel.webm");
  cl::drop_old_parts(f.root);
  CHECK(fs::exists(mine) && f.has("duel.webm") && !f.has(".video-999999999.part.webm"));
}

TEST(the_moment_is_the_replay_the_highlight_or_the_seconds_round_now) {
  std::vector<ge::replay::Highlight> found(2);
  found[0].from_s = 20, found[0].to_s = 31;
  found[1].from_s = 60, found[1].to_s = 72;
  const auto is = [](const cl::VideoMoment& m, double from, double to) {
    return m.from_s == from && m.to_s == to;
  };
  CHECK(is(cl::video_moment(&found[1], found, 25, 600), 60, 72));
  CHECK(is(cl::video_moment(nullptr, found, 25, 600), 20, 31));
  CHECK(is(cl::video_moment(nullptr, found, 100, 600), 90, 105));
  CHECK(is(cl::video_moment(nullptr, found, 4, 600), 0, 9));
  CHECK(is(cl::video_moment(nullptr, {}, 599, 600), 589, 600));
}

#ifndef _WIN32
namespace {

// A stand-in for the game's program: `body` runs with the asked file as $file.
struct Stage {
  Folder f{"ge_se_video_saver"};
  cl::VideoSaver saver;
  double t = 0;
  std::vector<std::string> told;

  cl::VideoPlace place(const std::string& body) const {
    f.put("program", "#!/bin/sh\nfor a; do case \"$a\" in " + (f.root / "videos").string() +
                         "/*) file=$a;; esac; done\n" + body + "\n");
    fs::permissions(f.root / "program", fs::perms::owner_all);
    return {.program = (f.root / "program").string(),
            .videos = (f.root / "videos").string(),
            .logs = f.root.string()};
  }
  // Frames until `done`, ten seconds at most.
  bool until(const std::function<bool()>& done) {
    for (int i = 0; i < 500 && !done(); i++) {
      t += 0.3;  // past the next look at the log
      for (std::string& line : saver.frame(t)) told.push_back(std::move(line));
      std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    return done();
  }
};

}  // namespace

TEST(videos_are_made_one_after_another_and_told_of) {
  Stage s;
  const cl::VideoPlace place =
      s.place("echo 'video: at 15.000 of 60.000'\nwhile [ ! -f " + (s.f.root / "go").string() +
              " ]; do sleep 0.02; done\necho \"video: saved $file.webm\"");
  CHECK(s.saver.words("a.mvd").empty());
  CHECK(s.saver.save({.demo = "a.mvd"}, place) == "Saving a video of the whole demo.");
  CHECK(s.saver.save({.demo = "b.mvd"}, place).ends_with("after the one being made."));
  CHECK(s.saver.making("a.mvd") && s.saver.making("b.mvd") && !s.saver.making("c.mvd"));
  CHECK(s.until([&] { return s.saver.words("a.mvd").find("25%") != std::string::npos; }));
  CHECK(s.saver.words("a.mvd").ends_with("V stops it."));
  CHECK(s.saver.words("b.mvd").find("after the one before it") != std::string::npos);
  CHECK(s.saver.words("c.mvd").starts_with("Saving the video of a: 25%"));
  s.f.put("go");
  CHECK(s.until([&] { return !s.saver.saved("b.mvd").empty(); }));
  CHECK(s.saver.saved("a.mvd") == (s.f.root / "videos" / "a.webm").string());
  CHECK(s.told.size() == 2 && s.told[0] == "The video is saved: " + s.saver.saved("a.mvd"));
  CHECK(!s.saver.making("a.mvd"));
}

TEST(a_video_stopped_ends_its_program_and_the_next_one_starts) {
  Stage s;
  const cl::VideoPlace place =
      s.place("echo $$ > " + (s.f.root / "pid").string() +
              "\ncase \"$file\" in */a) exec sleep 60;; esac\necho \"video: saved $file.webm\"");
  s.f.put("moment.bytes");
  s.saver.save({.demo = "a.mvd"}, place);
  s.saver.save({.demo = (s.f.root / "moment.bytes").string(),
                .name = "b",
                .from_s = 1,
                .to_s = 3,
                .temporary = true},
               place);
  CHECK(s.until([&] { return s.f.has("pid"); }));
  CHECK(!s.saver.stop("a.mvd").empty() && s.saver.stop("a.mvd").empty());
  CHECK(s.until([&] { return !s.told.empty(); }));
  CHECK(s.told[0].ends_with("b.webm") && !s.f.has("moment.bytes"));
  CHECK(s.saver.stop_all() == "No video is being saved.");
}

TEST(a_program_that_fails_says_why_and_one_that_only_ends_is_noticed) {
  Stage s;
  s.saver.save({.demo = "a.mvd"}, s.place("echo 'video: failed It is no recording.'"));
  CHECK(s.until([&] { return s.told.size() == 1; }));
  CHECK_MSG(s.told[0] == "The video of a could not be saved. It is no recording.", s.told[0]);
  CHECK(s.saver.words("a.mvd") == "The video could not be saved. It is no recording.");
  s.saver.save({.demo = "a.mvd"}, s.place("exit 1"));
  CHECK(s.until([&] { return s.told.size() == 2; }));
  CHECK(s.told[1].find("It ended early") != std::string::npos);
  s.saver.save({.demo = "a.mvd"}, {.program = (s.f.root / "nothing").string(),
                                   .videos = (s.f.root / "videos").string(),
                                   .logs = s.f.root.string()});
  CHECK(s.until([&] { return s.told.size() == 3; }));
}
#endif
