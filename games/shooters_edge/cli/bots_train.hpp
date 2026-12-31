// `secli bots train`: THE BOTS' NET TRAINED AGAIN ON NEW RECORDINGS, a store kept between runs so a
// daily job (cron) adds each day's games to what the net already learnt (docs/goals/M82.md § M82d;
// the rows client/demos/demo_rows.hpp, the trainer kits/shooterbots/train/botml_train.py, the net
// kits/shooterbots/net.hpp, sebot's `--net`, bot/brain/nets.hpp).
//
//   bots train <recording|folder>...   every recording named or found under a folder that the store
//       has not trained on yet is read into training rows (a client recording, its player's; or a
//       QuakeWorld server's own recording with its commands track, every player's: the formats
//       that keep players' commands; `--keys=<model>`: a multiview's players too, keys guessed,
//       bots_keys.hpp, a row at `--keys-least` sure), each map's rows kept in the store; then the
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
//                            the files already fetched from the web (item/name or the address, key)
// FROM THE INTERNET ARCHIVE: a word `archive:<item>` reads that item's .qwd and .ged files one at a
// time (cli/archive_source.hpp), each kept only in memory and its SHA-1 checked, so the disk holds
// the rows alone; `archive:<item>/<folder>` only that folder's (any depth, inside an archive in the
// item too). A web address (`https://...`) is a recording, a zip of them, or a page whose links
// to them are read the same way, one level deep. A local folder is read with all its subfolders.
// `--most=<n>` reads at most n new recordings in a run (a job a day takes the next n),
// `--proxy=<host:port>` names the web proxy (default the https_proxy setting). A recording's key is
// a hash of its bytes, so a file renamed or copied twice is read once.
//
// THE MAPS: the install's `maps/<name>.bsp` (`--fs_basedir_q1`); `--map-dirs=<dir,dir>` searches
// folders and subfolders for one it lacks: `<name>.bsp`, or any archive the engine reads named for
// it (`.pak`, `.pk3`, `.zip`, `.7z`, `.rar`, `.tar.gz`, `.bsp.gz` ...). A recording skipped for a
// missing map is not marked read, so a later run with the map finds it.
//
// WHAT IS READ: `--maps=<a,b>` keeps those maps' tracks, `--modes=<1on1,2on2,4on4,ffa>` those
// modes (`duel` 1on1, `team` any team size), told by `teamplay` and the players named in the first
// minute: with teams the most one team had (`4on4`); else one is `solo` (a run alone), two `1on1`,
// more `ffa`. `--games=<a,b>` keeps, `--skip-games=<a,b>` leaves out, the server's game folders
// (ctf, fortress, arena and bots' frogbots have teams or two players too; deathmatch runs `qw`,
// `team`, `kteams`); the folder is the store's last column (an older line has none: `--games`
// leaves it out of the old share, `--skip-games` lets it in). A recording left out is not marked
// trained, so other filters find it later. The old share is drawn again each day (`--seed`).
// `--no-train` writes the rows and the store's lines alone; the trainer is found beside the
// source tree (`--trainer`, `--python`) and its flags are passed on (`--epochs`, `--width`,
// `--depth`, `--device`).
// Each recording prints a line on stderr as it is read (its map, mode, rows and time, or why it was
// skipped or left out), so a long run shows where it is; the answer stays on stdout.
//
// ge:summary secli bots train: new recordings into the bots' training store, the net trained again
// ge:keywords secli bots-train bot-ml training-store trained-tsv rows rehearsal old-share cron
// ge:keywords daily-training genet gerows recordings maps modes behaviour-cloning internet-archive
// ge:keywords mvd multiview keys-model
// ge:skill agent-interface shooterbots bots
// ge:test tests/shooters_edge_cli_bots_train_test.cpp
#pragma once

#include <vector>

#include "cli/game/gamecli.hpp"

namespace shooters_edge::cli {

// The commands' rows and their flags, for the Spec.
std::vector<ge::gamecli::Command> bots_train_commands();
std::vector<ge::gamecli::CommandFlags> bots_train_flags();

}  // namespace shooters_edge::cli
