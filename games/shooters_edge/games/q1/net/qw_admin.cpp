// The administrator's words on the QuakeWorld endpoint (qw_admin.hpp states them).
//
// ge:summary users, status, the player aids' grants and rcon on the QuakeWorld endpoint
// ge:keywords qw_admin users status speedjump aimhelp rjump player-aids rcon grant
// ge:skill net shooter
// ge:test tests/shooters_edge_qw_admin_test.cpp
#include "shooters_edge/games/q1/net/qw_admin.hpp"
#include "shooters_edge/games/q1/net/qw_fraglog.hpp"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <utility>
#include <vector>

#include "console/console.hpp"
#include "core/num.hpp"
#include "core/num_text.hpp"
#include "net/sha1.hpp"
#include "quakec/text.hpp"
#include "server/admission.hpp"
#include "server/lrcon.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/games/q1/net/q1_join.hpp"
#include "shooters_edge/net/protocol.hpp"
#include "shooters_edge/net/remote.hpp"

namespace shooters_edge::net {

namespace pg = ge::quakec;

const ge::server::AidKind kAids[] = {
    {"speedjump", "easy jump", "*speedjump", "0.8", true},
    {"aimhelp", "aim help", "*aimhelp", "1", false},
    {"rjump", "rocket jump helper", "*rjump", "1", false},
};

std::span<const ge::server::AidKind> qw_aids() { return kAids; }

namespace {

namespace gsv = ge::server;

const gsv::AidKind& speedjump_kind() { return kAids[0]; }
const gsv::AidKind& aimhelp_kind() { return kAids[1]; }

int frags_of(const QwServer& s, int slot) {
  return s.clients[slot].rules_active ? static_cast<int>(s.game->world.clients[slot].numbers.frags)
                                      : 0;
}

float server_share(const QwServer& s) { return s.game->sv.set.move.speedjump; }

bool cvar_on(const QwServer& s, const char* name) {
  const ge::console::Cvar* v = s.game->cvars.find(name);
  return v != nullptr && v->on();
}

std::string leeway_text(const QwServer& s) {
  const sh::ServerSettings& set = s.game->sv.set;
  return gsv::aid_share_text(set.aimhelp_x) + " across, " + gsv::aid_share_text(set.aimhelp_y) +
         " up and down";
}

// What seat `slot` has of `kind`: how it is allowed and how it is used.
gsv::AidSeat seat_aid(const QwServer& s, int slot, const gsv::AidKind& kind) {
  const QwClient& c = s.clients[slot];
  gsv::AidSeat a;
  a.kind = &kind;
  const std::string granted = info_get(c.userinfo, kind.key);
  a.granted = !granted.empty();
  const std::string name = kind.name;
  if (name == "speedjump") {
    if (a.granted)
      a.allowed = "granted " + granted;
    else if (server_share(s) > 0)
      a.allowed = "on for all at " + gsv::aid_share_text(server_share(s));
    if (info_get(c.userinfo, "cl_speedjump") == "1") a.used = "cl_speedjump 1";
  } else if (name == "aimhelp") {
    if (a.granted) a.allowed = "granted, " + leeway_text(s);
    const int helped = static_cast<size_t>(slot) < s.game->sv.clients.size()
                           ? s.game->sv.clients[slot].aim_helped
                           : 0;
    if (helped > 0)
      a.used = std::to_string(helped) + " shot" + (helped == 1 ? "" : "s") + " helped";
  } else if (name == "rjump") {
    if (a.granted)
      a.allowed = "granted";
    else if (cvar_on(s, "sv_rjump") || cvar_on(s, "sv_rrjump"))
      a.allowed = "on for all";
  } else if (a.granted) {
    a.allowed = "granted " + granted;
  }
  return a;
}

gsv::UserRow user_row(const QwServer& s, int slot) {
  const QwClient& c = s.clients[slot];
  gsv::UserRow r;
  r.userid = c.userid;
  r.frags = frags_of(s, slot);
  r.name = c.name;
  r.spectator = c.spectator;
  r.bot = c.local && !info_get(c.userinfo, "*bot").empty();
  for (const gsv::AidKind& k : kAids) {
    gsv::AidSeat a = seat_aid(s, slot, k);
    if (!a.allowed.empty() || !a.used.empty()) r.aids.push_back(std::move(a));
  }
  return r;
}

std::vector<gsv::UserRow> user_rows(const QwServer& s) {
  std::vector<gsv::UserRow> rows;
  for (int i = 0; i < sh::kMaxClients; i++)
    if (s.clients[i].state != ConnState::free) rows.push_back(user_row(s, i));
  return rows;
}

std::string pad(std::string s, size_t width) {
  if (s.size() < width) s.append(width - s.size(), ' ');
  return s;
}

std::string pad_left(const std::string& s, size_t width) {
  return s.size() < width ? std::string(width - s.size(), ' ') + s : s;
}

std::string address_column(const QwClient& c) {
  if (c.local) return info_get(c.userinfo, "*bot").empty() ? "local" : "bot";
  return gn::to_string(c.address);
}

// An aid's grants: who has it, and how to give it.
std::string aid_list(const QwServer& s, const gsv::AidKind& kind) {
  std::string t;
  int n = 0;
  for (int i = 0; i < sh::kMaxClients; i++) {
    const QwClient& c = s.clients[i];
    if (c.state == ConnState::free) continue;
    const std::string granted = info_get(c.userinfo, kind.key);
    if (granted.empty()) continue;
    t += "  " + std::to_string(c.userid) + " " + c.name + ": " + granted + "\n";
    n++;
  }
  std::string head = std::string(kind.words) + ": ";
  if (&kind == &speedjump_kind())
    head += "pm_speedjump " + gsv::aid_share_text(server_share(s)) + " for everyone who asks; ";
  if (&kind == &aimhelp_kind()) head += leeway_text(s) + "; ";
  if (n == 0)
    return head + "granted to nobody (type \"users\", then \"" + kind.name + " <id> on\")\n";
  return head + "granted to " + std::to_string(n) + ":\n" + t;
}

std::string join_detail(const gsv::AidKind& kind, const void* ctx) {
  const QwServer& s = *static_cast<const QwServer*>(ctx);
  if (&kind == &aimhelp_kind()) return leeway_text(s);
  return {};
}

}  // namespace

std::string qw_users(const QwServer& s) { return gsv::users_text(user_rows(s)); }

std::string qw_status_table(const QwServer& s) {
  int players = 0;
  for (const QwClient& c : s.clients)
    if (c.state != ConnState::free) players++;
  std::string t = s.cfg.hostname + " on " + s.game->map_name + ", " + std::to_string(players) +
                  " player" + (players == 1 ? "" : "s") + ", pm_speedjump " +
                  gsv::aid_share_text(server_share(s)) + "\n";
  t += "slot id  name             frags ping loss min address               aids\n";
  for (int i = 0; i < sh::kMaxClients; i++) {
    const QwClient& c = s.clients[i];
    if (c.state == ConnState::free) continue;
    const int ping = c.local                         ? 0
                     : c.state != ConnState::spawned ? 999
                     : c.ping_samples == 0           ? 0
                                                     : static_cast<int>(c.ping_s * 1000);
    const int minutes = static_cast<int>((s.game->sv.time - c.connect_time) / 60);
    std::string name = c.name;
    if (c.spectator) name += " (spec)";
    t += pad_left(std::to_string(i), 4) + " " + pad_left(std::to_string(c.userid), 3) + " " +
         pad(name, 16) + " " + pad_left(std::to_string(frags_of(s, i)), 5) + " " +
         pad_left(std::to_string(ping), 4) + " " + pad_left(std::to_string(c.loss_pct), 4) + " " +
         pad_left(std::to_string(minutes), 3) + " " + pad(address_column(c), 21) + " " +
         gsv::aids_column(user_row(s, i)) + "\n";
  }
  for (const QwServer::Zombie& z : s.zombies)  // a dropped player still answered (zombietime)
    t += pad_left(std::to_string(z.slot), 4) + " " + pad_left(std::to_string(z.userid), 3) + " " +
         pad("", 16) + "     0 ZOMBIE " + gn::to_string(z.address) + "\n";
  return t;
}

int qw_find_seat(const QwServer& s, const std::string& id_or_name) {
  char* end = nullptr;
  const long id = std::strtol(id_or_name.c_str(), &end, 10);
  if (!id_or_name.empty() && *end == '\0')
    for (int i = 0; i < sh::kMaxClients; i++)
      if (s.clients[i].state != ConnState::free && s.clients[i].userid == id) return i;
  for (int i = 0; i < sh::kMaxClients; i++)
    if (s.clients[i].state != ConnState::free && s.clients[i].name == id_or_name) return i;
  return -1;
}

std::string qw_aid_granted(const QwServer& s, int slot, const gsv::AidKind& kind) {
  return info_get(s.clients[slot].userinfo, kind.key);
}

bool qw_grant(QwServer& s, const gsv::AidKind& kind, int userid, const std::string& value,
              std::string& error) {
  const int slot = qw_find_seat(s, std::to_string(userid));
  if (slot < 0) {
    error = "No player has user id " + std::to_string(userid) + ". Type \"users\" to see the ids.";
    return false;
  }
  if (info_get(s.clients[slot].userinfo, kind.key) == value) return true;
  qw_set_info(s, slot, kind.key, value);
  const std::string& name = s.clients[slot].name;
  std::string told;
  if (value.empty())
    told = name + "'s " + kind.words + " is no longer granted\n";
  else if (&kind == &speedjump_kind())
    told = name + " is granted the easy jump (share " + value + ", cl_speedjump 1)\n";
  else if (&kind == &aimhelp_kind())
    told = name + " is granted the aim help (" + leeway_text(s) + ")\n";
  else
    told = name + " is granted the " + kind.words + "\n";
  qw_print_all(s, told);
  s.log.push_back(std::string(kind.name) + " " + std::to_string(slot) + " " + name + " " +
                  (value.empty() ? "off" : value));
  return true;
}

float qw_speedjump_granted(const QwServer& s, int slot) {
  const std::string v = qw_aid_granted(s, slot, speedjump_kind());
  return v.empty() ? -1.0f : static_cast<float>(std::strtod(v.c_str(), nullptr));
}

bool qw_speedjump(QwServer& s, int userid, float share, std::string& error) {
  if (share > 1) share = 1;
  return qw_grant(s, speedjump_kind(), userid,
                  share < 0 ? std::string() : gsv::aid_share_text(share), error);
}

std::string qw_aids_join_line(const QwServer& s) {
  return gsv::aids_join_line(user_rows(s), &join_detail, &s);
}

void qw_tell_aids(QwServer& s, int slot) {
  const std::string line = qw_aids_join_line(s);
  if (!line.empty()) client_print(s, slot, 2, line);
}

bool qw_kick(QwServer& s, int slot, std::string& error) {
  if (slot < 0 || slot >= sh::kMaxClients || s.clients[slot].state == ConnState::free) {
    error = "That player is not on the server. Type \"users\" to see the ids and names.";
    return false;
  }
  QwClient& c = s.clients[slot];
  if (c.local) {
    error = info_get(c.userinfo, "*bot").empty()
                ? c.name + " is the host's own player and can't be kicked."
                : c.name + " is a bot. The server's bots are set by its owner.";
    return false;
  }
  const std::string name = c.name;
  client_print(s, slot, 2, "You were kicked from the game\n");
  qw_drop(s, slot, "was kicked");
  qw_print_all(s, name + " was kicked from the game\n");
  return true;
}

bool qw_snap(QwServer& s, int slot, std::string& error) {
  QwClient& c = s.clients[slot];
  if (s.cfg.snap_dir.empty()) {
    error = "This server keeps no screenshots.";
    return false;
  }
  if (c.state != ConnState::spawned || c.local) {
    error = c.name + " can't send a screenshot: only a player in the game can.";
    return false;
  }
  if (c.up.wanted) {
    error = c.name + " is already sending one.";
    return false;
  }
  c.up = ServerUpload{.wanted = true, .data = {}};
  stuff(s, slot, "cmd snap\n");
  return true;
}

namespace {

// The picture's kind by its first bytes, for the file's name.
const char* picture_ext(const std::vector<uint8_t>& d) {
  if (d.size() >= 2 && d[0] == 0xff && d[1] == 0xd8) return "jpg";
  if (d.size() >= 4 && d[0] == 0x89 && d[1] == 'P' && d[2] == 'N' && d[3] == 'G') return "png";
  return "pcx";
}

}  // namespace

void qw_upload_block(QwServer& s, int slot, const ClcMsg& m) {
  QwClient& c = s.clients[slot];
  if (!c.up.wanted) {
    client_print(s, slot, 2, "Uploads are not taken.\n");
    return;
  }
  c.up.data.insert(c.up.data.end(), m.data.begin(), m.data.end());
  if (c.up.data.size() > static_cast<size_t>(s.cfg.snap_max_bytes)) {
    stuff(s, slot, "stopul\n");
    s.log.push_back("snap " + c.name + ": stopped, past " + std::to_string(s.cfg.snap_max_bytes) +
                    " bytes (sv_snap_maxsize)");
    c.up = ServerUpload{};
    return;
  }
  if (m.percent < 100) {
    stuff(s, slot, "nextul\n");
    return;
  }
  const std::vector<uint8_t> data = std::move(c.up.data);
  c.up = ServerUpload{};
  namespace fs = std::filesystem;
  std::error_code ec;
  fs::create_directories(s.cfg.snap_dir, ec);
  for (int n = 0; n < 100; n++) {
    const std::string name = std::to_string(c.userid) + "-" + (n < 10 ? "0" : "") +
                             std::to_string(n) + "." + picture_ext(data);
    const fs::path path = fs::path(s.cfg.snap_dir) / name;
    if (fs::exists(path, ec)) continue;
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char*>(data.data()),
              static_cast<std::streamsize>(data.size()));
    if (!out) break;
    s.log.push_back("snap " + c.name + ": " + path.string());
    return;
  }
  s.log.push_back("Snap: Couldn't create a file, clean some out.");
}

// An info string as the classic games print it: each key padded to 20 columns, then its value.
static std::string info_table(const std::string& info) {
  std::vector<std::pair<std::string, std::string>> pairs;
  info_pairs(info, pairs);
  std::string t;
  for (const auto& [k, v] : pairs) {
    t += k;
    if (k.size() < 20) t.append(20 - k.size(), ' ');
    t += v;
    t += '\n';
  }
  return t;
}

bool qw_admin(QwServer& s, const std::string& line, std::string& out) {
  pg::Words w;
  pg::tokenize_words(line.c_str(), w);
  const std::string cmd = pg::word(w, 0);
  if (ge::server::lock_command(line, s.cfg.locked, out)) return true;
  if (ge::server::lrcon_command(s.cfg.lrcon, line, out)) return true;
  if (cmd == "users") {
    out = qw_users(s);
    return true;
  }
  if (cmd == "status") {
    out = qw_status_table(s);
    return true;
  }
  if (cmd == "sv_gamedir") {  // the game folder the server info names; its own files unchanged
    if (w.count == 1) {
      out = "Current *gamedir: " + info_get(s.serverinfo, "*gamedir") + "\n";
    } else if (w.count > 2) {
      out = "Usage: sv_gamedir <newgamedir>\n";
    } else {
      const std::string dir = pg::word(w, 1);
      if (dir.find("..") != std::string::npos || dir.find_first_of("/\\:") != std::string::npos) {
        out = "*Gamedir should be a single filename, not a path\n";
      } else {
        // Clients read it at their next connection, so none is told now.
        info_set(s.serverinfo, "*gamedir", dir, kServerInfoBytes);
        s.cfg.gamedir = dir.empty() ? ServerConfig{}.gamedir : dir;
      }
    }
    return true;
  }
  if (cmd == "user") {  // one player's user info, a key a line in a column of 20
    const std::string who = pg::word(w, 1);
    if (who.empty()) {
      out = "user <id|name>: one player's user info\n";
    } else if (const int slot = qw_find_seat(s, who); slot < 0) {
      out = "No player is called " + who + ". Type \"users\" to see the ids and names.\n";
    } else {
      out = info_table(s.clients[slot].userinfo);
    }
    return true;
  }
  if (cmd == "snap" || cmd == "snapall") {
    const std::string who = pg::word(w, 1);
    std::string error;
    if (cmd == "snap" && who.empty()) {
      out = "snap <id|name>: ask a player for a screenshot of his screen\n";
    } else if (cmd == "snapall") {
      int asked = 0;
      for (int i = 0; i < sh::kMaxClients; i++)
        if (s.clients[i].state == ConnState::spawned && !s.clients[i].spectator &&
            !s.clients[i].local && qw_snap(s, i, error))
          asked++;
      out = asked > 0        ? "Asked " + std::to_string(asked) + " players for a screenshot\n"
            : !error.empty() ? error + "\n"
                             : "Nobody is playing.\n";
    } else if (const int slot = qw_find_seat(s, who); slot < 0) {
      out = "No player is called " + who + ". Type \"users\" to see the ids and names.\n";
    } else if (!qw_snap(s, slot, error)) {
      out = error + "\n";
    } else {
      out = "Asked " + s.clients[slot].name + " for a screenshot\n";
    }
    return true;
  }
  if (cmd == "kick") {
    const std::string who = pg::word(w, 1);
    std::string error;
    if (who.empty())
      out = "kick <id|name>: remove a player from the server; they may come back\n";
    else if (const int slot = qw_find_seat(s, who); slot < 0)
      out = "No player is called " + who + ". Type \"users\" to see the ids and names.\n";
    else if (const std::string name = s.clients[slot].name; !qw_kick(s, slot, error))
      out = error + "\n";
    else
      out = name + " was kicked\n";
    return true;
  }
  // A player's cheats by id or name, on a server started with cheats: the player reads the
  // cheat's words ("godmode ON").
  if (cmd == "fraglogfile") {  // the frag log's file on or off (qw_fraglog.hpp)
    out = qw_fraglogfile(s);
    return true;
  }
  if (cmd == "god" || cmd == "give") {
    const std::string who = pg::word(w, 1);
    if (!s.cfg.cheats) {
      out = "You must run the server with -cheats to enable this command.\n";
    } else if (who.empty()) {
      out = cmd == "god" ? "god <id|name>: a player's godmode on or off\n"
                         : "give <id|name> <item> <count>: a weapon (2 to 8), shells, nails, "
                           "rockets, cells or health\n";
    } else if (const int slot = qw_find_seat(s, who); slot < 0) {
      out = "No player is called " + who + ". Type \"users\" to see the ids and names.\n";
    } else {
      std::string asked = cmd;
      for (int i = 2; i < w.count; i++) asked += std::string(" ") + pg::word(w, i);
      s.rules->client_command(slot, asked);
    }
    return true;
  }
  // The command filters and the blackhole list (engine/server/cmdfilter.hpp, bans.hpp).
  if (gsv::cmdfilter_command(s.cmd_filters, line, out)) return true;
  if (gsv::blackhole_command(s.blackholes, line, qw_unix_time(s), out)) return true;
  // The ban and VIP lists (engine/server/bans.hpp); `writeip` and `vip_writeip` save theirs.
  const bool vip = gsv::vip_command(s.vips, line, qw_unix_time(s), out);
  if (vip || gsv::ban_command(s.bans, line, qw_unix_time(s), out)) {
    const std::string& file = vip ? s.cfg.vip_file : s.cfg.ban_file;
    if (cmd == (vip ? "vip_writeip" : "writeip") && !file.empty()) {
      std::ofstream f(file, std::ios::binary | std::ios::trunc);
      f << out;
      const size_t n = (vip ? s.vips : s.bans).entries.size();
      out = f ? "Saved " + std::to_string(n) + " addresses to " + file + "\n"
              : cmd + ": could not write " + file + "; check the folder can be written\n";
    }
    return true;
  }
  gsv::AidOrder order;
  std::string error;
  if (!gsv::aid_parse(kAids, line, order, error)) return false;
  if (!error.empty()) {
    out = error + "\n";
    return true;
  }
  if (order.who.empty()) {
    out = aid_list(s, *order.kind);
    return true;
  }
  const int slot = qw_find_seat(s, order.who);
  if (slot < 0) {
    out = "No player is called " + order.who + ". Type \"users\" to see the ids and names.\n";
    return true;
  }
  if (!qw_grant(s, *order.kind, s.clients[slot].userid, order.value, error)) {
    out = error + "\n";
    return true;
  }
  const QwClient& c = s.clients[slot];
  const std::string who = c.name + " (id " + std::to_string(c.userid) + "): ";
  if (order.value.empty())
    out = who + order.kind->words + " not granted\n";
  else if (order.kind == &speedjump_kind())
    out = who + "easy jump granted at " + order.value +
          (info_get(c.userinfo, "cl_speedjump") == "1" ? "\n"
                                                       : "; it acts once he sets cl_speedjump 1\n");
  else if (order.kind == &aimhelp_kind())
    out = who + "aim help granted (" + leeway_text(s) + ")\n";
  else
    out = who + order.kind->words + " granted\n";
  return true;
}

namespace {

// The words of `line` as the digest takes them: each followed by a space.
std::string digest_words(const std::string& line) {
  pg::Words w;
  pg::tokenize_words(line.c_str(), w);
  std::string out;
  for (int i = 0; i < w.count; i++) out.append(pg::word(w, i)).append(" ");
  return out;
}

bool same_ignoring_case(std::string_view a, std::string_view b) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); i++)
    if (ge::classic::protocol::hex_value(a[i]) < 0 ||
        ge::classic::protocol::hex_value(a[i]) != ge::classic::protocol::hex_value(b[i]))
      return false;
  return true;
}

// The hashed field's verdict for `line`: its digest and, when the server has a clock, its time.
bool digest_ok(const QwServer& s, std::string_view field, const std::string& line) {
  if (field.size() < 56) return false;
  const std::string_view stamp = field.substr(40);
  uint64_t t = 0;
  for (size_t i = 0; i < 8; i++) {
    const int hi = ge::classic::protocol::hex_value(stamp[i * 2]),
              lo = ge::classic::protocol::hex_value(stamp[i * 2 + 1]);
    if (hi < 0 || lo < 0) return false;
    t |= static_cast<uint64_t>(hi * 16 + lo) << (8 * i);
  }
  const std::string want =
      gn::sha1_hex("rcon " + s.cfg.rcon_password + std::string(stamp) + " " + digest_words(line));
  if (!same_ignoring_case(field.substr(0, 40), want)) return false;
  if (s.cfg.rcon_time_s <= 0 || s.cfg.unix_time == nullptr) return true;
  const int64_t gap = static_cast<int64_t>(t) - s.cfg.unix_time();
  return gap <= s.cfg.rcon_time_s && gap >= -s.cfg.rcon_time_s;
}

}  // namespace

namespace {
// The wall clock in Unix seconds: the time a hashed password is stamped with.
int64_t unix_now() {
  return std::chrono::duration_cast<std::chrono::seconds>(
             std::chrono::system_clock::now().time_since_epoch())
      .count();
}
}  // namespace

std::string rcon_digest_field(const std::string& password, const std::string& line, int64_t now) {
  static const char* k = "0123456789ABCDEF";
  std::string stamp;
  for (int i = 0; i < 8; i++) {
    const auto b = static_cast<uint8_t>(static_cast<uint64_t>(now) >> (8 * i));
    stamp += k[b >> 4];
    stamp += k[b & 15];
  }
  return gn::sha1_hex("rcon " + password + stamp + " " + digest_words(line)) + stamp;
}

void qw_rcon(QwServer& s, const gn::Address& from, const std::string& text) {
  if (s.cfg.rcon_password.empty() && s.cfg.lrcon.password.empty()) {
    send_oob_print(s, from, "Remote console is not offered by this server.\n");
    return;
  }
  if (gsv::ban_refuses(s.bans, s.cfg.ban_mode, from, qw_unix_time(s))) {
    s.counts.rcon_refused++;  // a banned address is not answered
    return;
  }
  if (!gsv::limit_take(s.rcon_tries, s.now, s.cfg.rcon_rate)) {
    s.counts.rcon_refused++;
    return;
  }
  pg::Words w;
  pg::tokenize_words(text.c_str(), w);
  // The line: what follows the password field, as it was sent.
  const std::string field = w.count >= 2 ? pg::word(w, 1) : "";
  std::string line;
  if (!field.empty()) {
    size_t at = text.find(field, text.find("rcon") + 4) + field.size();
    if (at < text.size() && text[at] == '"') at++;
    while (at < text.size() && text[at] == ' ') at++;
    line = text.substr(at);
    while (!line.empty() && (line.back() == '\n' || line.back() == '\r')) line.pop_back();
  }
  const bool plain =
      !s.cfg.rcon_password.empty() && !s.cfg.rcon_crypt && field == s.cfg.rcon_password;
  const bool full = plain || (!s.cfg.rcon_password.empty() && digest_ok(s, field, line));
  // The helper's password (server/lrcon.hpp), given plain: only the lines the administrator
  // allowed.
  const bool limited = !full && !s.cfg.lrcon.password.empty() && field == s.cfg.lrcon.password;
  if (w.count < 3 || !(full || limited)) {
    s.counts.rcon_refused++;
    s.log.push_back("rcon refused " + gn::to_string(from));
    send_oob_print(s, from, "Bad rcon_password.\n");
    return;
  }
  gsv::limit_give(s.rcon_tries, s.cfg.rcon_rate);  // a good password gives its try back
  if (limited && !gsv::lrcon_allows(s.cfg.lrcon, line)) {
    s.log.push_back("limited rcon refused " + gn::to_string(from) + " " + line);
    send_oob_print(s, from, gsv::kLrconRefusal);
    return;
  }
  s.counts.rcon_run++;
  s.log.push_back((limited ? "limited rcon " : "rcon ") + gn::to_string(from) + " " + line);
  std::string answer;
  if (!qw_admin(s, line, answer)) {
    sv::RulesCommon& game = *s.game;
    const size_t before = game.console.size();
    if (!s.rules->console(line) && game.console.size() == before)
      answer = "Unknown command \"" + std::string(pg::word(w, 2)) + "\"\n";
    for (size_t i = before; i < game.console.size(); i++) answer += game.console[i] + "\n";
  }
  send_oob_print(s, from, answer.empty() ? std::string("\n") : answer);
}

namespace {

void print_lines(ge::console::Console& con, const std::string& text) {
  for (size_t at = 0; at < text.size();) {
    const size_t end = std::min(text.find('\n', at), text.size());
    con.print(text.substr(at, end - at));
    at = end + 1;
  }
}

}  // namespace

void add_admin_commands(ge::console::Console& con, client::Listen& l, Remote& r) {
  using Con = ge::console::Console;
  using Args = ge::console::Args;
  const auto hosted = [&l](Con& c, const Args& a) {
    std::string line = a[0];
    const std::string rest = a.rest(0);
    if (!rest.empty()) line += " " + rest;
    std::string out;
    if (listen_admin(l, line, out)) {
      print_lines(c, out);
      return true;
    }
    return false;
  };
  con.add_command("users", "users: Lists the players on the server, with their user ids and aids.",
                  [&r, hosted](Con& c, const Args& a) {
                    if (r.active) {
                      if (q1_joined(r)) client_command(q1_join(r).end, "users");
                      return;
                    }
                    if (!hosted(c, a))
                      c.print("users: you are not in a match. Start one with map, or connect.");
                  });
  con.set_command_related("users", "user status");
  con.add_command(
      "status",
      "status: Lists every player in the match you host, with their id, ping, address and aids.",
      [&r, hosted](Con& c, const Args& a) {
        if (hosted(c, a)) return;
        c.print(r.active ? "status: answers for the match you host; on a joined server "
                           "type users, or rcon <password> status"
                         : "status: you are not hosting a match");
      });
  con.set_command_related("status", "kick users");
  con.add_command("kick", "kick <id|name>: Removes a player from the match you host.",
                  [&r, hosted](Con& c, const Args& a) {
                    if (hosted(c, a)) return;
                    c.print(r.active ? "Only the server's owner kicks (rcon <password> kick <id>). "
                                       "Players can vote: vote kick <player>."
                                     : "You are not hosting a match.");
                  });
  con.set_command_related("kick", "status users");
  for (const char* word : {"snap", "snapall"})
    con.add_command(word,
                    std::string(word) == "snap"
                        ? "snap <id|name>: Asks a player in the match you host for a screenshot."
                        : "snapall: Asks every player in the match you host for a screenshot.",
                    [&r, hosted](Con& c, const Args& a) {
                      if (hosted(c, a)) return;
                      c.print(r.active ? "Only the server's owner asks for screenshots (rcon "
                                         "<password> snap <id>)."
                                       : "You are not hosting a match.");
                    });
  for (const ge::server::AidKind& k : kAids) {
    const std::string name = k.name;
    std::string usage = name;
    usage += " <id|name> on|off";
    if (k.share) usage += "|<share 0..1>";
    usage += ": Turns the ";
    usage += k.words;
    usage += " on or off for one player in the match you host";
    if (k.share) usage += ", or sets its share";
    usage += ". Alone, it lists who has it.";
    con.add_command(name, usage, [&r, hosted, name](Con& c, const Args& a) {
      if (hosted(c, a)) return;
      if (!r.active) {
        c.print("You are not hosting a match.");
        return;
      }
      std::string how = "The server's administrator grants it (rcon <password> ";
      how += name;
      how += " <id> on), or the players by a vote (vote ";
      how += name;
      how += " <player> on).";
      c.print(how);
    });
  }
  con.cvars().add({.name = "cl_crypt_rcon",
                   .fallback = "1",
                   .flags = ge::console::kArchive,
                   .help = "Whether rcon sends a QuakeWorld server a time-stamped hash of the "
                           "password instead of the password itself; a Quake II server always "
                           "gets the password.",
                   .kind = ge::console::CvarKind::boolean,
                   .values = "0: the password itself; 1: its hash (the default)"});
  // rcon_password set: the whole line goes with it; else its first word is the password. Joined,
  // it goes to that server; else to rcon_address, and the answers are said as they come.
  con.add_command(
      "rcon",
      "rcon [<password>] <line>: Sends a line to the console of the server you joined, or of "
      "rcon_address.",
      [&r](Con& c, const Args& a) {
        const ge::console::Cvar* pw = c.cvars().find("rcon_password");
        const bool kept = pw != nullptr && !pw->value.empty();
        if (a.size() < (kept ? 2u : 3u)) {
          c.print(kept ? "Usage: rcon <command>"
                       : "Usage: rcon <password> <command>, or set rcon_password and rcon "
                         "<command>");
          return;
        }
        const ge::console::Cvar* to = c.cvars().find("rcon_address");
        std::string error;
        const std::string password = kept ? pw->value : a[1];
        const std::string line = kept ? a.rest(0) : a.rest(1);
        // A QuakeWorld server is sent the password's time-stamped hash (cl_crypt_rcon); a Quake
        // II server knows only the password itself.
        const ge::console::Cvar* crypt = c.cvars().find("cl_crypt_rcon");
        const NetModule* game = r.active ? r.joined : window_module(r);
        const bool module = game != nullptr && game != &q1_net_module;
        const bool hashed = !module && (crypt == nullptr || crypt->value != "0");
        const std::string text =
            hashed ? "rcon " + rcon_digest_field(password, line, unix_now()) + " " + line
                   : "rcon \"" + password + "\" " + line;
        if (!remote_rcon(r, to != nullptr ? to->value : "", text, error)) c.print(error);
      });
  // What a player reads next after each of these (the Related line in their help).
  constexpr std::pair<const char*, const char*> kRelated[] = {
      {"snap", "snapall sv_snap_maxsize"},
      {"snapall", "snap sv_snap_maxsize"},
      {"aimhelp", "rjump speedjump"},
      {"rjump", "aimhelp speedjump sv_rjump"},
      {"speedjump", "aimhelp rjump pm_speedjump"},
      {"cl_crypt_rcon", "rcon rcon_password sv_rconcrypt"}};
  for (const auto& [word, related] : kRelated) con.set_related(word, related);
}

}  // namespace shooters_edge::net
