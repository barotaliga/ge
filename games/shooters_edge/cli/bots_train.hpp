// `secli bots train`: THE BOTS' NET TRAINED AGAIN ON NEW RECORDINGS, a store kept between runs so a
// daily job (cron) adds each day's games to what the net already learnt (docs/goals/M82.md § M82d;
// the rows client/demo_rows.hpp, the trainer kits/shooterbots/train/botml_train.py, the net
// kits/shooterbots/net.hpp, the server's `sv_botnet` bots/bot_net.hpp).
//
//   bots train <recording|folder>...   every recording named or found under a folder that the store
//       has not trained on yet is read into training rows (a client recording, its player's; or a
//       QuakeWorld server's own recording with its commands track, every player's: the formats
//       that keep players' commands), each map's rows kept in the store; then the
//       trainer goes on from the store's last net (of this view; `--fresh` starts from nothing)
//       over all of the new rows and a share of the old (`--old`, default 0.2: rehearsal, so the
//       net does not forget older games) and writes the net. Going on is what makes the share
//       enough: measured on unseen recordings, a net trained from nothing on a day's new rows and
//       the share is worse than the day before's, and one gone on from it is as good as one
//       trained on everything, in an eighth of the time.
//
// THE STORE (`--store`, default `bottrain`):
//   trained.tsv              a line a recording's map trained on: key, map, mode, rows, the day
//                            it was added, the file it was read from
//   rows/v<view>/<map>/<key>.gerows   its rows, written by the view of that version; a store whose
//                            view moved re-reads a sampled recording from its file when it is still
//                            there (the line is kept either way)
//   nets/<when>.genet        every net trained, and `bot.genet` (or `--out`) the last
//   nets.tsv                 a line a net: when, the file, the view, rows, recordings new and old
//   pending.tsv / archive.tsv  read but not yet trained (moved to trained.tsv by the training);
//                            the archive's files already fetched (item/name, key)
// FROM THE INTERNET ARCHIVE: a word `archive:<item>` reads that item's .qwd and .ged files one at a
// time (cli/archive_source.hpp), each kept only in memory and its SHA-1 checked, so the disk holds
// the rows alone; `archive:<item>/<folder>` only that folder's (any depth, inside an archive in the
// item too). A local folder is read with all its subfolders. `--most=<n>` reads at most n new
// recordings in a run (a job a day takes the next n), `--proxy=<host:port>` names the web proxy
// (default the https_proxy setting). A recording's key is a hash of its bytes, so a file renamed or
// copied twice is read once.
//
// THE MAPS come from the game's install (`--fs_basedir_q1`, or the install the game is set up
// with): its search path's `maps/<name>.bsp`. `--map-dirs=<dir,dir>` names folders (searched with
// their subfolders) for a map the install lacks: `<name>.bsp`, or an archive or packing of any
// kind the engine reads named for it (`.pak`, `.pk3`, `.zip`, `.7z`, `.rar`, `.lzh`, `.tar.gz`,
// `.bsp.gz` ...) holding `maps/<name>.bsp` (or the .bsp anywhere in it): a collection of maps as
// it was downloaded. A
// recording skipped for a missing map is not marked read, so a later run with the map finds it.
//
// What is read: `--maps=<a,b>` keeps those maps' tracks, `--modes=<1on1,2on2,4on4,ffa>` those
// modes' recordings (`duel` is 1on1, `team` any team size). A recording's mode is told by the
// server's `teamplay` and the players named in its first minute: with teams, the most one team had
// (`4on4`); without, one is `solo` (a trick or a run alone), two `1on1`, more `ffa`. `--games=<a,b>` keeps the recordings
// whose server ran one of those game folders and `--skip-games=<a,b>` leaves those out: other
// games than deathmatch have teams or two players too (`ctf`, `fortress`, `arena`, and bots'
// recordings such as `frogbots`), while deathmatch servers mostly run `qw`, `team` or `kteams`.
// The folder is kept as the store's last column; a line from before it was kept has none, so
// `--games` leaves it out of the old share and `--skip-games` lets it in. A recording left out by them is not marked
// trained, so a later run with other filters still finds it. The old share is drawn again each day
// (`--seed`, default the day's number).
// `--no-train` writes the rows and the store's lines alone; the trainer is found beside the
// source tree (`--trainer` names it, `--python` the interpreter) and its own flags are passed on
// (`--epochs`, `--width`, `--depth`, `--device`).
// Each recording prints a line on stderr as it is read (its map, mode, rows and time, or why it was
// skipped or left out), so a long run shows where it is; the answer stays on stdout.
//
// ge:summary secli bots train: new recordings into the bots' training store, the net trained again
// ge:keywords secli bots-train bot-ml training-store trained-tsv rows rehearsal old-share cron
// ge:keywords daily-training genet gerows recordings maps modes behaviour-cloning internet-archive
// ge:skill agent-interface shooterbots bots
// ge:test tests/shooters_edge_cli_bots_train_test.cpp
#pragma once

#include <vector>

#include "gamecli/gamecli.hpp"

namespace shooters_edge::cli {

// The commands' rows and their flags, for the Spec.
std::vector<ge::gamecli::Command> bots_train_commands();
std::vector<ge::gamecli::CommandFlags> bots_train_flags();

}  // namespace shooters_edge::cli
