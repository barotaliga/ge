// The window's own words over the game it plays (window_words.hpp).
//
// ge:summary The window's own words over the game it plays: map, sv, chat, v_cshift, vote, the rest
// ge:keywords map sv chat say v_cshift vote unknown-word window-words
// ge:skill shooter console
// ge:test tests/shooters_edge_game_commands_test.cpp
#include "shooters_edge/net/window_words.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <memory>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "console/console.hpp"
#include "console/manual.hpp"
#include "console/view.hpp"
#include "core/output.hpp"
#include "gen3/packs.hpp"
#include "shooters_edge/classic/content/downloads.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/game_homes.hpp"
#include "shooters_edge/classic/content/map_version_name.hpp"
#include "shooters_edge/classic/content/map_versions.hpp"
#include "shooters_edge/classic/content/sound_files.hpp"
#include "shooters_edge/client/chat/team_chat.hpp"
#include "shooters_edge/client/chat/team_point.hpp"
#include "shooters_edge/client/hud/scores.hpp"
#include "shooters_edge/client/listen/host_local.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/net/remote.hpp"
#include "shooters_edge/profiles/game_profile.hpp"
#include "shooters_edge/server/rules_manual.hpp"
#include "vfs/map_pack.hpp"
#include "vfs/search.hpp"

namespace shooters_edge::net {

namespace {

// The words the classic games' players know that ask something of the game being played.
constexpr std::string_view kPlayWords[] = {
    "god",  "give", "notarget", "noclip",  "fly",         "kill",    "use",
    "drop", "wave", "tell",     "gamemap", "changelevel", "restart", "map_restart"};

// Whether `name` is a setting of the server a game whose matches are its server's runs: its rules'
// own, or one its server keeps beside them.
bool server_has_setting(std::string_view game, std::string_view name) {
  static std::map<std::string, std::set<std::string>, std::less<>> known;  // read once a game
  auto at = known.find(game);
  if (at == known.end()) {
    std::vector<ge::console::ManualEntry> entries;
    server::rules_manual(game, entries);
    if (const NetModule* m = net_module(game); m != nullptr && m->server_manual != nullptr)
      for (ge::console::ManualEntry& e : m->server_manual("")) entries.push_back(std::move(e));
    std::set<std::string> names;
    for (const ge::console::ManualEntry& e : entries) names.insert(e.name);
    at = known.emplace(std::string(game), std::move(names)).first;
  }
  std::string low(name);
  for (char& c : low) c = char(std::tolower(uint8_t(c)));
  return at->second.count(low) != 0;
}

}  // namespace

bool hosted_setting_word(ge::console::Console& con, client::Listen& listen, const Remote& remote,
                         std::string_view profile, const std::string& line) {
  const profiles::GameProfile& game = profiles::game_or_home(profile);
  if (!game.module_rules) {
    if (remote.active) return false;
    if (client::listen_setting_word(con, listen, game.id, line)) return true;
    // Quake's rules are a program, there to ask only once a map runs: its settings by the manual.
    const std::string asked = line.substr(0, line.find_first_of(" \t"));
    if (listen.server != nullptr || !server_has_setting(game.id, asked)) return false;
    if (line.find_first_not_of(" \t", asked.size()) != std::string::npos)
      listen.opt.console.push_back(line);
    else
      con.print("\"" + asked + "\" is \"" + client::listen_setting(listen.opt, asked, "") +
                "\" for the next map");
    return true;
  }
  client::LocalServer& own = client::local_server();
  const bool on_own = remote.active && client::local_is(own, remote.server_name);
  std::string name = line.substr(0, line.find_first_of(" \t"));
  if ((remote.active && !on_own) || !server_has_setting(game.id, name)) return false;
  if (on_own) {
    own.run.console(line);  // answered by the window's next frame
    return true;
  }
  // No match yet: kept for the next one's server.
  for (char& c : name) c = char(std::tolower(uint8_t(c)));
  const size_t at = line.find_first_not_of(" \t", name.size());
  if (at != std::string::npos) {
    std::string value = line.substr(at);
    std::erase(value, '"');
    listen.opt.asked[name] = std::move(value);
  } else if (const auto it = listen.opt.asked.find(name); it != listen.opt.asked.end()) {
    con.print("\"" + name + "\" is \"" + it->second + "\" for the next match");
  } else {
    con.print("\"" + name + "\" is the game's own for the next match");
  }
  return true;
}

void take_set_words(ge::console::Console& con, client::Listen& listen, const Remote& remote,
                    const std::string* profile) {
  using ge::console::Args;
  using ge::console::Console;
  for (const char* word : {"set", "seta"}) {
    const auto was = con.commands().find(word);
    if (was == con.commands().end()) continue;
    const Console::Command old = was->second;
    con.add_command(
        word, old.help,
        [&listen, &remote, profile, plain = old.fn, keeps = std::string_view(word) == "seta"](
            Console& c, const Args& a) {
          const ge::console::Cvar* own = a.size() >= 3 ? c.cvars().find(a[1]) : nullptr;
          // A setting of the window's own, or a line a server sent: the console's word alone.
          if (a.size() < 3 || a.source == ge::console::Source::server ||
              (own != nullptr && (own->flags & ge::console::kCreated) == 0) ||
              (own == nullptr && c.cvars().value_of(a[1]).has_value()))
            return plain(c, a);
          std::string value = a[2];  // every word after the name, as `set` takes it
          for (size_t i = 3; i < a.size(); i++) value.append(" ").append(a[i]);
          const bool bare = !value.empty() && value.find_first_of(" \t;") == std::string::npos;
          const std::string line = a[1] + (bare ? " " + value : " \"" + value + "\"");
          if (c.has_command(a[1])) {
            // `deathmatch` and `coop` are the window's words for the next map.
            if (a[1] != "deathmatch" && a[1] != "coop") return plain(c, a);
            c.execute(line, a.source, a.where);
            return;
          }
          if (!hosted_setting_word(c, listen, remote, *profile, line) || keeps) plain(c, a);
        },
        old.flags);
    con.set_command_related(word, old.related);
  }
}

void add_window_words(ge::console::Console& con, ge::console::ConsoleView& view,
                      client::Listen& listen, Remote& remote, std::string& next_map,
                      const std::function<bool(const std::string& line)>* first,
                      const std::string* profile) {
  using CArgs = ge::console::Args;
  using Con = ge::console::Console;
  con.add_command("map", "map <name>: Plays the map. map arena is the built-in arena.",
                  [&](Con& c, const CArgs& a) {
                    if (a.size() < 2)
                      c.print(listen.map ? "map: " + listen.map->name : "map: none");
                    else
                      next_map = a[1];
                  });

  // The next map's rules, as the classic games keep them: `deathmatch 1; map dm6` hosts a match,
  // `map e1m1` with both 0 (as a window starts, but for nQuake's settings, which start with
  // deathmatch 1) plays the game's single player. A line for the
  // server, read when the next map starts (game_folder.hpp's `start_map`).
  for (const char* word : {"deathmatch", "coop"})
    con.add_command(
        word,
        std::string(word) + " [<value>]: Sets whether the next map is played " +
            (std::string_view(word) == "coop" ? "in coop" : "as deathmatch") +
            ". With deathmatch 0 and coop 0 it is single player, where the game has one.",
        [&listen, word](Con& c, const CArgs& a) {
          if (a.size() >= 2) {
            listen.opt.console.push_back(std::string(word) + " " + a[1]);
            return;
          }
          const bool set = std::string_view(word) == "coop" || client::listen_rules_set(listen.opt);
          c.print("\"" + std::string(word) + "\" is \"" +
                  (set ? client::listen_setting(listen.opt, word, "0")
                       : std::string(client::unasked_rules(listen.opt).substr(11))) +
                  "\"");
        });

  con.add_command(
      "sv", "sv <line>: Sends a line to the server's console.",
      [&, profile](Con& c, const CArgs& a) {
        std::string out;  // the administrator's words first (users, speedjump)
        if (client::listen_admin(listen, a.rest(0), out)) {
          for (size_t at = 0; at < out.size();) {
            const size_t end = std::min(out.find('\n', at), out.size());
            c.print(out.substr(at, end - at));
            at = end + 1;
          }
          return;
        }
        // A setting's name alone is answered with what it is now.
        if (profile != nullptr && !profiles::game_or_home(*profile).module_rules &&
            client::listen_setting_word(c, listen, profiles::game_or_home(*profile).id, a.rest(0)))
          return;
        listen.opt.console.push_back(a.rest(0));
        if (listen.server) listen.rules->console(a.rest(0));
      });

  view.set_chat([&](ge::console::ChatTo to, std::string_view nick, std::string_view text) {
    using ge::console::ChatTo;
    std::string said(text);
    std::erase(said, '"');  // the line goes in quotes
    // One player's line goes to the server as `tell <nick>` (a name, or a client's number).
    const std::string verb = to == ChatTo::team     ? "say_team"
                             : to == ChatTo::nearby ? "say_near"
                             : to == ChatTo::one    ? "tell " + std::string(nick)
                                                    : "say";
    const std::string line = verb + " \"" + said + "\"";
    if (remote.active && remote.watch) {
      con.print("You can't chat while watching a broadcast.");
      return false;
    }
    if (remote.active) {
      remote_command(remote, line);
      return true;
    }
    if (client::listen_command(listen, line)) return true;
    con.print("Nobody is here to read that: chat works in a multiplayer game.");
    return false;
  });

  // A mod's own tint over the view in open air (it stuffs it; a player may type it too).
  con.add_command("v_cshift",
                  "v_cshift <red> <green> <blue> <strength>: Tints the view in open air, each part "
                  "0 to 255. v_cshift 0 0 0 0 clears it.",
                  [&](Con&, const CArgs& a) {
                    for (size_t k = 0; k < 4; k++)
                      listen.cshift[k] = std::clamp(
                          a.size() > k + 1 ? std::atof(a[k + 1].c_str()) : 0.0, 0.0, 255.0);
                  });
  con.set_command_related("v_cshift", "gamma");

  // A setting of the server the window runs (`timelimit 10`) is set there. Any other line the
  // window does not know is `pause`, or goes to Quake II's rules (`use Railgun`, `drop`).
  con.set_unknown([&, first, profile](const CArgs& a) {
    if (first != nullptr && *first && (*first)(a.raw)) return true;
    if (profile != nullptr && hosted_setting_word(con, listen, remote, *profile, a.raw))
      return true;
    if (remote_rules_word(remote, a.raw)) return true;
    std::string said;
    if (!remote.active && client::listen_pause_word(listen, a.raw, said)) {
      if (!said.empty()) con.print(said);
      return true;
    }
    if (client::listen_unknown_word(listen, a.raw)) return true;
    // With no game on, a word of play says what it waits for, not the nearest setting's name.
    if (remote.active || listen.server != nullptr || a.size() == 0) return false;
    if (a[0] == "gamemap" && a.size() > 1) {  // Quake II's other word for a map: a unit starts
      next_map = a[1];
      return true;
    }
    if (std::find(std::begin(kPlayWords), std::end(kPlayWords), a[0]) == std::end(kPlayWords))
      return false;
    con.print(a[0] + " works while you play. Start a map first: map <name>.");
    return true;
  });

  if (profile != nullptr) take_set_words(con, listen, remote, profile);

  // The vote on a setting (engine/server/vote.hpp): to the server joined, else the window's own.
  for (const char* word : {"vote", "yes", "no"})
    con.add_command(word,
                    "vote <setting> <value>: Asks everyone to change a setting for this map. vote "
                    "yes and vote no (or yes and no) answer it; alone, it says what is open.",
                    [&](Con&, const CArgs& a) {
                      std::string line = a[0];
                      if (const std::string rest = a.rest(0); !rest.empty()) line += " " + rest;
                      if (remote.active)
                        remote_command(remote, line);
                      else
                        client::listen_lobby(listen, line);
                    });
}

void wire_team_chat(client::TeamChat& chat, client::Listen& listen, Remote& remote) {
  chat.send = [&listen, &remote](const std::string& line) {
    if (!remote.active) return client::listen_say(listen, line);
    remote_command(remote, line);
    return true;
  };
  chat.teammates = [&listen, &remote] {
    return !remote.active && client::teammate_in_game(client::scores_of(listen));
  };
  chat.scene = [&listen, &remote] {
    return remote.active ? client::point_scene(remote.demo.state) : client::point_scene(listen);
  };
}

namespace {

// "pak0.pk3", "sp_pak2.pk3": what a game numbers its own packs as.
bool is_game_pack(std::string_view file) {
  file = file.substr(0, file.rfind('.'));
  const size_t end = file.find_last_not_of("0123456789");
  return end != file.npos && end + 1 < file.size() && file.substr(0, end + 1).ends_with("pak");
}

}  // namespace

bool keep_fetched_pack(ge::classic::content::SearchPath& files, const std::string& name,
                       std::span<const uint8_t> bytes, std::string& why) {
  namespace fs = std::filesystem;
  const size_t slash = name.find('/');
  const std::string folder = name.substr(0, slash);
  std::string file = slash == std::string::npos ? std::string() : name.substr(slash + 1);
  const auto folded = [](std::string text) {
    for (char& c : text) c = char(std::tolower(uint8_t(c)));
    return text;
  };
  // A map's pack ("baseq3/maps/q3ctfx.pk3") is kept beside its map and opened with it alone.
  bool map_pack = folded(file).starts_with("maps/");
  if (map_pack) file.erase(0, 5);
  bool plain =
      file.size() > 4 && file.ends_with(".pk3") && file.front() != '_' && file.front() != '.';
  for (const char c : file)
    plain = plain && (std::isalnum(uint8_t(c)) != 0 || c == '-' || c == '_' || c == '.');
  // The folder on disk: where a mounted source of that game's name lies.
  fs::path home;
  std::string game;
  for (const ge::vfs::Source& source : files.vfs.sources) {
    if (source.game.empty() || folded(source.game) != folded(folder)) continue;
    game = source.game;
    home = source.kind == ge::vfs::SourceKind::directory ? fs::path(source.path)
                                                         : fs::path(source.path).parent_path();
  }
  if (home.empty() || !plain) {
    why = "it is no pack of this game's folder";
    return false;
  }
  home = ge::classic::content::kept_path(home.string());
  // Its own of that name is another version (what is held is never fetched): the server's is kept
  // beside it, under a version's name, and read only on a server that plays it. A map's pack then
  // goes among the game's packs. The game's own packs have no versions.
  fs::path at = map_pack ? home / "maps" / file : home / file;
  std::error_code ec;
  bool there = fs::exists(at, ec);
  for (const ge::vfs::Source& source : files.vfs.sources) {
    if (folded(source.game) != folded(folder)) continue;
    const fs::path held(source.path);
    there = there || (source.kind == ge::vfs::SourceKind::directory
                          ? map_pack && fs::exists(held / "maps" / file, ec)
                          : !map_pack && folded(held.filename().string()) == folded(file));
  }
  if (ge::gen3::Pack pack;
      there && !is_game_pack(folded(file)) && ge::gen3::pack_of_zip({}, "", bytes, pack)) {
    file = ge::classic::content::map_version_name(
               (map_pack ? "maps-" : "") + folded(file.substr(0, file.size() - 4)), pack.id) +
           ".pk3";
    map_pack = false;
    at = home / file;
    there = fs::exists(at, ec);
  }
  if (there) {
    why = "a file of that name is there already";
    return false;
  }
  const std::string map_file = "maps/" + folded(file.substr(0, file.size() - 4)) + ".bsp";
  if (map_pack) {
    ge::vfs::SearchPath pack;
    if (!ge::vfs::open_map_pack(name, std::vector<uint8_t>(bytes.begin(), bytes.end()), map_file,
                                &pack, &why)) {
      why = "it does not open as the map's pack (" + why + ")";
      return false;
    }
    fs::create_directories(at.parent_path(), ec);
  } else if (!ge::vfs::add_archive(&files.vfs, at.generic_string(),
                                   std::vector<uint8_t>(bytes.begin(), bytes.end()), game, &why)) {
    why = "it does not open as a pack (" + why + ")";
    return false;
  }
  // Written beside the game's packs under another name first, so a write cut short leaves no
  // pack behind; the next start mounts it from there.
  fs::path part = at;
  part += ".part";
  {
    std::ofstream out(part, std::ios::binary | std::ios::trunc);
    out.write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
    out.flush();
    if (!out.good()) ec = std::make_error_code(std::errc::io_error);
  }
  if (!ec) fs::rename(part, at, ec);
  if (ec) {
    fs::remove(part, ec);
    if (!map_pack) files.vfs.sources.pop_back();
    why = "it could not be written to the game's folder";
    return false;
  }
  if (map_pack)
    ge::classic::content::refresh_map_pack(files, map_file);
  else
    ge::classic::content::rank_archives(files);  // a server's packs come in no order
  return true;
}

// Whether the server's game folder `gamedir` is the window's own game: none named, the game's own
// or its base folder, or a folder the install does not hold (a QuakeWorld server with no
// mod names `qw`, which few hold): then what it sends is kept in, and read from, the game the
// window plays, so the level finds it. Only a mod the player has is a folder of its own.
static bool own_game_dir(const std::string& basedir, const std::string& gamedir,
                         const std::string& game, std::string_view base) {
  if (gamedir.empty() || gamedir == game || gamedir == base) return true;
  return basedir.empty() || ge::classic::content::on_disk_any_case(basedir, gamedir).empty();
}

void wire_remote_files(Remote& remote, ge::classic::content::SearchPath& files,
                       const std::string& basedir, const std::string& game,
                       const std::string& profile, bool& locs_fetched) {
  const auto content = [&profile]() -> const ge::classic::content::Profile& {
    return profiles::content_of(profiles::game_or_home(profile));
  };
  remote.read_file =
      [&files, &basedir, &game, content,
       other = std::make_shared<std::pair<std::string, ge::classic::content::SearchPath>>()](
          const std::string& gamedir, const std::string& path) {
        std::vector<uint8_t> store;
        const ge::classic::content::SearchPath* from = &files;
        if (!own_game_dir(basedir, gamedir, game, content().base_dir)) {
          if (other->first != gamedir || other->second.multiplayer != files.multiplayer) {
            std::string why;
            other->first.clear();
            other->second = {};
            if (!ge::classic::content::open_game_dir(basedir, gamedir, other->second, why,
                                                     content(), files.multiplayer))
              return store;
            other->first = gamedir;
          }
          from = &other->second;
        }
        const std::span<const uint8_t> got = ge::classic::content::find_sound(*from, path, store);
        return std::vector<uint8_t>(got.begin(), got.end());
      };
  remote.packs_from = &files.vfs;
  remote.pure_files = &files.pure;
  remote.keep_pack = [&files](const std::string& name, std::span<const uint8_t> bytes,
                              std::string& why) {
    return keep_fetched_pack(files, name, bytes, why);
  };
  remote.held = ge::classic::content::held_in_folder(
      [&files] { return ge::classic::content::kept_path(files.folder); });
  // A map's other versions, kept hidden in the window's game folder (map_versions.hpp).
  namespace cc = ge::classic::content;
  remote.map_versions = [&files](const std::string& map) {
    return cc::stored_versions(cc::kept_path(files.folder), map);
  };
  remote.keep_version = [&files](const std::string& map, uint32_t sum,
                                 const std::vector<uint8_t>& bytes) {
    std::string why;
    const std::string path = cc::keep_version(files, map, sum, bytes, why);
    if (path.empty()) ge::core::output::status("shooters_edge: " + why);
    return path;
  };
  remote.use_map = [&files](const std::string& map, const std::string& version) {
    cc::choose_version(files, map, version);
  };
  remote.remembered = [&files](const std::string& server, const std::string& map) {
    return cc::remembered_key(cc::kept_path(files.folder), server, map);
  };
  remote.keep_choice = [&files](const std::string& server, const std::string& map, uint32_t sum) {
    cc::keep_choice(cc::kept_path(files.folder), server, map, sum);
  };
  // A map fetched file by file kept as its map pack (`cl_map_pack`): the keeper knows the map
  // being joined and whether its own file was fetched.
  const auto keeper = std::make_shared<cc::MapPackKeeper>();
  remote.map_begins = [keeper](const std::string& map_file) {
    cc::map_pack_begins(*keeper, map_file);
  };
  remote.keep_file = [&remote, &files, &basedir, &game, content, &locs_fetched, keeper](
                         const std::string& gamedir, const std::string& path,
                         const std::vector<uint8_t>& bytes, const ge::vfs::ArchiveOrigin* origin) {
    if (path.starts_with("locs/")) locs_fetched = true;
    const std::string base(content().base_dir);
    const bool ours = own_game_dir(basedir, gamedir, game, base);
    cc::KeptDownload kept;
    std::string why;
    const bool pack =
        ours && origin == nullptr && remote.setting && remote.setting("cl_map_pack") == "1";
    if (pack && cc::keep_in_map_pack(files, *keeper, path, bytes, &kept, why)) return;
    if (!why.empty()) ge::core::output::status("shooters_edge: " + why);  // kept loose instead
    if (!cc::keep_download(files, basedir, base, gamedir, ours, path, bytes, origin, &kept, why)) {
      ge::core::output::status("shooters_edge: " + why);
      return;
    }
    // A map pack the server sent whole: opened at once, so its map is read out of it.
    if (const std::string_view stem = ge::vfs::map_pack_stem(path); ours && !stem.empty())
      cc::refresh_map_pack(files, std::string(stem) + ".bsp");
  };
}

}  // namespace shooters_edge::net
