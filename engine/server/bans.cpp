// A server's ban list by address (bans.hpp states the rules).
//
// ge:summary Ban patterns parsed and matched, the mode, addip removeip listip writeip
// ge:keywords ban addip removeip listip writeip ban_match
// ge:skill net
// ge:test tests/server_bans_test.cpp
#include "server/bans.hpp"

#include <algorithm>
#include <charconv>
#include <cstdlib>
#include <cstring>
#include <fstream>

#include "core/replace_file.hpp"

namespace ge::server {

namespace {

constexpr int64_t kLongestBan = int64_t{1} << 40;  // seconds: past any server's life

bool parse_int(std::string_view t, int64_t& v) {
  if (t.empty()) return false;
  const auto r = std::from_chars(t.data(), t.data() + t.size(), v);
  return r.ec == std::errc{} && r.ptr == t.data() + t.size();
}

std::vector<std::string_view> words(std::string_view line) {
  std::vector<std::string_view> out;
  size_t at = 0;
  while (at < line.size()) {
    while (at < line.size() && (line[at] == ' ' || line[at] == '\t')) at++;
    const size_t end = std::min(line.find_first_of(" \t", at), line.size());
    if (end > at) out.push_back(line.substr(at, end - at));
    at = end;
  }
  return out;
}

// An IPv6 address that carries an IPv4 one (::ffff:1.2.3.4).
bool carries_ipv4(const net::Address& a) {
  return a.family == net::Family::ipv6 &&
         std::all_of(a.bytes, a.bytes + 10, [](uint8_t b) { return b == 0; }) &&
         a.bytes[10] == 0xff && a.bytes[11] == 0xff;
}

uint32_t ipv4_of(const net::Address& a) {
  uint8_t b[4] = {};
  if (a.family == net::Family::sim)
    net::sim_to_ipv4(a, b);
  else if (a.family == net::Family::ipv4)
    std::copy(a.bytes, a.bytes + 4, b);
  else if (carries_ipv4(a))
    std::copy(a.bytes + 12, a.bytes + 16, b);
  else
    return 0;
  return static_cast<uint32_t>(b[0]) << 24 | static_cast<uint32_t>(b[1]) << 16 |
         static_cast<uint32_t>(b[2]) << 8 | b[3];
}

bool matches(const BanEntry& e, const net::Address& a) {
  const bool six = a.family == net::Family::ipv6 && !carries_ipv4(a);
  if (e.bits6 < 0) return e.mask == 0 || (!six && (ipv4_of(a) & e.mask) == e.ip);
  if (!six) return false;
  const int whole = e.bits6 / 8, rest = e.bits6 % 8;
  if (!std::equal(a.bytes, a.bytes + whole, e.ip6)) return false;
  return rest == 0 || ((a.bytes[whole] ^ e.ip6[whole]) >> (8 - rest)) == 0;
}

void drop_expired(BanList& list, int64_t now) {
  std::erase_if(list.entries, [now](const BanEntry& e) { return e.until != 0 && e.until <= now; });
}

std::string entry_line(const BanEntry& e, bool vip) {
  std::string s = e.text;
  if (vip) s += " " + std::to_string(e.level);
  if (e.safe) s += " safe";
  if (e.until != 0) s += " " + std::to_string(e.until);
  return s;
}

// An IPv6 pattern: the address, and `/<bits>` of it.
bool parse_ipv6_pattern(std::string_view text, BanEntry& e) {
  int64_t bits = 128;
  if (const size_t slash = text.find('/'); slash != std::string_view::npos) {
    if (!parse_int(text.substr(slash + 1), bits) || bits < 0 || bits > 128) return false;
    text = text.substr(0, slash);
  }
  if (text.starts_with('[') && text.ends_with(']')) text = text.substr(1, text.size() - 2);
  net::Address a;
  if (!net::parse_address("[" + std::string(text) + "]:1", a) || a.family != net::Family::ipv6)
    return false;
  std::copy(a.bytes, a.bytes + 16, e.ip6);
  e.bits6 = static_cast<int>(bits);
  return true;
}

}  // namespace

bool parse_ban_pattern(std::string_view text, BanEntry& out) {
  BanEntry e;
  e.text = std::string(text);
  if (text.find(':') != std::string_view::npos) {
    if (!parse_ipv6_pattern(text, e)) return false;
    out = e;
    return true;
  }
  int bits = -1;
  if (const size_t slash = text.find('/'); slash != std::string_view::npos) {
    int64_t b = 0;
    if (!parse_int(text.substr(slash + 1), b) || b < 0 || b > 32) return false;
    bits = static_cast<int>(b);
    text = text.substr(0, slash);
  }
  if (text.empty()) return false;
  if (text.back() == '.') text.remove_suffix(1);  // "10.0." is "10.0"
  int part = 0;
  for (size_t at = 0;; part++) {
    const size_t end = std::min(text.find('.', at), text.size());
    if (part == 4) return false;
    const std::string_view p = text.substr(at, end - at);
    if (p != "*") {
      int64_t v = 0;
      if (!parse_int(p, v) || v < 0 || v > 255) return false;
      e.ip |= static_cast<uint32_t>(v) << (24 - 8 * part);
      e.mask |= 0xFFu << (24 - 8 * part);
    }
    if (end == text.size()) break;
    at = end + 1;
  }
  if (bits >= 0) {
    const uint32_t m = bits == 0 ? 0 : ~uint32_t{0} << (32 - bits);
    e.mask &= m;
    e.ip &= m;
  }
  out = e;
  return true;
}

const BanEntry* ban_match(const BanList& list, const net::Address& a, int64_t now) {
  for (const BanEntry& e : list.entries)
    if ((e.until == 0 || e.until > now) && matches(e, a)) return &e;
  return nullptr;
}

bool ban_refuses(const BanList& list, int ban_mode, const net::Address& a, int64_t now) {
  if (ban_mode == 0) return ban_match(list, a, now) == nullptr;
  bool banned = false;
  for (const BanEntry& e : list.entries) {
    if ((e.until != 0 && e.until <= now) || !matches(e, a)) continue;
    if (e.safe) return false;  // a safe entry keeps its address in whatever else matches
    banned = true;
  }
  return banned;
}

namespace {

// The list's words: `prefix` "" for a ban list, "vip_" for a VIP list (`vip`: levels, not ban or
// safe), "blackhole_" for the addresses never heard.
bool list_command(BanList& list, std::string_view line, int64_t now, std::string& out, bool vip,
                  std::string_view prefix) {
  const std::vector<std::string_view> w = words(line);
  if (w.empty()) return false;
  if (w[0].substr(0, prefix.size()) != prefix) return false;
  const std::string_view cmd = w[0].substr(prefix.size());
  const std::string name(w[0]);
  if (cmd != "addip" && cmd != "removeip" && cmd != "listip" && cmd != "writeip") return false;
  drop_expired(list, now);
  if (cmd == "listip" || cmd == "writeip") {
    const bool cfg = cmd == "writeip";
    out.clear();
    for (const BanEntry& e : list.entries)
      out += (cfg ? std::string(prefix) + "addip " : "") + entry_line(e, vip) + "\n";
    if (!cfg) out += std::to_string(list.entries.size()) + " addresses listed\n";
    return true;
  }
  if (w.size() < 2) {
    out = cmd == "addip"
              ? "usage: " + name +
                    (vip ? " <address> [level]\n" : " <address> [ban|safe] [+seconds|time]\n")
              : "usage: " + name + " <address>\n";
    return true;
  }
  if (cmd == "removeip") {
    const auto it = std::find_if(list.entries.begin(), list.entries.end(),
                                 [&](const BanEntry& e) { return e.text == w[1]; });
    if (it == list.entries.end()) {
      out = name + ": " + std::string(w[1]) + " is not on the list; " + std::string(prefix) +
            "listip shows it as written\n";
      return true;
    }
    list.entries.erase(it);
    out = "removed " + std::string(w[1]) + "\n";
    return true;
  }
  BanEntry e;
  if (!parse_ban_pattern(w[1], e)) {
    out = name + ": " + std::string(w[1]) +
          " is not an address pattern; write up to four numbers 0..255 with dots, * for any, or an "
          "IPv6 address with /bits\n";
    return true;
  }
  e.level = vip ? 1 : 0;
  for (size_t i = 2; i < w.size(); i++) {
    int64_t t = 0;
    if (vip) {
      if (i > 2 || !parse_int(w[i], t) || t < 1 || t > 1000000) {
        out = name + ": " + std::string(w[i]) + " is not a level; give a number 1 or more\n";
        return true;
      }
      e.level = static_cast<int>(t);
    } else if (w[i] == "safe") {
      e.safe = true;
    } else if (w[i] == "ban") {
      e.safe = false;
    } else if (w[i].front() == '+' && parse_int(w[i].substr(1), t) && t > 0) {
      e.until = now + std::min(t, kLongestBan);
    } else if (parse_int(w[i], t) && t > 0) {
      e.until = t;
    } else {
      out = name + ": " + std::string(w[i]) +
            " is neither ban, safe, +seconds nor a time in seconds since 1970\n";
      return true;
    }
  }
  std::erase_if(list.entries, [&](const BanEntry& x) { return x.text == e.text; });
  list.entries.push_back(e);
  out = "added " + entry_line(e, vip) + "\n";
  return true;
}

}  // namespace

bool ban_command(BanList& list, std::string_view line, int64_t now, std::string& out) {
  return list_command(list, line, now, out, false, "");
}

bool vip_command(BanList& list, std::string_view line, int64_t now, std::string& out) {
  return list_command(list, line, now, out, true, "vip_");
}

bool blackhole_command(BanList& list, std::string_view line, int64_t now, std::string& out) {
  return list_command(list, line, now, out, false, "blackhole_");
}

bool blackholed(const BanList& list, const net::Address& a, int64_t now) {
  return !list.entries.empty() && ban_refuses(list, 1, a, now);
}

void ban_file_read(BanList& list, const std::string& path, int64_t now, int* mode) {
  if (path.empty()) return;
  std::ifstream f(path);
  std::string line, out;
  while (std::getline(f, line)) {
    while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
    if (line.rfind("sv addip ", 0) == 0) line.erase(0, 3);  // a classic game's own form
    if (line.rfind("addip ", 0) == 0) {
      ban_command(list, line, now, out);
    } else if (mode != nullptr) {
      for (const char* set : {"set filterban ", "filterban "})
        if (line.rfind(set, 0) == 0)
          *mode = std::atoi(line.c_str() + std::strlen(set)) != 0 ? 1 : 0;
    }
  }
}

std::string ban_file_write(const BanList& list, const std::string& path, const std::string& text) {
  if (path.empty()) return text;
  return core::replace_file(path, text)
             ? "Saved " + std::to_string(list.entries.size()) + " addresses to " + path + "\n"
             : "writeip: could not write " + path + "; check the folder can be written\n";
}

}  // namespace ge::server
