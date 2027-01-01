// engine/server/hosted: a game's dedicated server hosted in another program. It opens from the
// dedicated server's own flags, runs the frames due by the host's clock (no more), takes console
// lines, hands every printed line to the host, ends on `quit` as the dedicated server does, runs
// the same frames as the server driven by hand, and is one per process.
//
// ge:summary Test: the hosted server run: open, step by the host's clock, console, lines, close
// ge:keywords test hosted-run hosted-server step printed-lines one-per-process
// ge:skill net testing
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "check.hpp"
#include "replay/metadata_stream.hpp"
#include "server/hosted.hpp"
#include "server/sample.hpp"
#include "server/server.hpp"

using namespace ge::server;
using Clock = std::chrono::steady_clock;

namespace {

// An empty game root of its own, so no server.cfg on the machine is read.
std::string empty_root(const char* name) {
  const std::filesystem::path root = std::filesystem::temp_directory_path() / name;
  std::filesystem::remove_all(root);
  std::filesystem::create_directories(root / "base");
  return root.string();
}

struct Printed {
  std::vector<std::string> lines;
  std::vector<std::string> errors;
  HostedRun::Lines sink() {
    return
        [this](std::string_view line, bool error) { (error ? errors : lines).emplace_back(line); };
  }
  bool has(std::string_view part) const {
    for (const std::string& l : lines)
      if (l.find(part) != std::string::npos) return true;
    return false;
  }
};

Clock::time_point after(Clock::time_point t, double seconds) {
  return t + std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(seconds));
}

}  // namespace

TEST(a_hosted_run_steps_by_the_hosts_clock_and_quits_like_the_dedicated_server) {
  const std::string root = empty_root("ge_hosted_quit");
  Printed out;
  HostedRun run;
  std::string error;
  CHECK_MSG(run.open({"--offline", "--root=" + root, "--name=Hosted Arena", "+set", "sv_seed", "2"},
                     sample_game(), out.sink(), error),
            error);
  CHECK(run.running() && run.code() == -1);
  CHECK(run.server() != nullptr && run.server()->frame == 0);
  CHECK(out.has("Hosted Arena"));  // the banner, handed to the host
  CHECK(out.errors.empty());
  const Clock::time_point t0 = Clock::now();
  // The first frame is due at once; a second's worth of host time runs a second's frames.
  CHECK(run.step(t0));
  CHECK_MSG(run.server()->frame == 1, std::to_string(run.server()->frame) + " frames");
  const double frame_s = run.server()->frame_s;
  CHECK(frame_s > 0);
  CHECK(run.step(after(t0, 1.0)));
  const auto expected = static_cast<int64_t>(1.0 / frame_s) + 1;
  CHECK_MSG(
      run.server()->frame >= expected - 1 && run.server()->frame <= expected + 1,
      std::to_string(run.server()->frame) + " frames, " + std::to_string(expected) + " expected");
  // Stepping again with no time passed runs nothing.
  const int64_t had = run.server()->frame;
  CHECK(run.step(after(t0, 1.0)));
  CHECK(run.server()->frame == had);
  // A console line runs on the server's console; its answer comes back as a line.
  out.lines.clear();
  CHECK(run.console("echo hello from the host"));
  CHECK(out.has("hello from the host"));
  // `quit` ends the run at its next frame, as the dedicated server ends.
  CHECK(run.console("quit"));
  CHECK(!run.step(after(t0, 2.0)));
  CHECK(!run.running());
  CHECK(run.code() == 0);
  CHECK(out.has("done: "));
  CHECK(!run.console("echo too late"));
  CHECK(run.close() == 0);
  CHECK(run.server() == nullptr);
  std::filesystem::remove_all(root);
}

// A game's farewell may drop its players. The recording of the match that was on still tells who
// played it: it closes before the farewell.
TEST(a_recording_closes_before_the_games_farewell_drops_its_players) {
  namespace md = ge::replay::metadata;
  static bool dropped = false;
  for (const char* const word : {"quit", "recycle"}) {
    dropped = false;
    const std::string root = empty_root("ge_hosted_farewell");
    const std::filesystem::path file = std::filesystem::path(root) / "match.ged";
    ServerGame g = sample_game();
    g.fill_status = [](const void*, ge::net::Status& st) {
      st.phase = ge::net::StatusPhase::playing;
      st.mode = "duel";
      st.map = "ring";
      if (dropped) return;
      for (const char* const name : {"a", "b"}) st.players.emplace_back().name = name;
    };
    g.quit = [](void*, const std::string&, bool) { dropped = true; };
    Printed out;
    HostedRun run;
    std::string error;
    CHECK_MSG(run.open({"--offline", "--root=" + root, "--record=" + file.string()}, g, out.sink(),
                       error),
              error);
    const Clock::time_point t0 = Clock::now();
    CHECK(run.step(t0));
    CHECK(run.step(after(t0, 1.0)));
    CHECK(run.console(word));
    CHECK(!run.step(after(t0, 2.0)));
    CHECK(dropped && run.close() == 0);
    std::ifstream in(file, std::ios::binary);
    const std::vector<uint8_t> bytes{std::istreambuf_iterator<char>(in), {}};
    in.close();
    md::Demo d;
    CHECK_MSG(md::demo_of_stream(bytes, d, error), error);
    const std::vector<md::Match>& all = md::known(d.matches);
    CHECK(all.size() == 1);
    if (all.size() == 1)
      CHECK(all[0].mode == "duel" && all[0].cut_end == true &&
            md::known(all[0].players).size() == 2);
    std::filesystem::remove_all(root);
  }
}

// The end line's wall time is the whole run's, from its start: paced frames move the next
// frame's due, never the start the end line measures from.
TEST(the_end_line_counts_the_whole_runs_wall_time) {
  const std::string root = empty_root("ge_hosted_wall");
  Printed out;
  HostedRun run;
  std::string error;
  CHECK_MSG(run.open({"--offline", "--root=" + root}, sample_game(), out.sink(), error), error);
  std::this_thread::sleep_for(std::chrono::milliseconds(300));
  CHECK(run.step(Clock::now()));  // every frame due by now is paced and run
  CHECK(run.console("quit"));
  CHECK(!run.step(Clock::now() + std::chrono::seconds(1)));
  double wall = -1;
  for (const std::string& l : out.lines)
    if (const size_t at = l.find(", wall "); l.rfind("done: ", 0) == 0 && at != std::string::npos)
      wall = std::strtod(l.c_str() + at + 7, nullptr);
  CHECK_MSG(wall >= 0.29, "the end line's wall time is " + std::to_string(wall) + " s");
  CHECK(run.close() == 0);
  std::filesystem::remove_all(root);
}

TEST(a_hosted_run_is_one_per_process_and_refuses_a_process_flag) {
  const std::string root = empty_root("ge_hosted_one");
  Printed out;
  std::string error;
  HostedRun first;
  CHECK_MSG(first.open({"--offline", "--root=" + root}, sample_game(), out.sink(), error), error);
  HostedRun second;
  CHECK(!second.open({"--offline", "--root=" + root}, sample_game(), out.sink(), error));
  CHECK_MSG(error.find("another hosted server") != std::string::npos, error);
  CHECK(!first.open({"--offline"}, sample_game(), out.sink(), error));
  CHECK_MSG(error.find("open already") != std::string::npos, error);
  CHECK(first.close() == 0);  // closed before its end: it ends as the dedicated server ends
  CHECK(out.has("done: "));
  CHECK_MSG(second.open({"--offline", "--root=" + root}, sample_game(), out.sink(), error), error);
  CHECK(second.close() == 0);
  // A process's own flags, and a flag the server does not know, are refused with what to do.
  HostedRun third;
  CHECK(!third.open({"--replay=x.log"}, sample_game(), out.sink(), error));
  CHECK_MSG(error.find("--replay") != std::string::npos, error);
  CHECK(!third.open({"--offline", "--colour=red"}, sample_game(), out.sink(), error));
  CHECK_MSG(error.find("--colour") != std::string::npos, error);
  CHECK(!third.running() && third.code() == 1);
  // The refusal let the process's one run go: another opens.
  CHECK_MSG(third.open({"--offline", "--root=" + root}, sample_game(), out.sink(), error), error);
  third.close();
  std::filesystem::remove_all(root);
}

TEST(a_hosted_run_plays_the_same_frames_as_the_server_driven_by_hand) {
  const std::string root = empty_root("ge_hosted_same");
  Printed out;
  std::string error;
  HostedRun run;
  CHECK_MSG(run.open({"--offline", "--root=" + root, "--seed=7"}, sample_game(), out.sink(), error),
            error);
  const Clock::time_point t0 = Clock::now();
  CHECK(run.step(after(t0, 2.0)));
  const int64_t frames = run.server()->frame;
  const uint64_t hosted = server_digest(*run.server());
  run.close();

  ServerConfig c;
  c.offline = true;
  c.map = "ring";
  c.seed = 7;
  Server s;
  CHECK_MSG(server_open(s, sample_game(), c, nullptr, nullptr, error), error);
  for (int64_t n = 0; n < frames; n++) server_frame(s);
  CHECK(server_digest(s) == hosted);
  server_close(s);
  std::filesystem::remove_all(root);
}

// `--keep`: what a server writes lands in that folder, none of it beside the game; without it, in
// the game's own folder.
TEST(what_a_server_writes_goes_in_the_folder_it_is_told_to_keep) {
  namespace fs = std::filesystem;
  for (const bool apart : {true, false}) {
    const fs::path root = empty_root("ge_hosted_keep");
    const fs::path keep = root / "se";
    const fs::path mine = (apart ? keep : root) / "base";
    std::vector<std::string> args{"--offline", "--root=" + root.string(), "+set", "sv_demo_master",
                                  "127.0.0.1:9"};
    if (apart) args.insert(args.begin(), "--keep=" + keep.string());
    Printed out;
    HostedRun run;
    std::string error;
    CHECK_MSG(run.open(args, sample_game(), out.sink(), error), error);
    const Clock::time_point t0 = Clock::now();
    CHECK(run.step(t0));
    CHECK(run.console("serverrecord kept"));
    CHECK(run.step(after(t0, 1.0)));
    CHECK(run.console("serverstop"));
    CHECK(run.console("quit"));
    CHECK(!run.step(after(t0, 2.0)));
    run.close();
    CHECK(fs::exists(mine / "demos" / "kept.ged"));
    CHECK(fs::exists(mine / "server.key") && fs::exists(mine / "demo-outbox"));
    if (apart) CHECK(fs::is_empty(root / "base"));
    fs::remove_all(root);
  }
}
