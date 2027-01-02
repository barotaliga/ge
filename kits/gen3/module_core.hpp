// WHAT EVERY HOSTED MODULE OF THIS GENERATION SHARES: a mod's compiled rules, its client game and
// its menus each run on the compiled-module VM (quakec/qvm.hpp), and each asks its host for the
// same few things by different call numbers. The answers live here once; each game's host keeps a
// table of calls that points its own numbers at them.
//
// - **Settings**: a module registers a setting with a fallback value and a record in its memory
//   (handle, change count, the value as a float, a whole number and text); a name the host's
//   console already has is that setting, an unknown one is created. A refresh rewrites the record
//   when the value has changed since the module last saw it.
// - **Files**: read whole through the host's reader, written only under the host's folder by a
//   path that stays inside it, a folder's names listed by the host's lister; handles from 1.
// - **The words** the module was handed (a console line, a server command), by index.
// - **Script sources**: a mod's menu files and HUD scripts read a token at a time through the
//   game's preprocessor (gen3/script_reader.hpp), with defines added for every source.
// - **The map's entity text** a token at a time; **the date** as the module's broken-down record.
// - **Memory and arithmetic**: fill, copy, a text into a buffer, the trigonometry, roots, floor
//   and ceiling, on the VM's 32-bit floats.
//
// ge:summary What every hosted module shares: settings, files, words, sources, the date
// ge:keywords module-core modulecore modhost module-settings module-files entity-token
// ge:keywords tell-date shared-calls hosted-module cgame qagame ui script-source load_source
// ge:keywords read_source_token pc-token global-define menu-files team-arena
// ge:skill gen3 quakec
// ge:test tests/shooters_edge_q3_cgame_host_test.cpp
#pragma once

#include <cstdint>
#include <cstring>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "gen3/script_reader.hpp"
#include "quakec/qvm.hpp"
#include "shooter/vec.hpp"

namespace ge::console {
class Cvars;
}

namespace ge::gen3 {

namespace sh = ge::shooter;

// What the host lends a module: its console settings, a reader of the game's files (false when
// there is no such file) and the folder the module may write under (empty: it writes nothing).
struct ModHost {
  ge::console::Cvars* cvars = nullptr;
  std::function<bool(std::string_view path, std::string& bytes)> read;
  std::string folder;
  // The files right in a folder of the game whose names end `ext` (any case), each by its name in
  // the folder, in name order; none when not set.
  std::function<std::vector<std::string>(std::string_view dir, std::string_view ext)> list;
  int32_t date_seconds = 0;  // the wall clock the module is told, in seconds since 1970
  // A game module's own bots: the slot a new one sits in, taken on the host's side too (-1: none
  // free; unset: no bot may sit), and a bot's slot given back.
  std::function<int32_t()> seat_bot;
  std::function<void(int32_t slot)> free_bot;
};

namespace hosted {

struct Setting {
  std::string name;
  std::string seen;  // the value the module's record was last written with
  int32_t changes = 1;
};

struct OpenFile {
  std::string data;  // what was read, or what waits to be written
  size_t at = 0;
  bool writes = false, keep_syncing = false;
  std::filesystem::path path;
  bool used = false;
};

}  // namespace hosted

// One hosted module: its machine, its file's bytes (to load it again), what the host lends it,
// and what it holds through the host.
struct ModuleCore {
  ge::quakec::Qvm vm;
  std::vector<uint8_t> image;
  ModHost host;
  std::vector<hosted::Setting> settings;
  std::vector<hosted::OpenFile> files;
  std::vector<std::string> words;  // the line the module was handed
  std::string entities;            // the map's entity text, handed out a token at a time
  size_t entity_at = 0;
  // Script files read a token at a time (a mod's menu files and HUD scripts), by handle from 1
  // (null once let go), and the defines every one opened after them starts with.
  std::vector<std::shared_ptr<ge::gen3::ScriptReader>> sources;
  std::vector<std::string> global_defines;
};

namespace hosted {

template <typename T>
void put(uint8_t* p, T value) {
  std::memcpy(p, &value, sizeof value);
}
template <typename T>
T take(const uint8_t* p) {
  T value;
  std::memcpy(&value, p, sizeof value);
  return value;
}
sh::Vec3f vec_at(ge::quakec::Qvm& vm, int32_t addr);  // zero for address 0
void put_vec(uint8_t* p, sh::Vec3f v);
std::string text_at(ge::quakec::Qvm& vm, int32_t addr);
// `what` into the module's buffer of `size` bytes at `to`, cut to fit; answers 0.
int32_t hand_text(ModuleCore& m, int32_t to, int32_t size, std::string_view what);
float as_float(int32_t bits);

// Settings (see the header's comment); each answers the call's 0.
// A name that spells a setting of ours with values or units of its own (a mapped or scaled synonym)
// reads in them, and is there already: a module's default never overwrites the player's.
std::string setting_value(ModuleCore& m, std::string_view name);
bool has_setting(ModuleCore& m, std::string_view name);
// `flags` are the module's own (`kModuleUserInfo` is the one read). A setting made here that the
// module tells servers of is theirs to be told: a mod's server may ask for it (osp_client).
inline constexpr int32_t kModuleUserInfo = 2;
void make_setting(ModuleCore& m, std::string_view name, std::string_view fallback, int32_t flags);
int32_t register_setting(ModuleCore& m, int32_t record, std::string name,
                         const std::string& fallback, int32_t flags = 0);
int32_t refresh_setting(ModuleCore& m, int32_t record);
void set_setting(ModuleCore& m, std::string_view name, std::string_view value);

// Files: open answers the length read (-1 refused); `mode` 0 read, 1 write, 2 append, 3 append
// and keep each write synced.
int32_t open_file(ModuleCore& m, std::string_view path, int32_t handle_at, int32_t mode);
int32_t read_file(ModuleCore& m, int32_t to, int32_t length, int32_t handle);
int32_t write_file(ModuleCore& m, int32_t from, int32_t length, int32_t handle);
// `from` 0 where it is, 1 the end, 2 the start; 0 done, -1 refused.
int32_t seek_file(ModuleCore& m, int32_t handle, int32_t offset, int32_t from);
void close_file(ModuleCore& m, int32_t handle);
// A folder's files ending `ext`, each with its zero, into `to` (`size` bytes): how many fit.
int32_t list_files(ModuleCore& m, std::string_view dir, std::string_view ext, int32_t to,
                   int32_t size);

// The word at `i` of the line handed over ("" past its end), and the words from 1 joined.
std::string word(const ModuleCore& m, int32_t i);
std::string words_after_first(const ModuleCore& m);

// SCRIPT SOURCES: a file of the game read through its preprocessor (gen3/script_reader.hpp), one
// token a call into the module's token record (its kind, its subkind, the number as a whole and
// as a float, its text without quotes, 1024 bytes). A define added for all is defined in every
// source opened after it.
int32_t add_global_define(ModuleCore& m, std::string_view line);  // 1 done, 0 refused
int32_t load_source(ModuleCore& m, const std::string& path);      // its handle, 0 none
int32_t free_source(ModuleCore& m, int32_t handle);               // 1 done, 0 no such
// The next token into the record at `record`: 1, or 0 at the end, on a fault or a bad handle.
int32_t read_source_token(ModuleCore& m, int32_t handle, int32_t record);
// The file being read (into 128 bytes at `name_to`) and its line (at `line_at`): 1, or 0.
int32_t source_file_and_line(ModuleCore& m, int32_t handle, int32_t name_to, int32_t line_at);

// The map's entity text: the next token into `token`; false once it is spent.
bool next_token(ModuleCore& m, std::string& token);
// The host's date into the module's record at `record` (when not 0); answers the seconds.
int32_t tell_date(ModuleCore& m, int32_t record);

// Memory and arithmetic, by the module's arguments (`a[1]` on).
int32_t fill_bytes(ModuleCore& m, const int32_t* a);
int32_t copy_bytes(ModuleCore& m, const int32_t* a);
int32_t copy_text(ModuleCore& m, const int32_t* a);
int32_t sine(ModuleCore& m, const int32_t* a);
int32_t cosine(ModuleCore& m, const int32_t* a);
int32_t arc_tangent2(ModuleCore& m, const int32_t* a);
int32_t arc_cosine(ModuleCore& m, const int32_t* a);
int32_t square_root(ModuleCore& m, const int32_t* a);
int32_t round_down(ModuleCore& m, const int32_t* a);
int32_t round_up(ModuleCore& m, const int32_t* a);

}  // namespace hosted

}  // namespace ge::gen3
