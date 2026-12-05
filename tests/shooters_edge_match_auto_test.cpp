// A match recorded on its own (games/shooters_edge/client/match_auto.hpp), as a match hosted here
// drives it: its start out of standby, the hold into the intermission, the recording kept under the
// match's name with its own extension, a match cut short kept for match_save, a recording by hand
// left alone.
//
// ge:summary Tests the match lifecycle every mode shares: start, hold, keep, cut short, by hand
// ge:keywords match_auto_record match_save hosted-match match-lifecycle temp-recording
// ge:skill net replay
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "check.hpp"
#include "console/console.hpp"
#include "shooters_edge/client/match_auto.hpp"
#include "temp_dir.hpp"

namespace cl = shooters_edge::client;
namespace fs = std::filesystem;

namespace {

struct Rig {
  ge::console::Console con;
  fs::path dir = fs::temp_directory_path() / "ge_match_auto_test";
  cl::MatchAuto m;
  cl::MatchCalls calls;
  std::ofstream file;
  int opened = 0, closed = 0;
  Rig() {
    ge::test::clear_dir(dir);
    cl::add_match_cvars(con);
    calls.extension = "geds";
    calls.open = [this](const fs::path& f, std::string&) {
      fs::create_directories(f.parent_path());
      file.open(f, std::ios::binary);
      file << "a match";
      opened++;
      return true;
    };
    calls.close = [this] {
      file.close();
      closed++;
    };
    calls.folder = [this] { return dir; };
    calls.name = [] { return std::string("duel_window_vs_bot"); };
  }
  ~Rig() { fs::remove_all(dir); }
  void frame(bool standby, bool intermission, double now, bool by_hand = false) {
    cl::MatchSignals s;
    s.in_game = true;
    s.level = 0;
    s.standby = standby;
    s.intermission = intermission;
    s.recording_by_hand = by_hand;
    cl::match_auto_frame(m, con, s, calls, now);
  }
};

}  // namespace

TEST(a_hosted_match_records_itself_from_its_start_to_its_scores) {
  Rig r;
  r.con.execute("match_auto_record 2; match_auto_logconsole 0");
  r.frame(true, false, 0);  // the lobby's warmup
  CHECK(!r.m.running);
  r.frame(false, false, 1);  // the match begins
  CHECK(r.m.running && r.m.recording && r.opened == 1);
  r.frame(false, true, 100);  // the intermission: held for its scores
  CHECK(r.m.running);
  r.frame(false, true, 100 + cl::kMatchEndHoldS + 0.1);
  CHECK(!r.m.running && r.closed == 1);
  CHECK(fs::exists(r.dir / "duel_window_vs_bot_000.geds"));
}

TEST(a_hosted_match_cut_short_waits_for_match_save) {
  Rig r;
  r.con.execute("match_auto_record 2; match_auto_logconsole 0");
  r.frame(true, false, 0);
  r.frame(false, false, 1);
  r.frame(true, false, 5);  // back to the warmup after 4 s: under match_auto_minlength
  CHECK(!r.m.running && r.m.waiting);
  CHECK(!fs::exists(r.dir / "duel_window_vs_bot_000.geds"));
  const std::vector<std::string> said = cl::match_auto_save(r.m);
  CHECK(!said.empty() && fs::exists(r.dir / "duel_window_vs_bot_000.geds"));
  CHECK(cl::match_auto_save(r.m).empty());  // nothing waits any more
}

TEST(a_recording_by_hand_is_left_alone) {
  Rig r;
  r.con.execute("match_auto_record 2; match_auto_logconsole 0");
  r.frame(true, false, 0, true);
  r.frame(false, false, 1, true);
  CHECK(r.opened == 0 && !r.m.recording);
}
