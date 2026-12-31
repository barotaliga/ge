// LAB `se-rtcw-interop`: do our clients play a match of Return to Castle Wolfenstein on a live
// server, over real UDP? A script's players join it, fight and leave, and what the server tells
// each is kept as text (labs/gen3_interop.hpp: the flags and what is told; gen3_play_script.hpp:
// the script's words). The game's own words are RtcwPlayGame (rtcw_play_game.hpp). The same script
// on the original's server and on ours, each kept with `--to=<file>`, shows where the two tell a
// player different things.
//
// - `--content` is the folder that holds main/: the maps our players foresee their steps on.
// - Without `--server` (the smoke run) it says "not run" with the commands a session runs.
//
// ge:summary Lab: our multiplayer clients on a live server of the game by a script, over UDP,
// ge:summary what each was told kept as text (else: not run)
// ge:keywords lab se-rtcw-interop rtcw interop protocol-60 existing-server udp script transcript
// ge:keywords live-server script-player prediction-misses not-run
// ge:skill net labs
// ge:test tests/rtcw_script_player_test.cpp
#include <string>
#include <utility>

#include "lab/lab.hpp"
#include "shooters_edge/games/rtcw/labs/rtcw_lab_files.hpp"
#include "shooters_edge/games/rtcw/labs/rtcw_play_game.hpp"
#include "shooters_edge/labs/gen3_interop.hpp"

namespace {

namespace content = ge::classic::content;
namespace gl = ge::lab;
namespace lb = shooters_edge::labs;

void not_run(gl::Lab& lab) {
  gl::LabTable steps{"what the lab runs (not run: no --server given)", {"step", "command"}, {}};
  steps.rows.push_back({"1. a server of the game beside the checkout",
                        "<server> +set dedicated 1 +set net_port 27961 +set g_warmup 0 +map "
                        "mp_beach (built outside the tree)"});
  steps.rows.push_back({"2. our clients play a script on it and keep what they were told",
                        "make lab LAB=se-rtcw-interop ARGS=\"--server=127.0.0.1:27961 "
                        "--content=<the folder that holds main/> --script=<file> "
                        "--to=/tmp/theirs.txt\""});
  steps.rows.push_back({"3. the same on our own server, and the two set side by side",
                        "sesv +set fs_basegame rtcw --port=27963 --map=mp_beach; "
                        "--server=127.0.0.1:27963 --to=/tmp/ours.txt; diff"});
  lab.table(steps);
  lab.metric("interop.run", 0, "bool");
  lab.note("se-rtcw-interop: not run. Give --server=<host:port> of a live server.");
}

void run(gl::Lab& lab) {
  if (lab.arg("server").empty()) return not_run(lab);
  content::SearchPath files;  // outlives the script
  lb::RtcwPlayMaps maps;
  if (const std::string root = lab.arg("content"); !root.empty()) {
    std::string error;
    if (!lb::rtcw_lab_files(root, true, files, error)) {
      lab.fail("se-rtcw-interop: " + error, "next: point --content at the folder that holds main/");
      return;
    }
    maps.files = content::file_reader(files);
  }
  lb::play_on_server<lb::RtcwPlayGame>(lab, "se-rtcw-interop", 27960, std::move(maps));
}

const gl::LabSpec kSpec{
    "se-rtcw-interop",
    gl::LabKind::drive,
    "game:shooters_edge",
    "games/shooters_edge/games/rtcw/net (Return to Castle Wolfenstein's client end of a match) on "
    "a "
    "live server over UDP",
    "net",
    "Do our multiplayer clients reach the game on a live server, and does it take what they do? "
    "(--server=<host:port>; without it: not run.)",
    lb::interop_flags(
        {{"content", "", "the folder that holds main/, for the steps our players foresee"}}),
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
