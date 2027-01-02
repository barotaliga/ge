// THE WINDOW'S COMMAND LINE: the flags `se` takes (`-game <folder>` a mod's folder over the game
// played, as each classic game names one), read into `Args`. The game played and its install are
// settings (`+set fs_basegame q2`, `+set fs_basedir_q2 <folder>`: client/content/installs.hpp). The
// flags are read wherever they stand; a `+` word starts a console line that runs to the next flag
// or `+`, so
// `+vid_classic 0 -timedemo demo1` is a look and a benchmark, and the first line needs no `+`
// (`coopgame 2 expert`). A word that reads as a flag (`-x`,
// `--x`: a dash and a letter; `-1` is a word) and is not one of the flags is refused, with the
// console line it followed named, rather than taken as one of that line's words; `-benchmark`
// names its new name, `-timedemo`.
//
// ge:summary The shooters_edge window's command line: its flags read anywhere, unknown ones refused
// ge:keywords command-line args parse flags plus-commands console-line unknown-flag expand_home
// ge:keywords size_named flag_like timedemo benchmark-renamed mod-folder
// ge:skill shooter
// ge:test tests/shooters_edge_args_test.cpp
#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "console/manual.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/profiles/game_profile.hpp"

namespace shooters_edge::client {

struct Args {
  // The install opened (client/content/game_folder.hpp's `choose_folder`, from `fs_basedir_<id>`).
  std::string basedir = ".";
  // The game folder played over the install (`-game <folder>`; else the profile's own).
  std::string game{profiles::content_of(profiles::home_game()).base_dir};
  bool game_set = false;           // `-game` given on the command line (not the default)
  std::vector<std::string> added;  // archives over the game's (`-file <archive>...`), the last wins
  // Set by `choose_folder` when the game `fs_basegame` names (`profile`) has no install set that
  // still checks: the window asks for the folder it is installed in and checks it is that game.
  bool ask_install = false;
  // The content profile the install is (shooters_edge/classic/content/profile.hpp's `kProfiles` row
  // id), found by its folders (client/content/game_folder.hpp's `install_of`); the home game's
  // (profiles/game_profile.hpp's `home_game`) until one is found.
  std::string profile{profiles::home_game().id};
  std::string progs;             // a mod's progs file ("": the baseline mod)
  std::string models;            // the held weapons' folder ("": the tree's)
  std::string timedemo;          // a demo to benchmark, then quit ("": none)
  std::string demovideo, video;  // a demo to turn into the video file `video`, then quit
  std::string mapstill;          // a map to draw into the picture `video`, then quit
  // A demo, or a folder of them, to make pictures of its matches' scores from, then quit; the
  // folder they go in ("": beside each demo), and whether those there already are made again.
  std::string demopictures, out, format = "jpeg";
  bool again = false;
  bool embed = false;  // the pictures go inside the recordings (demo_own_pictures.hpp)
  double fps = 30, seconds = 0;
  double from = 0, to = -1;  // -demovideo's clip on the demo's timeline, s (to < 0: the end)
  int highlight = 0;         // -demovideo's clip: the tracked player's Nth highlight
  bool autotrack = false;    // -demovideo of a multiview recording: follow the hottest player
  long beside = 0;           // -demovideo for the window that is this process (video_save.hpp)
  int gif_width = 480;       // -demovideo to a .gif: its width in pixels
  std::string codec = "auto";
  std::string playdemo;                    // a demo to play at its own pace ("": none)
  std::vector<std::string> playdemo_with;  // and more players' demos of its match, each `-playdemo`
  std::string tv;        // a live broadcast to watch, its TV node's host:port ("": none)
  long frames = 0;       // 0: until quit
  bool hidden = false;   // -hidden: the window never shown (a run that takes screenshots)
  bool recipes = false;  // -recipes: a recipe's commands (docs/console.md § Recipes)
  // -commands <file>: console lines another program appends there, run as typed
  // (console/commands_file.hpp; the player's CLI's `host send`)
  std::string commands;
  bool help = false;  // -h, -help, --help: the usage printed, nothing started
  int width = 1280, height = 720;
  // Whether --fps, --codec and --size (--resolution) were given: -demovideo takes video.cfg's
  // demo_video_fps, demo_video_codec and demo_video_size for those that were not (video_cfg.hpp).
  bool fps_given = false, codec_given = false, size_given = false;
  std::string manual;  // -manual <file>: the reference manual's source written there, then quit
  // -report <file>: the start made, the file's console lines run (`cfg_report`), then quit with no
  // window opened and no config saved (client/window/settings_report.hpp)
  std::string report;
  std::vector<std::string> plus;  // the command line from the first `+` word on
};

// THE FLAGS, as data: `parse` refuses a flag-like word no row names, so a flag added to `parse`
// without its row here is refused (its test fails), and the reference manual and the usage line
// list every one. `name` as typed ("-game", or "--fps=" for the ones whose value follows an
// `=`); a single-dash name is taken with two dashes too; `also` another spelling of it.
struct Flag {
  std::string_view name, arg, help, also = {};
};
inline constexpr Flag kFlags[] = {
    {"-game", "<folder>", "Play a mod: its folder over the game's own.", "--game="},
    {"-file", "<archive>...", "Put these archives over the game's own, the last one winning."},
    {"-progs", "<file>", "Run a mod's progs file in place of the game's own rules."},
    {"-models", "<dir>", "Take the held weapons from this folder."},
    {"-timedemo", "<demo>", "Play a demo as fast as it draws, print the frame rates, then quit."},
    {"-playdemo", "<demo>",
     "Play a demo at its own pace; given again, more players' demos of its match, joined to it."},
    {"-demovideo", "<demo> <file>",
     "Turn a demo into a video or a GIF with no window, then quit (with --fps, --size, --from, "
     "--to, --highlight, --gif-width, --codec and --seconds)."},
    {"-autotrack", "", "In -demovideo of a multiview demo, follow the player where the action is."},
    {"-mapstill", "<map> <file>",
     "Write a picture of a map from its intermission view with no window, then quit (with "
     "--size)."},
    {"-demopictures", "<demo|folder>",
     "Make a picture of every match in a demo, or in every demo in a folder and its sub-folders: "
     "the map's intermission view with the final scores over it (with --out, --format, --size, "
     "1280x1024 unless given, and -again). Then quit."},
    {"-again", "", "In -demopictures, make the pictures that are there already anew."},
    {"-embed", "",
     "In -demopictures, put small pictures of the final scores and of the best moments inside each "
     ".ged and .geds, not beside it."},
    {"--out=", "<folder>", "Put the pictures here, not beside each demo (-demopictures)."},
    {"--format=", "<jpeg|png>", "The pictures' format, jpeg unless given (-demopictures)."},
    {"-tv", "<host:port>", "Watch a live broadcast from a TV node."},
    {"-hidden", "", "Never show the window (a run that only takes screenshots)."},
    {"-recipes", "",
     "Give the console a recipe's commands (sleep, menu_press, menu_select, menu_list, entlist, "
     "enthide, entshow), for a script that drives the window."},
    {"-commands", "<file>",
     "Run each console line another program adds to this file, as if typed (the player's CLI "
     "changes a setting this way)."},
    {"-manual", "<file>",
     "Write every setting, command and flag of every game for the reference manual, then quit."},
    {"-report", "<file>",
     "Read the settings as a start does, run this file's console lines on them, then quit: no "
     "window, nothing saved (the player's CLI asks this way)."},
    {"--frames=", "N", "Quit after drawing this many frames."},
    {"--size=", "<WxH|720p|1080p|1440p|4k|upright>", "The window's or the video's size.",
     "--resolution="},
    {"--fps=", "N", "The video's frames a second (-demovideo)."},
    {"--seconds=", "S", "The video's length in seconds (-demovideo)."},
    {"--from=", "m:ss", "Start the video here on the demo's clock (-demovideo)."},
    {"--to=", "m:ss", "End the video here on the demo's clock (-demovideo)."},
    {"--highlight=", "N", "Make the video of the tracked player's Nth highlight (-demovideo)."},
    {"--gif-width=", "N", "A GIF's width in pixels (-demovideo)."},
    {"--codec=", "<codec>", "The video's codec (-demovideo)."},
    {"--beside=", "<process>",
     "Make the video for the game's window that is this process: named by itself, at the lowest "
     "priority, ended with it (-demovideo; the game's own)."},
};
// Whether `word` is one of kFlags.
bool known_flag(std::string_view word);

// Whether the window is one a player sits at: no run that measures, records, writes and quits
// (`-timedemo`, `-playdemo`, `-demovideo`, `-demopictures`, `-manual`, `-report`, `--frames`,
// `-hidden`).
bool played_live(const Args& a);
// The flags for the reference manual (play/session_flags.hpp's -config and -logfile first).
std::vector<ge::console::FlagDoc> flag_docs();
// One line naming every flag, for a refused command line.
std::string usage();
// `--help`: the usage and every flag, one a line, on the terminal; 0, the exit code.
int print_help();

// `~` or `~/...` as the home folder (a shell leaves a quoted one as it is).
std::string expand_home(const std::string& p);
// A size as `WxH` (`1920x1080`) or a name: 480p, 720p, 1080p, 1440p, 4k (2160p). False for
// anything else, or a side under 16 or over 8192.
bool size_named(std::string_view v, int& w, int& h);
// A word that reads as a flag: `-x` or `--x` with a letter after the dashes.
bool flag_like(std::string_view w);
// The command line into `a`. False with `why` (the word refused and the next step) on a flag it
// does not know, wherever it stands, or a bare word before any `+`.
bool parse(int argc, char** argv, Args& a, std::string& why);

}  // namespace shooters_edge::client
