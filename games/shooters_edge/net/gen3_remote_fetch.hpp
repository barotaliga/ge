// WHAT A JOINED WINDOW LACKS OF THE LEVEL, for every game of the third generation: the packs the
// server's system info names, and the level's map from the server's map repositories.
//
// A PACK THE WINDOW LACKS is fetched down the game's own connection, one at a time, handed to
// `Remote::keep_pack` (the game's folder and the search path), and the level is asked for again
// with the packs then held (`donedl`). Until then nothing of the level is read. A pack the server
// will not send, or one that cannot be kept, ends the join in words, unless the window holds the
// level's map all the same: then the match is played without that pack. `cl_allowdownload 0`
// fetches nothing. A pack of a mod's folder the window has not open is never fetched: the player is
// told how to start the mod.
//
// A SERVER THAT CHECKS PACKS gets the window's proof (`client_prove`) only once nothing is left to
// fetch: sent before, it lacks the packs still to come and the server puts the player out.
//
// A LEVEL PLAYED OUT OF ITS MAP PACK (the system info's `sv_mapPack`, the pack listed under its
// alias "<folder>/maps-<name>") is held when the zip pack beside the map is, mounted or not.
//
// THE MAP REPOSITORIES (`sv_mapRepo`, genres/shooter/map_repo.hpp) are asked first for a map the
// window lacks (`cl_map_repo`, on unless 0), so the server's link is spared the map.
//
// The state (`Gen3Fetching`) is part of the game's join (gen3_remote.hpp); the templates take
// the kit's client end over the game's own end game.
//
// ge:summary A joined third-generation game's packs and map fetched, kept and told: the
// ge:summary connection's downloads, map packs, map repositories, the loading foot,
// ge:summary the connecting screen
// ge:keywords gen3-remote packs download cl_allowdownload donedl keep_pack map-pack sv_mappack
// ge:keywords sv_maprepo cl_map_repo cl_downloadname gen3_window_packs gen3_kept_pack_name
// ge:keywords gen3_repo_start gen3_ask_packs gen3_unproved_words loading-foot join-shown
// ge:skill net gen3
// ge:test tests/shooters_edge_q3_packs_test.cpp tests/shooters_edge_q3_remote_servers_test.cpp
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "gen3/client_end.hpp"
#include "gen3/oob.hpp"
#include "gen3/packs.hpp"
#include "shooter/map_repo.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/client/join/join_shown.hpp"
#include "shooters_edge/net/gen3_host.hpp"
#include "shooters_edge/net/gen3_remote_versions.hpp"
#include "shooters_edge/net/remote.hpp"
#include "vfs/search.hpp"
#include "vfs/zip.hpp"

namespace shooters_edge::net {

struct Gen3Fetching {
  std::string loading;  // the map named by the game state, for the loading screen's foot
  // Packs the level needs that the window lacks, the one being fetched first; and those asked
  // for since the join, so one the server's list still wants after it came is not asked again.
  std::vector<std::string> fetching, fetched;
  // Packs the server would not send, played without: never asked for again on this server.
  std::vector<std::string> unsent;
  // The level's map fetched from the server's map repositories (gen3_repo_start), and the game
  // folder the server names (its `fs_game`), which what came is kept under.
  ge::shooter::MapRepoFetch repo;
  std::string repo_game;
  Gen3Sites sites;  // the player's own map sites (gen3_remote_versions.hpp)
  // The file coming down the connection as the connecting screen times it: its name and the
  // join's clock when it was first seen coming.
  std::string fetch_seen;
  int64_t fetch_since_us = 0;
  // The fetch as the window's settings last had it (`cl_downloadname` and its three beside).
  struct ToldFetch {
    std::string name;
    int32_t size = 0, count = 0;
  } told_fetch;
};

// How a step of the join ends it, gathered while the step's events are read.
struct Gen3Over {
  std::string refused, dropped;  // the server's words to a handshake, and why the join is over
  bool gone = false;
  bool banner = false;  // the game broke the link off itself: told between rows of stars

  void break_off(std::string why) {
    dropped = std::move(why);
    banner = gone = true;
  }
};

namespace gen3_remote_detail {

inline std::string lower(std::string_view text) {
  std::string out(text);
  for (char& c : out) c = c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c;
  return out;
}

// The pack endings a client of these games mounts: zips.
inline constexpr std::array<std::string_view, 3> kZipEndings = {".pk3", ".pkz", ".zip"};

// The window holds the level named by the game state, in a pack or loose.
inline bool holds_level(const Remote& r, const Gen3Fetching& q) {
  return r.packs_from != nullptr &&
         ge::vfs::find(*r.packs_from, "maps/" + q.loading + ".bsp") != nullptr;
}

}  // namespace gen3_remote_detail

// The packs the window holds for the level on `map`: its mounted ones and, for a level played out
// of its map pack when no mounted pack holds the map, the zip pack beside the map that does
// (listed at the mount, or written since in a game folder mounted).
inline std::vector<ge::gen3::Pack> gen3_window_packs(const ge::gen3::PackGame& game,
                                                     const Remote& r, std::string_view system_info,
                                                     std::string_view map) {
  using gen3_remote_detail::lower;
  std::vector<ge::gen3::Pack> packs;
  if (r.packs_from == nullptr) return packs;
  const ge::vfs::SearchPath& files = *r.packs_from;
  packs = ge::gen3::packs_mounted(game, files);
  if (map.empty() || ge::gen3::packet_info_value(system_info, "sv_mapPack").empty()) return packs;
  const std::string file = "maps/" + lower(map) + ".bsp";
  if (ge::vfs::find(files, file) != nullptr) return packs;  // a mounted pack's map
  // The map's pack beside it: one the mount listed, else one written since in a game folder
  // (the folders mounted, the last first), as the window opens it with its map.
  for (const std::string_view ending : gen3_remote_detail::kZipEndings) {
    const std::string name = "maps/" + lower(map) + std::string(ending);
    std::vector<std::vector<uint8_t>> candidates;
    std::string why;
    if (const ge::vfs::FileRef* at = ge::vfs::find(files, name); at != nullptr) {
      std::vector<uint8_t> bytes;
      if (ge::vfs::read(files, *at, &bytes, &why)) candidates.push_back(std::move(bytes));
    }
    for (size_t n = files.sources.size(); n-- > 0;) {
      const ge::vfs::Source& source = files.sources[n];
      if (source.kind != ge::vfs::SourceKind::directory) continue;
      const std::filesystem::path on_disk =
          ge::classic::content::on_disk_any_case(source.path, name);
      std::error_code ec;
      if (on_disk.empty() || !std::filesystem::is_regular_file(on_disk, ec)) continue;
      std::ifstream in(on_disk, std::ios::binary);
      candidates.emplace_back(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    }
    for (const std::vector<uint8_t>& bytes : candidates) {
      ge::vfs::Zip zip;
      ge::gen3::Pack pack;
      if (!ge::vfs::read_zip(bytes, &zip, &why) || ge::vfs::zip_find(zip, file) == nullptr ||
          !ge::gen3::pack_of_zip(game, "maps/" + lower(map), bytes, pack))
        continue;
      packs.push_back(std::move(pack));
      return packs;
    }
  }
  return packs;
}

// The name a fetched pack is kept under (`Remote::keep_pack`): the level's map pack, fetched under
// its alias, as "<folder>/maps/<map>.pk3" beside the map, where it is opened with the map alone;
// any other as it was asked for.
inline std::string gen3_kept_pack_name(std::string_view system_info, std::string_view map,
                                       const std::string& fetched) {
  using gen3_remote_detail::lower;
  if (ge::gen3::packet_info_value(system_info, "sv_mapPack").empty() || map.empty()) return fetched;
  const std::string_view of = ge::gen3::map_pack_of_alias(fetched);
  if (of.empty() || lower(of) != lower(map)) return fetched;
  const size_t slash = fetched.find('/');
  if (slash == std::string::npos) return fetched;
  return fetched.substr(0, slash) + "/maps/" + lower(map) + ".pk3";
}

// The level's map asked of the repositories the server names, when the window lacks it. True when
// the fetch started.
inline bool gen3_repo_start(const ge::gen3::PackGame& game, Remote& r, Gen3Fetching& q,
                            std::string_view system_info, std::vector<std::string>& said) {
  using gen3_remote_detail::lower;
  ge::shooter::map_repo_cancel(q.repo);
  q.repo = {};
  q.repo_game = ge::gen3::packet_info_value(system_info, "fs_game");
  const std::string told = ge::gen3::packet_info_value(system_info, "sv_mapRepo");
  if (told.empty() || q.loading.empty() || !r.keep_file || r.packs_from == nullptr) return false;
  if (r.setting && r.setting("cl_map_repo") == "0") return false;
  // Held already: the map in a mounted pack or loose, or its pack beside it.
  if (ge::vfs::find(*r.packs_from, "maps/" + lower(q.loading) + ".bsp") != nullptr ||
      gen3_window_packs(game, r, system_info, q.loading).size() >
          ge::gen3::packs_mounted(game, *r.packs_from).size())
    return false;
  std::string folder;
  std::vector<ge::shooter::MapRepo> repos;
  if (!ge::shooter::read_map_repo_told(told, &folder, &repos)) return false;
  ge::shooter::map_repo_start(q.repo, std::move(repos), std::move(folder), lower(q.loading), {},
                              double(r.now_us) * 1e-6);
  if (q.repo.state != ge::shooter::MapRepoState::running) {
    q.repo = {};
    return false;
  }
  said.push_back("Fetching " + q.loading + " from the server's map repository");
  return true;
}

// One step of that fetch; true once it is over, what came kept in the game folder
// (`Remote::keep_file`), or none and why said: the server's packs are asked for then.
inline bool gen3_repo_step(Remote& r, Gen3Fetching& q, std::vector<std::string>& said) {
  if (!ge::shooter::map_repo_step(q.repo, double(r.now_us) * 1e-6)) return false;
  const ge::shooter::MapRepoFetch done = std::exchange(q.repo, {});
  for (const std::string& line : done.said) said.push_back(line);
  std::string name, why;
  std::vector<uint8_t> bytes;
  if (ge::shooter::map_repo_file(done, &name, &bytes, &why)) {
    r.keep_file(q.repo_game, name, bytes, nullptr);
    said.push_back(q.loading + " came from " + ge::shooter::map_repo_page(done));
  } else {
    said.push_back("No map repository gave " + q.loading + " (" +
                   (done.error.empty() ? why : done.error) + "): the server's own packs instead");
  }
  return true;
}

namespace gen3_remote_detail {

// The packs the window now holds, told the end: what it proves to a server that checks them.
template <class EG>
void hold_packs(const ge::gen3::PackGame& game, const Remote& r, ge::gen3::ClientEnd<EG>& end) {
  end.config.packs.packs = ge::gen3::packs_mounted(game, *r.packs_from);
  ge::gen3::packs_want(end.config.packs.packs, *r.packs_from, "");
}

template <class EG>
void fetch_next(Gen3Fetching& q, ge::gen3::ClientEnd<EG>& end, std::vector<std::string>& said) {
  ge::gen3::client_fetch(end, q.fetching.front());
  said.push_back("Fetching " + q.fetching.front() + " from the server");
}

// A pack the server would not send while the window holds no such level: told as the join ends,
// with what the player can do.
inline std::string refused_words(const Gen3Fetching& q) {
  std::string why = q.sites.refused_why;
  while (!why.empty() && (why.back() == '.' || why.back() == '\n')) why.pop_back();
  const std::string& name = q.sites.refused;
  const size_t slash = name.find('/');
  return "The server will not send " + name + ": " + why +
         (q.sites.asked_for == q.loading ? ", and none of your map sites (cl_map_sources) has it"
                                         : std::string()) +
         ". To play here, put " + name.substr(slash + 1) + " in your " + name.substr(0, slash) +
         " folder.";
}

}  // namespace gen3_remote_detail

namespace gen3_remote_detail {

// The pack `name` ("osp/zz-osp.pk3") is of a game folder the window has open: another's (a mod's
// the server plays) has no place here, neither to be kept in nor to be read from.
inline bool folder_open(const Remote& r, std::string_view name) {
  const std::string folder = lower(name.substr(0, name.find('/')));
  return std::any_of(r.packs_from->sources.begin(), r.packs_from->sources.end(),
                     [&](const ge::vfs::Source& s) { return lower(s.game) == folder; });
}

// What to do about a mod the server plays that this game was not started with.
inline std::string mod_words(const std::string& pack) {
  const std::string folder = pack.substr(0, pack.find('/'));
  return "The server plays the mod " + folder +
         ", and your game runs without it. Put the mod's folder, " + folder +
         ", beside the game's own, choose it under MODS in the main menu, then join again.";
}

}  // namespace gen3_remote_detail

// What a player can do who was put out (`dropped` the server's words) because his files are not the
// server's: the packs it reads from that he lacks, and where each is from. "" when it was another
// reason, or he lacks none.
inline std::string gen3_unproved_words(const ge::gen3::PackGame& game, const Remote& r,
                                       std::string_view system_info, std::string_view map,
                                       std::string_view dropped) {
  // The classic servers' two ways to say it, and ours (gen3/server_end_impl.hpp).
  constexpr std::array<std::string_view, 3> kUnproved = {"Unpure client", "validate pure client",
                                                         "This server checks game files"};
  if (std::none_of(kUnproved.begin(), kUnproved.end(),
                   [&](std::string_view w) { return dropped.find(w) != dropped.npos; }))
    return {};
  if (r.packs_from == nullptr) return {};
  std::string own, other, mod;
  for (const ge::gen3::NamedPack& pack :
       ge::gen3::packs_unheld(system_info, gen3_window_packs(game, r, system_info, map))) {
    const std::string file = pack.name + std::string(ge::gen3::kPackEnding);
    if (!gen3_remote_detail::folder_open(r, file)) {
      mod = file;
      continue;
    }
    std::string& list = game.stock(pack.name) ? own : other;
    list += (list.empty() ? "" : ", ") + file;
  }
  std::string words;
  if (!mod.empty()) words += " " + gen3_remote_detail::mod_words(mod);
  if (!own.empty())
    words += " The server wants " + own + ", which your game does not have. Install " +
             (game.own_packs_from.empty() ? std::string("the game's last update")
                                          : std::string(game.own_packs_from)) +
             ", then join again.";
  if (!other.empty())
    words += " The server wants " + other + ", which you do not have. " +
             (r.setting && r.setting("cl_allowdownload") == "0"
                  ? "Set cl_allowdownload to 1 to fetch what is missing, then join again."
                  : "Ask the people who run the server where to get it.");
  return words;
}

// Packs the level needs and the window lacks, asked for before anything of the level is read.
template <class EG>
void gen3_ask_packs(const ge::gen3::PackGame& game, Remote& r, Gen3Fetching& q,
                    ge::gen3::ClientEnd<EG>& end, const std::string& system, Gen3Over& over,
                    std::vector<std::string>& said) {
  if (!r.keep_pack || r.packs_from == nullptr) {
    ge::gen3::client_prove(end);
    return;
  }
  q.fetching = ge::gen3::packs_missing(game, system, gen3_window_packs(game, r, system, q.loading));
  for (const std::string& name : q.fetching)
    if (std::find(q.fetched.begin(), q.fetched.end(), name) != q.fetched.end())
      over.break_off("The server's " + name + " is not the one it sent");
  // One the server would not send is not asked for twice.
  std::erase_if(q.fetching, [&](const std::string& name) {
    return std::find(q.unsent.begin(), q.unsent.end(), name) != q.unsent.end();
  });
  // A mod's pack has no folder here to be kept in: it is played without, as far as the server lets.
  if (const auto mod = std::find_if(
          q.fetching.begin(), q.fetching.end(),
          [&](const std::string& name) { return !gen3_remote_detail::folder_open(r, name); });
      mod != q.fetching.end() && !over.gone) {
    const std::string words = gen3_remote_detail::mod_words(*mod);
    if (gen3_remote_detail::holds_level(r, q))
      said.push_back(words);
    else
      over.break_off(words);
    std::erase_if(q.fetching, [&](const std::string& name) {
      return !gen3_remote_detail::folder_open(r, name);
    });
  }
  // cl_allowdownload 0 fetches nothing: the level is played out of the window's own packs when
  // it is in them, and the join ends in words when not.
  const bool sends = !r.setting || r.setting("cl_allowdownload") != "0";
  // What the server will not be asked for, and a level nobody names a pack of: the player's map
  // sites first; this is come back to when they are done.
  if (!over.gone && (q.fetching.empty() || !sends) &&
      gen3_sites_start(game, r, q.sites, system, q.loading,
                       gen3_window_packs(game, r, system, q.loading), said)) {
    q.fetching.clear();
    return;
  }
  if (!q.fetching.empty() && !over.gone && !sends) {
    if (!gen3_remote_detail::holds_level(r, q)) {
      over.break_off("The server plays " + q.loading + " out of " + q.fetching.front() +
                     ", which this game does not have. Set cl_allowdownload to 1 to fetch it.");
    } else {
      std::string lacked;
      for (const std::string& name : q.fetching) lacked += (lacked.empty() ? "" : ", ") + name;
      said.push_back("The server reads packs this game does not have: " + lacked +
                     ". The match may differ from the server's.");
      said.push_back("Set cl_allowdownload to 1 to fetch them, or get them elsewhere.");
    }
    q.fetching.clear();
  }
  if (over.gone) return;
  // A level told again (a server may send its game state twice) while a pack it still wants comes
  // down: that one goes on. Asked for again, a server opens it anew after it read our words for the
  // blocks already in, then waits for them for good and sends the same blocks over and over.
  const auto coming = std::find(q.fetching.begin(), q.fetching.end(), end.fetch.name);
  if (coming != q.fetching.end())
    std::rotate(q.fetching.begin(), coming, coming + 1);
  else if (!q.fetching.empty())
    gen3_remote_detail::fetch_next(q, end, said);
  else
    ge::gen3::client_prove(end);  // the level is played with what is held
}

// The level asked for again with what the window has, or the join over when it has no such level:
// the packs the server would not send, and the player's map sites asked, are behind it.
template <class EG>
void gen3_play_without(const ge::gen3::PackGame& game, const Remote& r, Gen3Fetching& q,
                       ge::gen3::ClientEnd<EG>& end, Gen3Over& over) {
  if (!gen3_remote_detail::holds_level(r, q)) {
    over.break_off(gen3_remote_detail::refused_words(q));
    return;
  }
  q.sites.refused.clear();
  if (!q.fetched.empty()) gen3_remote_detail::hold_packs(game, r, end);
  ge::gen3::client_command(end, "donedl");
}

// The server will not send the pack asked for (`why` its words): it ends the join only when the
// level is in none of the window's own and on none of the player's map sites; a server's extra pack
// of programs or looks is played without.
template <class EG>
void gen3_pack_refused(const ge::gen3::PackGame& game, Remote& r, Gen3Fetching& q,
                       ge::gen3::ClientEnd<EG>& end, const std::string& why, Gen3Over& over,
                       std::vector<std::string>& said) {
  const std::string name = q.fetching.front();
  if (q.sites.refused.empty()) q.sites.refused = name, q.sites.refused_why = why;
  if (gen3_remote_detail::holds_level(r, q))
    said.push_back("The server will not send " + name + ", so the match is played without it");
  q.unsent.push_back(name);
  q.fetching.erase(q.fetching.begin());
  if (!q.fetching.empty()) {
    gen3_remote_detail::fetch_next(q, end, said);
    return;
  }
  const std::string system = end.stream.game.strings[size_t(ge::gen3::kCsSystemInfo)];
  if (gen3_sites_start(game, r, q.sites, system, q.loading,
                       gen3_window_packs(game, r, system, q.loading), said))
    return;
  gen3_play_without(game, r, q, end, over);
}

// The player's map sites are done: the level again with the pack they gave, or as it can be played
// without.
template <class EG>
void gen3_sites_over(const ge::gen3::PackGame& game, Remote& r, Gen3Fetching& q,
                     ge::gen3::ClientEnd<EG>& end, const std::string& system, bool came,
                     Gen3Over& over, std::vector<std::string>& said) {
  if (came) {
    q.sites.refused.clear();
    gen3_remote_detail::hold_packs(game, r, end);
    ge::gen3::client_command(end, "donedl");
    return;
  }
  const bool held = gen3_remote_detail::holds_level(r, q);
  if (held)
    said.push_back("None of your map sites (cl_map_sources) has the server's version of " +
                   q.loading +
                   ". You play yours, which may differ. Ask the people who run the "
                   "server where theirs is from.");
  else
    r.map_nowhere = map_nowhere_words(q.loading, true, true, q.loading + ".pk3");
  if (!q.sites.refused.empty())
    gen3_play_without(game, r, q, end, over);
  else
    gen3_ask_packs(game, r, q, end, system, over, said);
}

// The pack asked for is whole in `end.fetch`: kept, and the next asked for, or the level again.
template <class EG>
void gen3_pack_came(const ge::gen3::PackGame& game, Remote& r, Gen3Fetching& q,
                    ge::gen3::ClientEnd<EG>& end, const std::string& system, Gen3Over& over,
                    std::vector<std::string>& said) {
  const std::string name = q.fetching.front();
  std::string why;
  if (!r.keep_pack(gen3_kept_pack_name(system, q.loading, name), end.fetch.bytes, why)) {
    over.break_off(name + " came but was not kept: " + why);
    return;
  }
  said.push_back("Fetched " + name + " (" + std::to_string(end.fetch.bytes.size() / 1024) +
                 " KiB)");
  q.fetched.push_back(name);
  q.fetching.erase(q.fetching.begin());
  if (!q.fetching.empty()) {
    gen3_remote_detail::fetch_next(q, end, said);
  } else {  // all in: the level again, told the packs now held
    gen3_remote_detail::hold_packs(game, r, end);
    ge::gen3::client_command(end, "donedl");
  }
}

// The pack coming down, its size and the bytes held, written into the window's settings when
// they moved, for a connect screen that reads them.
template <class EG>
void gen3_tell_fetch(Remote& r, Gen3Fetching& q, const ge::gen3::ClientEnd<EG>& end) {
  if (!r.told) return;
  const auto& f = end.fetch;
  const std::string name = q.fetching.empty() || f.name.empty() ? std::string() : f.name;
  const int32_t size = name.empty() ? 0 : std::max(f.size, 0);
  const int32_t count = name.empty() ? 0 : int32_t(f.bytes.size());
  Gen3Fetching::ToldFetch& was = q.told_fetch;
  if (name != was.name) {
    r.told("cl_downloadname", name);
    r.told("cl_downloadtime", name.empty() ? "0" : std::to_string(r.now_us / 1000));
  }
  if (size != was.size) r.told("cl_downloadsize", std::to_string(size));
  if (count != was.count) r.told("cl_downloadcount", std::to_string(count));
  was = {name, size, count};
}

// The line at the console's foot while a server is joined: the pack coming down the connection
// with the share of it that has come (`progress` 0..1; -1 while its size is unknown), else the
// level being loaded; "" once the match plays.
template <class EG>
std::string gen3_remote_foot(const Gen3Fetching& q, const Gen3Join<EG>* join, double& progress) {
  progress = -1;
  if (join == nullptr) return {};
  using Stage = ge::gen3::ClientStage;
  if (const auto& pack = join->end.fetch; !pack.name.empty()) {
    if (pack.size > 0)
      progress = std::clamp(double(pack.bytes.size()) / double(pack.size), 0.0, 1.0);
    return pack.name;  // the console draws the bar and the share after it
  }
  if (join->end.stage != Stage::connected && join->end.stage != Stage::primed) return {};
  return q.loading.empty() ? "Loading..." : "Loading " + q.loading + "...";
}

// The way in as the game's connecting screen shows it (client/join/join_shown.hpp), the server
// named `server`, at the join's clock `now_us`: the step and its requests, the level once named,
// the file coming; false once the level's own picture takes over (or nothing is joined).
template <class EG>
bool gen3_join_shown(Gen3Fetching& q, const Gen3Join<EG>* join, const std::string& server,
                     int64_t now_us, client::JoinShown& shown) {
  if (join == nullptr) return false;
  using Stage = ge::gen3::ClientStage;
  using Step = client::JoinShown::Step;
  const ge::gen3::ClientEnd<EG>& end = join->end;
  shown = {};
  shown.server = server;
  shown.map = q.loading;
  shown.asked = end.tries;
  if (end.stage <= Stage::connecting) shown.answer = join->answered;
  if (join->dialling || end.stage <= Stage::asking) {
    shown.step = Step::challenge;
  } else if (end.stage == Stage::connecting) {
    shown.step = Step::connection;
  } else if (end.stage == Stage::active) {
    return false;
  } else {
    shown.step = Step::level;
  }
  const auto& pack = end.fetch;
  if (pack.name != q.fetch_seen) q.fetch_seen = pack.name, q.fetch_since_us = now_us;
  if (!pack.name.empty()) {
    shown.file = pack.name;
    shown.got = int64_t(pack.bytes.size());
    shown.size = pack.size;
    shown.for_s = double(now_us - q.fetch_since_us) / 1e6;
    return true;
  }
  // The level named and nothing coming: its own loading picture is drawn from here on.
  return shown.step != Step::level || q.loading.empty();
}

}  // namespace shooters_edge::net
