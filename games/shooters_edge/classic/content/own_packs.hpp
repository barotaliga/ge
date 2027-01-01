// A PACK OF PICTURES, SOUNDS OR MODELS SOMEONE MADE, LOOKED THROUGH, PUT IN A GAME AND TAKEN OUT.
//
// `check_pack` reads a source as it was downloaded (an archive, with the archives in its top
// folder; a folder; or one picture) and says where each of its files would go in the game, which of
// them stand for something the game has, and what stays out and why. It writes nothing, runs
// nothing and trusts nothing of the source: a name that leads out of the folder, a file larger than
// a game file ever is, a damaged or encrypted entry and every program are left out. A source that
// is a mod (it carries a game's programs) is refused whole: a mod is a folder of its own beside the
// game's.
//
// `install_pack` writes what was taken as at most two archives of the series' own making under the
// folder where the player's files for that game are kept (`<keeps>/<base folder>`, game_homes.hpp),
// never one of the game's own files and never over a file that is there:
//   textures/<name>.pk3   the pictures a texture pack may hold (own_pictures.hpp)
//   zz-<name>.pk3         the rest (sounds, skies, models, crosshairs), a pack mounted over the
//   game's
// and notes both with their sizes in `files-added.txt` there, which is all that `remove_pack` takes
// away: a file changed since is left and named.
//
// ge:summary A downloaded pack checked against a game, installed as its own archives, and removed
// ge:keywords own-packs check_pack install_pack remove_pack files-added texture-pack charset hud
// ge:keywords unsafe-names path-traversal untrusted-archive zip-writer uninstall community-pack
// ge:skill classic vfs
// ge:test tests/classic_content_own_packs_test.cpp
#pragma once

#include <cstdint>
#include <filesystem>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/known_pictures.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "vfs/search.hpp"

namespace ge::classic::content {

// The size of the picture `bytes` hold, off its header (`ending`: .png, .tga, .jpg, .jpeg); false
// when it is not what its ending says.
bool picture_size(std::span<const uint8_t> bytes, std::string_view ending, int* w, int* h);

struct PackAsk {
  std::string source;    // the archive, folder or picture on disk
  std::string from;      // only what lies in this folder of it
  bool letters = false;  // `charset` is the game's letters
  std::string charset;   // that picture's name in the source; "" the only one there
  std::string as;        // one file: the place it goes, its ending optional
};

// What a file is made into as it is put in: the games' sounds are .wav, their kept music .flac.
enum class PackTurn : uint8_t { as_it_is, wav, flac };

struct PackEntry {
  std::string from;  // its name in the source
  std::string to;    // its place in the game's files
  vfs::FileRef file;
  bool picture = false;  // goes in a texture pack
  bool known = false;    // stands for something the game has, or is a kind that stands alone
  int width = 0, height = 0;
  PackTurn turn = PackTurn::as_it_is;
  bool music = false;  // a disc's track: a loose file in music/, where the player is asked for it
};
struct LeftOut {
  std::string from, why;
};

struct PackCheck {
  vfs::SearchPath source;
  std::vector<PackEntry> take;
  std::vector<LeftOut> left;
  std::vector<std::string> read_first;  // what the maker wrote: a readme, a licence
  std::vector<std::string> configs;     // settings files, never installed
  std::vector<LeftOut> minds;           // taken, and what will look or sound wrong all the same
  std::vector<LeftOut> clashes;       // two of its files for one place: the one left out, the place
  std::vector<std::string> skies;     // sky boxes, all six sides there, by the name they go under
  std::vector<std::string> charsets;  // pictures that look like letters under other names
  std::map<std::string, size_t> maps;  // how many are for one map of the game's alone
  size_t known = 0;                    // of `take`
  uint64_t bytes = 0;
};

// False with the reason when nothing of the source can be used.
bool check_pack(const SearchPath& files, const Profile& content, const PackAsk& ask, PackCheck* out,
                std::string* error);

struct AddedPack {
  std::string name;
  std::string source;  // the file it came from, its name alone
  struct File {
    std::string path;  // under the keeping folder
    uint64_t size = 0;
  };
  std::vector<File> files;
};

// A name `install_pack` takes: lower-case letters, digits, '-' and '_' of `text`, never empty.
std::string pack_name(std::string_view text);
// Writes what `check` took under `keeps`. False with the reason, and nothing left behind.
bool install_pack(const PackCheck& check, const std::filesystem::path& keeps,
                  const std::string& name, const std::string& source, AddedPack* out,
                  std::string* error);
std::vector<AddedPack> added_packs(const std::filesystem::path& keeps);
// Takes the pack `name` away; `kept` names a file of it that was changed since and stays.
bool remove_pack(const std::filesystem::path& keeps, const std::string& name,
                 std::vector<std::string>* kept, std::string* error);

}  // namespace ge::classic::content
