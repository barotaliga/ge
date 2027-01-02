// A CLASSIC GAME TAKEN IN: the files a game needs COPIED out of wherever the player points (an
// installed game's folder, a store's install, a mounted disc or USB stick, or a disc image) into
// the game's own data folder, which the game then plays from; the source is never played from,
// written to or needed again.
//
//     <data>/<profile id>/<base folder>/pak0.pak ...   (e.g. data/classic/id1/pak0.pak, pak1.pak)
//     <data>/<profile id>/<multiplayer folder>/...      (when the source has one)
//     <data>/<profile id>/music/track02.flac ...        (soundtrack.hpp: one layout for every
//     source)
//
// **Where it looks** (`open_tree`): a folder is walked (six levels deep); a disc image (`.iso`, a
// `.cue` with its `.bin`, a `.bin` or `.img` alone: engine/vfs/disc.hpp) is read in place, its
// audio tracks kept as tracks. An installer's LHA archive (`resource.1` and the like, as
// Quake's disc ships the game) is opened and its files joined to the tree under the archive's
// folder.
//
// **Which game** (`find_game`): the first content profile whose base folder with its first pack
// (or the content zip standing in for it) is in the tree, at any depth (a disc keeps it under an
// install folder); the shallowest wins.
//
// **Release archives** and **mission packs**: below, at `open_tree` and `find_packs`.
//
// **What is copied**: only what the game and its official mission packs need: the numbered packs
// (`pak0.pak` ..., `pak0.pk3` ..., those by a game's other stems,
// `Profile::more_stems`, and those its releases name without a number, profile.hpp `game_pack`) at
// the top of the base, multiplayer and pack folders, and the folders a release ships loose
// (`video`, `players`, `skins`), and the loose files the game's row names
// (`Profile::loose_files`); never a client's or a mod's folder,
// another archive, programs, saves, configs, demos or loose maps. The words-by-key table
// (`localization/loc_english.txt`) is taken out of the release's `*.kpf` beside the base folder
// and kept loose in it. A file already there with the same size and SHA-256 is left alone; one
// that differs is replaced (each through a file of its own, put_file.hpp).
//
// **Taken in once** (`<data>/<profile id>/taken.txt`, or `taken-<pack folders>.txt` for a source
// of packs alone, beside it): a finished take-in writes the source's
// fingerprint (where it is, and every file's path, size and last write time; a disc image's own
// size and time) and each file it put in place with its size. Pointing at the same source again
// (a second launch pointed at it) only lists it: when the fingerprint is the same and every file
// is still there at its size, nothing is read, hashed, copied or decoded
// (`ImportReport::unchanged`). A source that changed, or a copy that lost a file, is taken in again
// as above. A taken file written before mission packs were known
// (its first line other than `taken 3`) never counts: that source is taken in again, its packs
// with it. Neither does one whose list of a game's other stems (its `stems` line) or
// of its loose files (its `loose` line) or of its packs without a number (its `named` line) is not
// today's.
//
// **The music** (`import_game`'s `music`): the disc image's audio tracks (disc track N is track N);
// music files found anywhere in the tree (any folder named `music`, `cdtracks` or `soundtrack`, or
// a pack's `music/` entries), numbered by `track_numbers`; each kept by the soundtrack store.
//
// **A store's installs** (`store_folders`): the stores' library folders on this machine (each
// store's default `steamapps/common` and the libraries `libraryfolders.vdf` adds), and the mounted
// volumes (`/Volumes` on a Mac, `/media/<user>` and `/run/media/<user>` on Linux, drive letters on
// Windows), the folders the games page offers to take a game in from.
//
// ge:summary Copies a classic game out of a folder, mounted disc or disc image into its data folder
// ge:keywords import copy install data-folder iso cue bin disc image mounted volume usb cd steam
// ge:keywords gog store-install libraryfolders find_game open_tree import_game store_folders
// ge:keywords resource lha installer soundtrack music kpf localization loc_english mission-pack
// ge:keywords find_packs add-on expansion release-zip 7z mdf patch movies video only-needed
// ge:skill classic vfs shooter
// ge:test tests/classic_content_import_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/classic/content/put_file.hpp"
#include "shooters_edge/classic/content/soundtrack.hpp"
#include "vfs/disc.hpp"

namespace ge::classic::content {

// One file of a source, read on demand.
struct TreeFile {
  std::string path;  // '/' separated from the source's top
  uint64_t size = 0;
  int64_t stamp = 0;  // its last write time on disk (the clock's ticks); 0 inside an image
  // Its bytes, read whole; `told` as they come (from a folder or a disc image).
  std::function<bool(std::vector<uint8_t>*, std::string*, const BytesTold&)> reader;
  bool read(std::vector<uint8_t>* out, std::string* error, const BytesTold& told = {}) const {
    return reader(out, error, told);
  }
};

struct Tree {
  std::string source;       // what the player pointed at
  std::string image_stamp;  // a disc image's size and last write time; empty for a folder
  std::vector<TreeFile> files;
  std::shared_ptr<vfs::Disc> disc;  // a disc image's, for its audio tracks; null otherwise
  std::string unpacked;  // the disc image a 7z held, unpacked on disk for the take-in; "" none
};

// The source at `path` (a folder, a disc image, a release zip, or a 7z of a disc image, which is
// unpacked into the folder `scratch`) listed; false with the reason and the next step.
bool open_tree(const std::string& path, Tree* out, std::string* error,
               const std::string& scratch = "");

// The game the tree holds: its content profile and the folder above its base folder ("" the top);
// null when none.
const classic::content::Profile* find_game(const Tree& tree, std::string* prefix);

// Which mission pack, of which game, a first pack of `size` bytes with SHA-256 `sha256` is; null
// when none (`classic::content::known_pack` by default).
using PackIdentifier = std::function<const classic::content::MissionPack*(
    uint64_t size, std::string_view sha256, const classic::content::Profile** game)>;

// A mission pack found in a tree.
struct FoundPack {
  const classic::content::Profile* game = nullptr;
  const classic::content::MissionPack* pack = nullptr;
  std::string root;       // its own folder, lower case with '/' at the end ("" the tree's top)
  std::string pack_file;  // its first pack's path when it lies under another folder's name
  std::string loose;      // another folder named after it whose content folders go with it
  std::string patch;      // a `patch/<base folder>/` folder whose content folders go to the base
  bool named = false;     // found by its folder's name (`root`), not by its digest alone
};

// **Release archives**: a release `.zip` (an install zipped, as an archive keeps a game) is read
// whole into memory and its entries taken as the tree; a `.7z` holding one disc image (`.mdf`,
// `.iso`, `.img` or `.bin`) has it unpacked into `<data>/.unpacking/`, read as a disc image above,
// and removed when the take-in ends (a 7z is unpacked again on each take-in, unchanged or not).
//
// **Mission packs** (`find_packs`): a game's official add-ons
// (shooters_edge/classic/content/profile.hpp's `MissionPack`) are found beside its base folder or
// alone, and copied into
// `<data>/<profile id>/<pack folder>/` beside the base folder, where the game plays them over it:
// - by name: a `pak0.pak` in a folder named after one of the game's packs (`hipnotic` beside
//   `id1`), its archives and content folders copied like the base folder's; a name two games' packs
//   share is told by the base folder beside it, then by the pack's SHA-256, then by the one game
//   with a pack of that name; the folder pointed at is the pack's own when the tree's top holds it;
// - by digest: a `pak0.pak` in any other folder (a disc's `Data/all/`) whose size and SHA-256 are
//   a known pack's, with the content folders of the shallowest folder named after the pack (its
//   movies, `Data/max/<pack>/video`) and of a `patch/<base folder>/` folder (players' models of
//   the pack's guns), the latter into the base folder.
// A source of packs alone (a pack's disc) is taken in the same way and says that the base game
// must be taken in too (`ImportReport::base` false); its disc's audio tracks are that pack's
// music, kept in `<data>/<profile id>/<pack folder>/music/`. Only the base game's own source
// reads its music files and its packs' music.
//
// The mission packs in the tree, of `game` when it is not null (as above).
std::vector<FoundPack> find_packs(const Tree& tree, const classic::content::Profile* game,
                                  const PackIdentifier& identify);

struct ImportReport {
  const classic::content::Profile* game = nullptr;
  std::string game_dir;             // <data>/<profile id>: the install the game opens
  std::vector<std::string> copied;  // written, relative to game_dir
  std::vector<std::string> same;    // already there, unchanged
  std::vector<StoredTrack> tracks;  // the music kept (soundtrack.hpp)
  std::vector<std::string> notes;   // what was found and left (a track that did not decode ...)
  std::vector<const classic::content::MissionPack*> packs;  // the mission packs taken in with it
  bool base = true;          // the source held the base game itself, not only its packs
  std::string music_folder;  // the tracks' folder under game_dir: "" the game's, else a pack's
  // The source was taken in before and has not changed since (`taken.txt` below): nothing was
  // read, copied or decoded, and `copied`, `same` and `tracks` are empty.
  bool unchanged = false;
};

struct ImportOptions {
  bool music = true;
  // Called before each file and track ("copying id1/pak0.pak"), for a progress line.
  std::function<void(const std::string&)> progress;
  // Only a source taken in before and unchanged since is opened (nothing read or copied); any
  // other is refused, for a caller that copies it later where it can show the copy going.
  bool taken_only = false;
  // Called as the take-in goes, for a progress bar: what it is doing in the player's words
  // ("Copying Quake", "Taking Quake's music") and the share of it done, 0 to 1: the files by their
  // bytes, told while each goes (every size is known before the first is copied), the music by its
  // tracks.
  std::function<void(const std::string& what, double share)> share;
  // Tells a first pack under another folder's name by its digest (a test's fixtures); empty: the
  // content profiles' own mission packs.
  PackIdentifier identify;
  // Which games are taken in; empty: every content row's. A source holding another game is
  // refused naming it before anything is copied (a game whose files are known before the caller
  // can play it).
  std::function<bool(const classic::content::Profile&)> takes;
  // The folder a game is copied into; empty: `<data_root>/<profile id>`. A game that cannot be
  // taken in now answers "" with the player's words for why in `*why` (its folder's drive is out).
  std::function<std::string(const classic::content::Profile&, std::string* why)> place;
  // Fills the tree taken in, for a game whose files lie under other names or in several places
  // (find_games.hpp's `import_found`); empty: `open_tree` of the source.
  std::function<bool(Tree*, std::string* error)> open;
};

// The game in the source at `from` copied into `<data_root>/<profile id>/`; false with what failed
// and the next step (no game found, a folder that cannot be written).
bool import_game(const std::string& from, const std::string& data_root, ImportReport* out,
                 std::string* error, const ImportOptions& opts = {});

// THE FILES OF A GAME TAKEN IN BEFORE its row named them (its loose files, its packs without a
// number): a game plays from its copy, so its
// source is not pointed at again. When the taken file of the copy at `game_dir`
// (`<data>/<profile id>`) lists others than today's and the folder it was taken from is
// still there, those files alone are copied out of it, and the taken file says so: the next call
// reads only that file. The files copied, relative to `game_dir`; none when there is nothing to do,
// the source is gone (asked again next time) or was not a folder.
// `game`: whose copy it is; null: the game the folder is named after (`<data>/<profile id>`).
std::vector<std::string> take_missed_files(const std::string& game_dir,
                                           const classic::content::Profile* game = nullptr);

// The folders on this machine a game may be taken in from: the stores' libraries and the mounted
// volumes (those that exist).
std::vector<std::string> store_folders();

// A mission pack found on this machine and not yet in the data folder: offered to the player.
struct Offer {
  std::string source;  // what to take in: the install holding it, its own folder, or the volume
  const classic::content::Profile* game = nullptr;
  const classic::content::MissionPack* pack = nullptr;
};

// THE PACKS OFFERED WITHOUT BEING ASKED (`find_offers`): under each of `roots` (`store_folders`),
// four folders deep and at most `kOfferFolders` folders in all, a folder named after a pack
// holding its first pack (offered with the install above it when the base folder is beside it,
// else alone), or a first pack of a known pack's size under any other name (a pack's disc, offered
// as the folder under the root that holds it; its digest is read only when taken in). A pack
// already in `<data_root>/<id>/<pack folder>/` is not offered; each pack once, the first found.
// The folders games were taken in from (their taken files' `source`) are looked in too, so a pack
// beside a game taken in before packs were known is offered. A disc image (.iso, .cue, .bin,
// .img, .mdf) or a .zip of at least `kOfferImageBytes`, at most `kOfferImages` of them, is listed
// by seeks (never read whole) and offered as itself when it holds a first pack of a known pack's
// size or one in a folder named after a pack (another game's base folder beside it and not its
// own: not that game's pack). A 7z is not looked in: its listing needs the whole archive.
inline constexpr int kOfferFolders = 4000;
inline constexpr int kOfferImages = 64;
inline constexpr uint64_t kOfferImageBytes = uint64_t(1) << 20;
// `place`: where a game's copy is, when not `<data_root>/<id>` (`ImportOptions::place`).
std::vector<Offer> find_offers(
    const std::vector<std::string>& roots, const std::string& data_root,
    const std::function<std::string(const classic::content::Profile&)>& place = {});

}  // namespace ge::classic::content
