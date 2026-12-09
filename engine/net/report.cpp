// A finished match's report (net/report.hpp).
//
// ge:summary A finished match's report: its bytes written and read, damage refused
// ge:keywords match-report report_write report_read
// ge:skill net
// ge:test tests/net_report_test.cpp
#include "net/report.hpp"

#include <algorithm>
#include <cstring>

#include "net/wire.hpp"

namespace ge::net {

namespace {

constexpr char kMagic[4] = {'g', 'e', 'M', 'R'};
constexpr uint8_t kVersion = 1;
constexpr uint8_t kVersionFlagged = 2;  // version 1 and each player's `flagged` after its columns
constexpr uint8_t kVersionRivals = 3;   // version 2 and each player's rivals after `flagged`
constexpr size_t kMost = size_t{64} * 1024;

uint64_t zig(int64_t v) { return (static_cast<uint64_t>(v) << 1) ^ static_cast<uint64_t>(v >> 63); }
int64_t zag(uint64_t v) { return static_cast<int64_t>(v >> 1) ^ -static_cast<int64_t>(v & 1); }

void put_str(Writer& w, const std::string& s) {
  const size_t n = s.size() < kReportName ? s.size() : kReportName;
  write_u8(w, static_cast<uint8_t>(n));
  write_bytes(w, s.data(), n);
}
void put_int(Writer& w, int64_t v) { write_varint(w, zig(v)); }

bool get_str(Reader& r, std::string& out) {
  const uint8_t n = read_u8(r);
  if (n > kReportName) {
    r.bad = true;
    return false;
  }
  const uint8_t* p = read_view(r, n);
  if (p == nullptr) return false;
  out.assign(reinterpret_cast<const char*>(p), n);
  return true;
}
int64_t get_int(Reader& r) { return zag(read_varint(r)); }

int most(const ReportPlayer& p, int64_t ReportRival::*by) {
  int best = -1;
  int64_t n = 0;
  for (const ReportRival& r : p.rivals)
    if (r.*by > n) {
      n = r.*by;
      best = r.player;
    }
  return best;
}

}  // namespace

int report_most_damaged(const ReportPlayer& p) { return most(p, &ReportRival::given); }
int report_most_damaged_by(const ReportPlayer& p) { return most(p, &ReportRival::taken); }

void report_sort_players(MatchReport& r) {
  std::vector<size_t> order(r.players.size());
  for (size_t i = 0; i < order.size(); i++) order[i] = i;
  std::stable_sort(order.begin(), order.end(), [&](size_t i, size_t j) {
    const ReportPlayer &a = r.players[i], &b = r.players[j];
    if (a.score != b.score) return a.score > b.score;
    if (a.deaths != b.deaths) return a.deaths < b.deaths;
    return a.name < b.name;
  });
  std::vector<uint8_t> place(order.size());
  for (size_t k = 0; k < order.size(); k++) place[order[k]] = static_cast<uint8_t>(k);
  std::vector<ReportPlayer> sorted;
  sorted.reserve(order.size());
  for (const size_t i : order) sorted.push_back(std::move(r.players[i]));
  for (ReportPlayer& p : sorted)
    for (ReportRival& v : p.rivals)
      if (v.player < place.size()) v.player = place[v.player];
  r.players = std::move(sorted);
}

const char* match_end_name(MatchEnd e) {
  switch (e) {
    case MatchEnd::limit:
      return "limit";
    case MatchEnd::forfeit:
      return "forfeit";
    case MatchEnd::broken:
      return "broken";
  }
  return "?";
}

bool report_write(const MatchReport& r, std::vector<uint8_t>& out, std::string& error) {
  if (r.players.size() > kReportPlayers || r.teams.size() > kReportTeams ||
      r.columns.size() > kReportColumns) {
    error = "the match report has " + std::to_string(r.players.size()) + " players, " +
            std::to_string(r.teams.size()) + " teams and " + std::to_string(r.columns.size()) +
            " columns; at most " + std::to_string(kReportPlayers) + ", " +
            std::to_string(kReportTeams) + " and " + std::to_string(kReportColumns) +
            " are kept. Report fewer columns, or the match's players only";
    return false;
  }
  for (const ReportPlayer& p : r.players) {
    if (p.columns.size() != r.columns.size()) {
      error = "the match report's player " + p.name + " has " + std::to_string(p.columns.size()) +
              " column values for " + std::to_string(r.columns.size()) +
              " columns. Give each player one value per column";
      return false;
    }
    for (const ReportRival& v : p.rivals)
      if (v.player >= r.players.size()) {
        error = "the match report's player " + p.name + " has a rival at place " +
                std::to_string(v.player) + " of " + std::to_string(r.players.size()) +
                " players. Name a rival by its place in the report's players";
        return false;
      }
    if (p.rivals.size() >= r.players.size() && !p.rivals.empty()) {
      error = "the match report's player " + p.name + " has " + std::to_string(p.rivals.size()) +
              " rivals among " + std::to_string(r.players.size()) +
              " players. List each other player once at most";
      return false;
    }
  }
  out.assign(kMost, 0);
  Writer w = make_writer(out.data(), out.size());
  // Version 2 only when a player was flagged and 3 only when one has rivals, so a report without
  // either stays the bytes version 1 wrote.
  bool flagged = false, rivals = false;
  for (const ReportPlayer& p : r.players) {
    flagged = flagged || !p.flagged.empty();
    rivals = rivals || !p.rivals.empty();
  }
  write_bytes(w, kMagic, 4);
  write_u8(w, rivals ? kVersionRivals : flagged ? kVersionFlagged : kVersion);
  write_u64(w, r.id);
  for (const std::string* s :
       {&r.game, &r.version, &r.server, &r.address, &r.mode, &r.map, &r.demo_sha256})
    put_str(w, *s);
  put_int(w, r.start_s);
  put_int(w, r.duration_ms);
  write_u8(w, static_cast<uint8_t>(r.ended));
  write_u8(w, static_cast<uint8_t>(r.columns.size()));
  for (const std::string& c : r.columns) put_str(w, c);
  write_u8(w, static_cast<uint8_t>(r.teams.size()));
  for (const ReportTeam& t : r.teams) {
    put_str(w, t.name);
    put_int(w, t.score);
    write_u32(w, t.colour);
  }
  write_u8(w, static_cast<uint8_t>(r.players.size()));
  for (const ReportPlayer& p : r.players) {
    put_str(w, p.name);
    put_str(w, p.team);
    write_u64(w, p.account);
    write_u8(w, p.bot ? 1 : 0);
    for (const int64_t v : {p.score, p.frags, p.deaths, p.suicides, p.team_kills, p.seconds,
                            p.ping_min, p.ping_avg, p.ping_max})
      put_int(w, v);
    for (const int64_t v : p.columns) put_int(w, v);
    if (flagged || rivals) put_str(w, p.flagged);
    if (rivals) {
      write_u8(w, static_cast<uint8_t>(p.rivals.size()));
      for (const ReportRival& v : p.rivals) {
        write_u8(w, v.player);
        put_int(w, v.given);
        put_int(w, v.taken);
      }
    }
  }
  out.resize(w.size);  // the limits keep it far under kMost
  return !w.overflow;
}

bool report_read(const uint8_t* data, size_t size, MatchReport& out, std::string& error) {
  out = MatchReport{};
  Reader r = make_reader(data, size);
  const uint8_t* m = read_view(r, 4);
  if (m == nullptr || std::memcmp(m, kMagic, 4) != 0) {
    error = "not a match report (no geMR at its start)";
    return false;
  }
  const uint8_t version = read_u8(r);
  if (!r.bad && (version < kVersion || version > kVersionRivals)) {
    error = "a match report of version " + std::to_string(version) + "; this reads versions " +
            std::to_string(kVersion) + " to " + std::to_string(kVersionRivals) +
            ". Update the reader";
    return false;
  }
  out.id = read_u64(r);
  for (std::string* s :
       {&out.game, &out.version, &out.server, &out.address, &out.mode, &out.map, &out.demo_sha256})
    get_str(r, *s);
  out.start_s = get_int(r);
  out.duration_ms = get_int(r);
  const uint8_t ended = read_u8(r);
  if (ended > static_cast<uint8_t>(MatchEnd::broken)) r.bad = true;
  out.ended = static_cast<MatchEnd>(ended);
  const auto counted = [&](size_t limit, const char* what) {
    const uint8_t n = read_u8(r);
    if (!r.bad && n > limit) {
      error = std::string("the match report lists ") + std::to_string(n) + " " + what +
              ", past the " + std::to_string(limit) + " a report holds";
      r.bad = true;
    }
    return r.bad ? size_t{0} : size_t{n};
  };
  out.columns.resize(counted(kReportColumns, "columns"));
  for (std::string& c : out.columns) get_str(r, c);
  out.teams.resize(counted(kReportTeams, "teams"));
  for (ReportTeam& t : out.teams) {
    get_str(r, t.name);
    t.score = get_int(r);
    t.colour = read_u32(r);
  }
  out.players.resize(counted(kReportPlayers, "players"));
  for (ReportPlayer& p : out.players) {
    get_str(r, p.name);
    get_str(r, p.team);
    p.account = read_u64(r);
    p.bot = read_u8(r) != 0;
    for (int64_t* v : {&p.score, &p.frags, &p.deaths, &p.suicides, &p.team_kills, &p.seconds,
                       &p.ping_min, &p.ping_avg, &p.ping_max})
      *v = get_int(r);
    p.columns.resize(out.columns.size());
    for (int64_t& v : p.columns) v = get_int(r);
    if (version >= kVersionFlagged) get_str(r, p.flagged);
    if (version >= kVersionRivals) {
      p.rivals.resize(counted(kReportPlayers - 1, "rivals of one player"));
      for (ReportRival& v : p.rivals) {
        v.player = read_u8(r);
        v.given = get_int(r);
        v.taken = get_int(r);
      }
    }
  }
  for (const ReportPlayer& p : out.players)
    for (const ReportRival& v : p.rivals)
      if (!r.bad && v.player >= out.players.size()) {
        error = "the match report's player " + p.name + " names a rival at place " +
                std::to_string(v.player) + " of " + std::to_string(out.players.size()) + " players";
        r.bad = true;
      }
  if (!r.bad && remaining(r) != 0) {
    error = "the match report has " + std::to_string(remaining(r)) + " bytes past its end";
    return false;
  }
  if (r.bad) {
    if (error.empty())
      error = "the match report is cut short or damaged at byte " + std::to_string(r.at) + " of " +
              std::to_string(size);
    out = MatchReport{};
    return false;
  }
  return true;
}

bool report_text(const MatchReport& r, std::string& out, std::string& error) {
  std::vector<uint8_t> bytes;
  if (!report_write(r, bytes, error)) return false;
  static constexpr char kDigits[] = "0123456789abcdef";
  out.clear();
  out.reserve(bytes.size() * 2);
  for (const uint8_t b : bytes) {
    out += kDigits[b >> 4];
    out += kDigits[b & 15];
  }
  return true;
}

bool report_from_text(std::string_view text, MatchReport& out, std::string& error) {
  const auto nibble = [](char c) -> int {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
  };
  if (text.size() % 2 != 0) {
    error = "a report's hex has an odd length (" + std::to_string(text.size()) + " characters)";
    return false;
  }
  std::vector<uint8_t> bytes(text.size() / 2);
  for (size_t i = 0; i < bytes.size(); i++) {
    const int hi = nibble(text[2 * i]), lo = nibble(text[2 * i + 1]);
    if (hi < 0 || lo < 0) {
      error = "a report's hex has a character that is not hex at " + std::to_string(2 * i);
      return false;
    }
    bytes[i] = static_cast<uint8_t>(hi << 4 | lo);
  }
  return report_read(bytes.data(), bytes.size(), out, error);
}

}  // namespace ge::net
