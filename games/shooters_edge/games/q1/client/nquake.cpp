// nQuake's configs as a preset (nquake.hpp): the pack read from the bytes compiled in, run with
// only its own files found, and the start's two moments.
//
// ge:summary nQuake's pack: the compiled-in configs, the run, the player's files read for it
// ge:keywords nquake cfg_nquake preset with_files first-start
// ge:skill console shooter
// ge:test tests/shooters_edge_nquake_test.cpp
#include "shooters_edge/games/q1/client/nquake.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include "console/lex.hpp"
#include "shooters_edge/client/content/install_configs.hpp"

// The files' bytes (games/shooters_edge/CMakeLists.txt's ge_embed_binary calls).
extern const unsigned char se_nq_autoexec[];
extern const std::size_t se_nq_autoexec_size;
extern const unsigned char se_nq_default[];
extern const std::size_t se_nq_default_size;
extern const unsigned char se_nq_config[];
extern const std::size_t se_nq_config_size;
extern const unsigned char se_nq_preset[];
extern const std::size_t se_nq_preset_size;

namespace shooters_edge::client {

namespace {

namespace con = ge::console;
namespace fs = std::filesystem;

std::string_view bytes(const unsigned char* b, std::size_t n) {
  return {reinterpret_cast<const char*>(b), n};
}

const std::array<NquakeFile, 4>& pack() {
  static const std::array<NquakeFile, 4> files = {
      NquakeFile{"autoexec.cfg", bytes(se_nq_autoexec, se_nq_autoexec_size)},
      NquakeFile{"nquake_default.cfg", bytes(se_nq_default, se_nq_default_size)},
      NquakeFile{"configs/config.cfg", bytes(se_nq_config, se_nq_config_size)},
      NquakeFile{"configs/preset.cfg", bytes(se_nq_preset, se_nq_preset_size)},
  };
  return files;
}

// The console's own keys, kept over the pack's `unbindall` where it binds none in their place.
constexpr const char* kConsoleKeys[] = {"`", "~", "nonus"};
constexpr con::BindMode kKeyModes[] = {con::BindMode::game, con::BindMode::console};

std::string lower(std::string_view s) {
  std::string out(s);
  for (char& ch : out)
    if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
  return out;
}

// `text` as setting `v` keeps it: a number held to the setting's range, a whole one rounded.
std::string as_kept(const con::Cvar& v, const std::string& text) {
  char* end = nullptr;
  double x = std::strtod(text.c_str(), &end);
  if (v.kind == con::CvarKind::text || end == text.c_str()) return text;
  if (v.kind == con::CvarKind::boolean) return x != 0 ? "1" : "0";
  if (v.kind == con::CvarKind::integer) x = std::round(x);
  return con::number_text(std::clamp(x, v.min, v.max));
}

// What earlier builds' pack said and an older save may still keep, as the settings held it: a bob
// of no length, which shook the walking eye twenty times a second wherever the bob was on.
constexpr std::pair<const char*, const char*> kBadDefaults[] = {{"v_bob_cycle", "0.05"},
                                                                {"v_bob_up", "0.01"}};

// `text` without its aliases named as one of this game's own commands (`+zoom`, `+rjump`: the game
// does them itself, and its binds reach them), each counted in `passed_over`; the lines kept blank
// so the rest keep their numbers.
std::string without_own_commands(const con::Console& c, std::string_view text, int& passed_over) {
  std::string out;
  out.reserve(text.size());
  while (!text.empty()) {
    const size_t end = text.find('\n');
    const std::string_view line = text.substr(0, end);
    const std::vector<std::string> w = con::tokenize(line);
    if (w.size() >= 2 && lower(w[0]) == "alias" && c.has_command(w[1]))
      ++passed_over;
    else
      out += line;
    if (end == std::string_view::npos) break;
    out += '\n';
    text.remove_prefix(end + 1);
  }
  return out;
}

}  // namespace

std::span<const NquakeFile> nquake_files() { return pack(); }

int run_nquake(con::Console& c) {
  // nQuake's lines for settings this game does not have (its client's own HUD, its renderer's)
  // are counted and passed over, as an install's configs are (client/content/install_configs.hpp).
  int passed_over = 0;
  const std::function<bool(const con::Args&)> host = c.unknown();
  c.set_unknown([&passed_over](const con::Args&) {
    ++passed_over;
    return true;
  });
  std::vector<std::pair<std::pair<con::BindMode, std::string>, std::string>> kept;
  for (const con::BindMode m : kKeyModes)
    for (const char* key : kConsoleKeys)
      if (const std::string& b = c.binds().get(m, key); !b.empty()) kept.push_back({{m, key}, b});
  c.cvars().defaults_from("nQuake");  // named beside the game's own in an answer
  c.with_files(
      [&c, &passed_over](std::string_view name, std::string& text) {
        const std::string want = lower(name);
        for (const NquakeFile& f : pack())
          if (f.name == want) {
            text = without_own_commands(c, f.text, passed_over);
            return true;
          }
        return false;
      },
      [&c] {
        c.past_sleep([&c] {  // ahead of a script that sleeps, while the pack's files are found
          c.exec_file("autoexec.cfg", con::Source::local, con::Origin{"nquake", 1});
          for (int n = 0; n < con::kMaxFrames && c.pending(); ++n) c.run();
        });
      });
  for (const auto& [at, command] : kept)
    if (c.binds().get(at.first, at.second).empty()) c.binds().set(at.first, at.second, command);
  c.set_unknown(host);
  c.cvars().defaults_from("");
  return passed_over;
}

int drop_nquake_leftovers(con::Console& c) {
  int dropped = 0;
  const std::string scope = c.cvars().scope();
  for (const NquakeFile& f : pack())
    for (const con::Line& line : con::split_commands(std::string(f.text))) {
      std::vector<std::string> w = con::tokenize(line.text);
      if (!w.empty() && (lower(w[0]) == "set" || lower(w[0]) == "seta")) w.erase(w.begin());
      if (w.size() != 2) continue;
      const con::Cvar* v = c.cvars().find(w[0]);
      if (v != nullptr && c.cvars().drop_leftover(scope, w[0], as_kept(*v, w[1]))) ++dropped;
    }
  return dropped;
}

bool nquake_in_files(std::span<const fs::path> files, bool otherwise) {
  bool on = otherwise;
  for (const fs::path& p : files) {
    std::ifstream f(p, std::ios::binary);
    if (!f) continue;
    const std::string text{std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
    for (const con::Line& line : con::split_commands(text)) {
      const std::vector<std::string> w = con::tokenize(line.text);
      if (w.empty()) continue;
      const std::string head = lower(w[0]);
      const bool by_set =
          (head == "set" || head == "seta") && w.size() >= 3 && lower(w[1]) == kNquakeCvar;
      if (by_set)
        on = std::atof(w[2].c_str()) != 0;
      else if (head == kNquakeCvar && w.size() >= 2)
        on = std::atof(w[1].c_str()) != 0;
    }
  }
  return on;
}

void NquakePreset::under_player(con::Console& c, std::span<const fs::path> files) {
  // Quake's alone: in another game the setting is not there, whatever the shared config says.
  const con::Cvar* set = c.cvars().find(kNquakeCvar);
  cleared = mended = false;
  if (set == nullptr || !nquake_in_files(files, set->on())) return;
  passed_over = run_nquake(c);
  laid = true;
}

std::function<void(std::span<const fs::path>)> NquakePreset::under(con::Console& c) {
  return [this, &c](std::span<const fs::path> files) { under_player(c, files); };
}

void NquakePreset::check(con::Console& c) {
  const bool here = c.cvars().find(kNquakeCvar) != nullptr;
  if (here && !mended) {  // with the pack on or off
    for (const auto& [name, value] : kBadDefaults)
      c.cvars().drop_leftover(c.cvars().scope(), name, value);
    mended = true;
  }
  if (!on || !here) {
    laid = false;
    if (here && !cleared) drop_nquake_leftovers(c);
    cleared = cleared || here;
    return;
  }
  if (laid) return;
  laid = true;
  lay_as_defaults(c, [this, &c] { passed_over = run_nquake(c); });
  c.print("nQuake's settings are loaded.");
}

namespace {

void* preset_make() { return new NquakePreset(); }
void preset_free(void* state) { delete static_cast<NquakePreset*>(state); }
bool* preset_on(void* state) { return &static_cast<NquakePreset*>(state)->on; }
std::function<void(std::span<const fs::path>)> preset_under(void* state, con::Console& c) {
  return static_cast<NquakePreset*>(state)->under(c);
}
void preset_check(void* state, con::Console& c) { static_cast<NquakePreset*>(state)->check(c); }
// nQuake is QuakeWorld's bundle: a map it is asked for is a deathmatch. In Quake alone.
bool preset_plays_match(void* state, const con::Console& c) {
  return static_cast<NquakePreset*>(state)->on && c.cvars().find(kNquakeCvar) != nullptr;
}

}  // namespace

const ConfigPreset kNquakePreset{.make = &preset_make,
                                 .free = &preset_free,
                                 .on = &preset_on,
                                 .under = &preset_under,
                                 .check = &preset_check,
                                 .plays_match = &preset_plays_match};

}  // namespace shooters_edge::client
