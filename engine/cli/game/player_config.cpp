// The player's configs, defined (player_config.hpp): read, found by name, backed up and written.
//
// ge:summary The player's configs' definitions: reading, finding by name, backups, writing
// ge:keywords gamecli load_player write_config keep_backup find_config config_to_write
// ge:skill agent-interface console
// ge:test tests/gamecli_config_test.cpp tests/gamecli_settings_test.cpp
#include "cli/game/player_config.hpp"

#include <algorithm>
#include <array>
#include <ctime>
#include <fstream>
#include <sstream>
#include <system_error>
#include <utility>

#include "cli/game/commands.hpp"
#include "cli/game/config_ask.hpp"
#include "cli/game/sides.hpp"
#include "console/cfg.hpp"
#include "console/lex.hpp"
#include "core/replace_file.hpp"
#include "core/running_mark.hpp"
#include "core/safe_path.hpp"

namespace ge::gamecli {

namespace fs = std::filesystem;
namespace con = ge::console;

bool read_text(const fs::path& p, std::string& out) {
  std::error_code ec;
  if (fs::is_directory(p, ec)) return false;
  std::ifstream f(p, std::ios::binary);
  if (!f) return false;
  std::ostringstream s;
  s << f.rdbuf();
  out = s.str();
  return true;
}

bool load_player(Ctx& ctx, Player& p, bool run_config, bool catalog) {
  if (!need_places(ctx)) return false;
  if (ctx.side != Side::client) return load_side(ctx, p, run_config);
  p.dir = ctx.places.settings;
  p.console->set_sink([](std::string_view) {});
  if (ctx.spec.add_cvars != nullptr) ctx.spec.add_cvars(*p.console);
  std::string text, error;
  std::error_code ec;
  if (catalog && !fs::exists(p.dir / con::kCatalogFile, ec)) have_catalog_written(ctx);
  if (read_text(p.dir / con::kCatalogFile, text)) {
    if (!con::read_catalog(text, p.catalog, error)) {
      refuse(ctx, 1, (p.dir / con::kCatalogFile).string() + ": " + error,
             "start " + std::string(ctx.spec.title) + " once and quit it");
      return false;
    }
    con::add_catalog(p.console->cvars(), p.catalog);
    p.have_catalog = true;
  }
  if (ctx.spec.add_game_layer != nullptr) ctx.spec.add_game_layer(ctx, *p.console);
  p.console->set_search_path({p.dir});
  for (const std::string& f : ctx.places.first) p.files.push_back({f, {}});
  p.written = p.files.size();
  if (!ctx.places.series.empty()) p.files.push_back({ctx.places.series, {}});
  p.files.push_back({p.dir / con::kConfigFile, {}});
  if (!ctx.places.own.empty()) p.files.push_back({ctx.places.own, {}});
  for (Player::File& f : p.files) {
    f.there = read_text(f.path, f.text);
    if (f.path == p.dir / con::kConfigFile) p.have_config = f.there;
    if (!f.there || !run_config) continue;
    p.console->append(f.text, con::Source::local, con::Origin{f.path.string(), 1});
    for (int n = 0; n < con::kMaxFrames && p.console->pending(); ++n) p.console->run();
  }
  p.console->run();
  return true;
}

bool secret_name(std::string_view name) {
  const std::string n = con::lower(name);
  return n.find("password") != std::string::npos || n.find("passwd") != std::string::npos ||
         n.find("secret") != std::string::npos || n.ends_with("_token");
}

std::string shown(std::string_view name, const std::string& value) {
  return value.empty() || !secret_name(name) ? value : "(set)";
}

std::string shown_text(const con::Console& c, std::string_view text) {
  std::string out;
  while (!text.empty()) {
    const size_t end = std::min(text.find('\n'), text.size());
    const std::string_view line = text.substr(0, end);
    std::string_view name;
    for (const std::string& w : con::tokenize(line)) {
      const con::Synonym* syn = c.cvars().synonym(w);
      if (secret_name(w) ||
          (syn != nullptr && syn->target != nullptr && secret_name(syn->target->name)))
        name = line.substr(0, std::min(line.find(w), line.size()) + w.size());
      if (!name.empty()) break;
    }
    if (name.empty())
      out += line;
    else
      out.append(name).append(" (hidden)");
    if (end < text.size()) out += '\n';
    text.remove_prefix(std::min(end + 1, text.size()));
  }
  return out;
}

std::string no_catalog_note(const Ctx& ctx) {
  const std::string program = window_path(ctx);
  std::error_code ec;
  const std::string unchecked =
      "the game's own settings are not known here yet, so names and "
      "ranges are not checked; ";
  // Where the program is there and can say them, it has been asked and has not.
  if (ctx.spec.report_words != nullptr && ctx.spec.window[0] != '\0' && !fs::exists(program, ec))
    return unchecked + "pass --bin=<the folder holding " + std::string(ctx.spec.window) +
           ">, or start " + std::string(ctx.spec.title) + " once and quit it";
  return unchecked + "start " + std::string(ctx.spec.title) + " once and quit it";
}

int refuse_unknown(Ctx& ctx, const std::string& name, const std::string& near, bool have_catalog) {
  const std::string next = std::string(ctx.spec.cli) + " settings search " + name + " --side=all";
  if (!have_catalog)
    return refuse(ctx, 1, "'" + name + "' cannot be looked up: " + no_catalog_note(ctx), next);
  return refuse(ctx, 1,
                "no setting is called '" + name + "'" +
                    (near.empty() ? "" : "; the nearest is '" + near + "'"),
                next);
}

con::Cvar* named(Player& p, const std::string& name) {
  if (con::Cvar* v = p.console->cvars().find(name); v != nullptr) return v;
  const con::Synonym* syn = p.console->cvars().synonym(name);
  return syn != nullptr && syn->parts.empty() ? syn->target : nullptr;
}

std::string value_fault(const con::Cvar& v, const std::string& value) {
  double x = 0;
  const bool number = con::parse_number(value, x);
  if (v.kind == con::CvarKind::boolean) {
    const std::string t = con::lower(value);
    for (const char* word : {"true", "on", "yes", "false", "off", "no"})
      if (t == word) return "";
    return number ? "" : v.name + " takes 0 or 1, not '" + value + "'";
  }
  if (v.kind == con::CvarKind::text)
    return value == v.fallback || value == v.game_default() || con::value_fits(v, value)
               ? ""
               : v.name + " takes " + v.values + ", not '" + value + "'";
  return number ? "" : v.name + " takes a number, not '" + value + "'";
}

std::vector<fs::path> config_folders(const Ctx& ctx) {
  if (ctx.side != Side::client) return side_folders(ctx);
  std::vector<fs::path> out(ctx.places.configs.begin(), ctx.places.configs.end());
  if (out.empty()) out.emplace_back(ctx.places.settings);
  return out;
}

namespace {

// A config by exactly this file name (or path, `name` as it was given).
fs::path find_file(const Ctx& ctx, const Player& p, const std::string& name,
                   const std::string& file) {
  std::error_code ec;
  if (!core::stays_inside(file) || name.find_first_of("/\\") != std::string::npos)
    for (const std::string& path : {name, file})
      if (fs::is_regular_file(path, ec)) return path;
  if (!core::stays_inside(file)) return {};
  for (const fs::path& dir : config_folders(ctx))
    if (fs::is_regular_file(dir / file, ec)) return dir / file;
  for (const Player::File& f : p.files)
    if (f.there && f.path.filename() == fs::path(file)) return f.path;
  if (fs::is_regular_file(p.dir / file, ec)) return p.dir / file;
  return {};
}

// A name whose dot is no ending of a config's ("config.id1"), with the ".cfg" left out of it; ""
// for any other.
std::string dotted(const std::string& name) {
  const std::string end = con::lower(fs::path(name).extension().string());
  return end.empty() || end == ".cfg" || end == ".rc" || end == ".txt" ? "" : name + ".cfg";
}

}  // namespace

fs::path find_config(const Ctx& ctx, const Player& p, const std::string& name) {
  fs::path found = find_file(ctx, p, name, con::cfg_file_name(name));
  if (const std::string file = dotted(name); found.empty() && !file.empty())
    found = find_file(ctx, p, file, file);
  return found;
}

std::string name_to_load(const Ctx& ctx, const Player& p, const std::string& name) {
  const std::string file = dotted(name);
  const bool as_given = !find_file(ctx, p, name, con::cfg_file_name(name)).empty();
  return file.empty() || as_given ? name : file;
}

fs::path config_to_write(const Ctx& ctx, const Player& p, const std::string& name) {
  if (fs::path found = find_config(ctx, p, name); !found.empty()) return found;
  const std::string with_end = dotted(name);
  const std::string file = with_end.empty() ? con::cfg_file_name(name) : with_end;
  if (fs::path(file).is_absolute()) return file;
  if (!core::stays_inside(file)) return {};
  if (file == con::kAutoexecFile) return p.dir / file;
  return config_folders(ctx).front() / file;
}

bool kept_by_the_game(const Ctx& ctx, const fs::path& file) {
  if (ctx.side != Side::client) return false;  // only the player's are written at the game's quit
  const fs::path f = file.lexically_normal();
  for (const fs::path& kept : {fs::path(ctx.places.settings) / con::kConfigFile,
                               fs::path(ctx.places.series), fs::path(ctx.places.own)})
    if (!kept.empty() && f == kept.lexically_normal()) return true;
  return std::any_of(ctx.places.first.begin(), ctx.places.first.end(),
                     [&](const std::string& k) { return f == fs::path(k).lexically_normal(); });
}

bool game_runs(const Ctx& ctx) {
  return !ctx.places.running.empty() && core::is_running(ctx.places.running);
}

int refuse_while_running(Ctx& ctx, const fs::path& file, const std::string& instead) {
  if (ctx.has("while-running") || !kept_by_the_game(ctx, file) || !game_runs(ctx)) return 0;
  return refuse(ctx, 1,
                std::string(ctx.spec.title) + " is running, and writes " + file.string() +
                    " itself when it quits, so the change would be lost",
                "quit the game and run this again" + (instead.empty() ? "" : ", or " + instead) +
                    " (--while-running writes it anyway)");
}

namespace {

fs::path backup_folder(const Ctx& ctx) { return fs::path(ctx.places.state) / "config-backups"; }

std::string stamp() {
  const std::time_t now = std::time(nullptr);
  std::tm tm{};
#ifdef _WIN32
  localtime_s(&tm, &now);
#else
  localtime_r(&now, &tm);
#endif
  std::array<char, 32> text{};
  std::strftime(text.data(), text.size(), "%Y%m%d-%H%M%S", &tm);
  return text.data();
}

// A backup's place in time: the stamp, then its number among those of one second.
std::pair<std::string, int> order_of(const std::string& id) {
  const size_t stamp_end = std::min<size_t>(15, id.size());
  return {id.substr(0, stamp_end), id.size() > 16 ? std::atoi(id.c_str() + 16) : 1};
}

}  // namespace

// A backup is two files: `<id>.cfg`, the config byte for byte, or `<id>.none` where there was no
// file yet, and `<id>.txt`, where it was.
std::vector<Backup> backups(const Ctx& ctx) {
  std::vector<Backup> out;
  std::error_code ec;
  for (const auto& e : fs::directory_iterator(backup_folder(ctx), ec)) {
    if (e.path().extension() != ".txt") continue;
    Backup b;
    b.id = e.path().stem().string();
    b.kept = e.path().parent_path() / (b.id + ".none");
    b.none = fs::exists(b.kept, ec);
    if (!b.none) b.kept.replace_extension(".cfg");
    std::string where;
    if (!read_text(e.path(), where) || where.empty() || !fs::exists(b.kept, ec)) continue;
    b.file = fs::path(std::u8string(where.begin(), where.end()));
    out.push_back(std::move(b));
  }
  std::sort(out.begin(), out.end(),
            [](const Backup& a, const Backup& b) { return order_of(a.id) > order_of(b.id); });
  return out;
}

bool keep_backup(const Ctx& ctx, const fs::path& file, std::string& id, std::string& error,
                 bool made) {
  id.clear();
  std::string text;
  std::error_code ec;
  const bool none = made || !fs::exists(file, ec);
  if (!none && !read_text(file, text)) {
    error = file.string() + " cannot be read";
    return false;
  }
  const fs::path dir = backup_folder(ctx);
  fs::create_directories(dir, ec);
  const std::string now = stamp();
  id = now;
  for (int n = 2; fs::exists(dir / (id + ".txt"), ec); ++n) id = now + "-" + std::to_string(n);
  const auto where = fs::absolute(file, ec).lexically_normal().u8string();
  if (!core::replace_file(dir / (id + (none ? ".none" : ".cfg")), text, nullptr,
                          core::FileGuard::kOwnerOnly) ||
      !core::replace_file(dir / (id + ".txt"), std::string(where.begin(), where.end()))) {
    error = "no backup could be kept in " + dir.string();
    return false;
  }
  const std::vector<Backup> all = backups(ctx);
  for (size_t k = kMostBackups; k < all.size(); ++k) {
    fs::remove(all[k].kept, ec);
    fs::remove(dir / (all[k].id + ".txt"), ec);
  }
  return true;
}

int write_config(Ctx& ctx, const fs::path& file, const std::string& text,
                 const std::string& instead, std::string& backup, bool secret) {
  if (const int rc = refuse_while_running(ctx, file, instead); rc != 0) return rc;
  std::string error;
  if (!keep_backup(ctx, file, backup, error))
    return refuse(ctx, 1, error + ", so nothing was changed",
                  "check the folder's permissions, or pass --state=<dir>");
  std::error_code ec;
  fs::create_directories(file.parent_path(), ec);
  const bool served = ctx.side == Side::server || ctx.side == Side::hub;
  const bool there = fs::exists(file, ec);
  const bool own = (served && (secret || !there)) || (secret && !there);
  if (!core::replace_file(file, text, nullptr,
                          own ? core::FileGuard::kOwnerOnly : core::FileGuard::kKeep))
    return refuse(ctx, 1, file.string() + " cannot be written",
                  "check the folder's permissions, or pass --settings=<dir>");
  return 0;
}

}  // namespace ge::gamecli
