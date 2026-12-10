// WHAT EVERY HOSTED QUAKE III ARENA MODULE SHARES: a mod's compiled rules (q3_mod_host.hpp), its
// client game (q3/client/q3_cgame_host.hpp) and its menus each run on the compiled-module VM
// (progs/qvm.hpp), and each asks its host for the same few things by different call numbers. The
// answers live here once; each host's table of calls points its own numbers at them.
//
// - **Settings**: a module registers a setting with a fallback value and a record in its memory
//   (handle, change count, the value as a float, a whole number and text); a name the host's
//   console already has is that setting, an unknown one is created. A refresh rewrites the record
//   when the value has changed since the module last saw it.
// - **Files**: read whole through the host's reader, written only under the host's folder by a
//   path that stays inside it, a folder's names listed by the host's lister; handles from 1.
// - **The words** the module was handed (a console line, a server command), by index.
// - **Script sources**: a mod's menu files and HUD scripts read a token at a time through the
//   game's preprocessor (q3_script_reader.hpp), with defines added for every source.
// - **The map's entity text** a token at a time; **the date** as the module's broken-down record.
// - **Memory and arithmetic**: fill, copy, a text into a buffer, the trigonometry, roots, floor
//   and ceiling, on the VM's 32-bit floats.
//
// ge:summary What every hosted Quake III Arena module shares: settings, files, words, the date
// ge:keywords q3 module-core q3modulecore q3modhost module-settings module-files entity-token
// ge:keywords tell-date shared-calls hosted-module cgame qagame ui script-source load_source
// ge:keywords read_source_token pc-token global-define menu-files team-arena
// ge:skill progs shooter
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

#include "progs/qvm.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/q3/server/q3_script_reader.hpp"

namespace ge::console {
class Cvars;
}

namespace shooters_edge::server {

namespace sh = ge::shooter;

// What the host lends a module: its console settings, a reader of the game's files (false when
// there is no such file) and the folder the module may write under (empty: it writes nothing).
struct Q3ModHost {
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

namespace q3vm {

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

}  // namespace q3vm

// One hosted module: its machine, its file's bytes (to load it again), what the host lends it,
// and what it holds through the host.
struct Q3ModuleCore {
  ge::progs::Qvm vm;
  std::vector<uint8_t> image;
  Q3ModHost host;
  std::vector<q3vm::Setting> settings;
  std::vector<q3vm::OpenFile> files;
  std::vector<std::string> words;  // the line the module was handed
  std::string entities;            // the map's entity text, handed out a token at a time
  size_t entity_at = 0;
  // Script files read a token at a time (a mod's menu files and HUD scripts), by handle from 1
  // (null once let go), and the defines every one opened after them starts with.
  std::vector<std::shared_ptr<Q3ScriptReader>> sources;
  std::vector<std::string> global_defines;
};

namespace q3vm {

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
sh::Vec3f vec_at(ge::progs::Qvm& vm, int32_t addr);  // zero for address 0
void put_vec(uint8_t* p, sh::Vec3f v);
std::string text_at(ge::progs::Qvm& vm, int32_t addr);
// `what` into the module's buffer of `size` bytes at `to`, cut to fit; answers 0.
int32_t hand_text(Q3ModuleCore& m, int32_t to, int32_t size, std::string_view what);
float as_float(int32_t bits);

// Settings (see the header's comment); each answers the call's 0.
std::string setting_value(Q3ModuleCore& m, std::string_view name);
int32_t register_setting(Q3ModuleCore& m, int32_t record, std::string name,
                         const std::string& fallback);
int32_t refresh_setting(Q3ModuleCore& m, int32_t record);
void set_setting(Q3ModuleCore& m, std::string_view name, std::string_view value);

// Files: open answers the length read (-1 refused); `mode` 0 read, 1 write, 2 append, 3 append
// and keep each write synced.
int32_t open_file(Q3ModuleCore& m, std::string_view path, int32_t handle_at, int32_t mode);
int32_t read_file(Q3ModuleCore& m, int32_t to, int32_t length, int32_t handle);
int32_t write_file(Q3ModuleCore& m, int32_t from, int32_t length, int32_t handle);
// `from` 0 where it is, 1 the end, 2 the start; 0 done, -1 refused.
int32_t seek_file(Q3ModuleCore& m, int32_t handle, int32_t offset, int32_t from);
void close_file(Q3ModuleCore& m, int32_t handle);
// A folder's files ending `ext`, each with its zero, into `to` (`size` bytes): how many fit.
int32_t list_files(Q3ModuleCore& m, std::string_view dir, std::string_view ext, int32_t to,
                   int32_t size);

// The word at `i` of the line handed over ("" past its end), and the words from 1 joined.
std::string word(const Q3ModuleCore& m, int32_t i);
std::string words_after_first(const Q3ModuleCore& m);

// SCRIPT SOURCES: a file of the game read through its preprocessor (q3_script_reader.hpp), one
// token a call into the module's token record (its kind, its subkind, the number as a whole and
// as a float, its text without quotes, 1024 bytes). A define added for all is defined in every
// source opened after it.
int32_t add_global_define(Q3ModuleCore& m, std::string_view line);  // 1 done, 0 refused
int32_t load_source(Q3ModuleCore& m, std::string path);             // its handle, 0 none
int32_t free_source(Q3ModuleCore& m, int32_t handle);               // 1 done, 0 no such
// The next token into the record at `record`: 1, or 0 at the end, on a fault or a bad handle.
int32_t read_source_token(Q3ModuleCore& m, int32_t handle, int32_t record);
// The file being read (into 128 bytes at `name_to`) and its line (at `line_at`): 1, or 0.
int32_t source_file_and_line(Q3ModuleCore& m, int32_t handle, int32_t name_to, int32_t line_at);

// The map's entity text: the next token into `token`; false once it is spent.
bool next_token(Q3ModuleCore& m, std::string& token);
// The host's date into the module's record at `record` (when not 0); answers the seconds.
int32_t tell_date(Q3ModuleCore& m, int32_t record);

// Memory and arithmetic, by the module's arguments (`a[1]` on).
int32_t fill_bytes(Q3ModuleCore& m, const int32_t* a);
int32_t copy_bytes(Q3ModuleCore& m, const int32_t* a);
int32_t copy_text(Q3ModuleCore& m, const int32_t* a);
int32_t sine(Q3ModuleCore& m, const int32_t* a);
int32_t cosine(Q3ModuleCore& m, const int32_t* a);
int32_t arc_tangent2(Q3ModuleCore& m, const int32_t* a);
int32_t arc_cosine(Q3ModuleCore& m, const int32_t* a);
int32_t square_root(Q3ModuleCore& m, const int32_t* a);
int32_t round_down(Q3ModuleCore& m, const int32_t* a);
int32_t round_up(Q3ModuleCore& m, const int32_t* a);

}  // namespace q3vm

}  // namespace shooters_edge::server
