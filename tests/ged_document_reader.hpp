// A reader of `.ged` and `.geds` files written from docs/ged/README.md alone: it includes nothing
// of engine/replay, so what it reads, the document says. It prints what a file holds as JSON, the
// form the document's examples are given in. A field the document does not define never gets in
// here first.
//
// ge:summary The standard document's own reader of .ged and .geds, apart from the engine's, as JSON
// ge:keywords ged geds document standard independent reader examples json varint blocks closing
// ge:skill replay testing
#pragma once

#include <array>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "vfs/zstd.hpp"

namespace ged_document {

using Bytes = std::span<const uint8_t>;

// § 2: words and numbers. Everything is checked against what is left of the part it lies in.
struct Part {
  Bytes b;
  size_t at = 0;
  bool bad = false;

  size_t left() const { return b.size() - at; }
  Bytes take(uint64_t n) {
    if (bad || n > left()) {
      bad = true;
      return {};
    }
    const Bytes out = b.subspan(at, static_cast<size_t>(n));
    at += static_cast<size_t>(n);
    return out;
  }
  uint8_t byte() {
    const Bytes one = take(1);
    return one.empty() ? uint8_t{0} : one[0];
  }
  uint64_t fixed(int bytes) {
    uint64_t v = 0;
    const Bytes all = take(static_cast<uint64_t>(bytes));
    for (size_t i = all.size(); i > 0; i--) v = v << 8 | all[i - 1];
    return v;
  }
  uint64_t varint() {
    uint64_t v = 0;
    for (int i = 0; i < 10; i++) {
      const uint8_t c = byte();
      if (bad) return 0;
      v |= static_cast<uint64_t>(c & 127) << (7 * i);
      if (c < 128) return v;
    }
    bad = true;
    return 0;
  }
  int64_t signed_varint() {
    const uint64_t z = varint();
    return (z & 1) != 0 ? -static_cast<int64_t>(z >> 1) - 1 : static_cast<int64_t>(z >> 1);
  }
  Bytes bytes() { return take(varint()); }
  std::string text() {
    const Bytes t = bytes();
    return {t.begin(), t.end()};
  }
  bool mark(std::string_view what) {
    const Bytes m = take(what.size());
    return !bad && std::string(m.begin(), m.end()) == what;
  }
};

inline uint32_t sum_of(Bytes b) {
  uint32_t h = 2166136261u;
  for (const uint8_t c : b) h = (h ^ c) * 16777619u;
  return h;
}

using Words = std::vector<std::pair<std::string, Bytes>>;

inline Words words(Part& p) {
  Words out;
  for (uint64_t n = p.varint(); n > 0 && !p.bad; n--) {
    std::string key = p.text();
    const Bytes value = p.bytes();
    if (!p.bad) out.emplace_back(std::move(key), value);
  }
  return out;
}

// The JSON the examples are written in: one line a thing, two spaces a step.
struct Print {
  std::string out;
  int step = 0;
  void line(const std::string& s) {
    out += std::string(static_cast<size_t>(step) * 2, ' ') + s + "\n";
  }
};

inline std::string hex(Bytes b) {
  std::string s = "\"";
  for (const uint8_t c : b) {
    std::array<char, 3> two{};
    std::snprintf(two.data(), two.size(), "%02x", static_cast<unsigned>(c));
    s += two.data();
  }
  return s + "\"";
}

inline std::string in_quotes(std::string_view s) {
  std::string out = "\"";
  for (const char c : s) {
    if (c == '"' || c == '\\') out += '\\';
    if (static_cast<unsigned char>(c) < 32) {
      std::array<char, 8> u{};
      std::snprintf(u.data(), u.size(), "\\u%04x", static_cast<unsigned>(c));
      out += u.data();
    } else {
      out += c;
    }
  }
  return out + "\"";
}
inline std::string in_quotes(Bytes b) { return in_quotes(std::string(b.begin(), b.end())); }

inline std::string number(double v) {
  std::array<char, 40> s{};
  std::snprintf(s.data(), s.size(), "%.9g", v);
  return s.data();
}

template <class T>
std::string list(const std::vector<T>& items, std::string (*show)(const T&)) {
  std::string s = "[";
  for (size_t i = 0; i < items.size(); i++) s += (i > 0 ? ", " : "") + show(items[i]);
  return s + "]";
}
inline std::string shown(const std::string& s) { return s; }

// `items`, a line each, under `key`.
inline void lines(Print& p, const std::string& key, const std::vector<std::string>& items,
                  bool last) {
  const std::string end = last ? "" : ",";
  if (items.empty()) return p.line(in_quotes(key) + ": []" + end);
  p.line(in_quotes(key) + ": [");
  p.step++;
  for (size_t i = 0; i < items.size(); i++) p.line(items[i] + (i + 1 < items.size() ? "," : ""));
  p.step--;
  p.line("]" + end);
}

inline bool unzstd(Bytes b, std::vector<uint8_t>& out, size_t most) {
  bool cut = false;
  std::string error;
  return ge::vfs::zstd_unpack(b, out, cut, error, most) && !cut;
}

// § 7.2: one piece of the commands track; `held` is what a block's commands before it left.
struct Command {
  uint64_t player = 0, length = 0, buttons = 0, weapon = 0, fired = 0;
  std::array<float, 3> view{}, move{};
  int64_t choice = 0;
  std::array<int64_t, 2> mouse{};
};

inline float differs(Part& p, float before) {
  return std::bit_cast<float>(static_cast<uint32_t>(p.varint()) ^ std::bit_cast<uint32_t>(before));
}

inline std::string commands(Bytes piece, std::map<uint64_t, Command>& held) {
  Part p{piece};
  std::vector<Command> all;
  for (uint64_t n = p.varint(); n > 0 && !p.bad; n--) {
    const uint64_t player = p.varint();
    Command& c = held[player];
    c.player = player;
    c.choice = 0;
    c.mouse = {};
    const uint8_t mask = p.byte();
    if ((mask & 1) != 0) c.length = p.varint();
    if ((mask & 2) != 0) c.buttons = p.varint();
    for (size_t a = 0; a < 3; a++)
      if ((mask & (4u << a)) != 0) c.view[a] = differs(p, c.view[a]);
    if ((mask & 32) != 0)
      for (float& m : c.move) m = differs(p, m);
    if ((mask & 64) != 0) c.choice = p.signed_varint();
    if ((mask & 128) != 0)
      for (int64_t& m : c.mouse) m = p.signed_varint();
    all.push_back(c);
  }
  std::vector<bool> said(all.size(), false);
  if (!p.bad && p.left() > 0) {
    size_t next = 0;
    for (uint64_t n = p.varint(); n > 0 && !p.bad; n--) {
      const uint64_t gap = p.varint();
      if (p.bad || gap >= all.size() - next) return "\"damaged\"";
      const size_t i = next + static_cast<size_t>(gap);
      const uint8_t mask = p.byte();
      if ((mask & 1) != 0) {
        all[i].weapon = p.varint();
        said[i] = true;
      }
      if ((mask & 2) != 0) all[i].fired = p.varint();
      next = i + 1;
    }
    if (p.left() > 0) return "\"damaged\"";
  }
  if (p.bad) return "\"damaged\"";
  std::string s = "[";
  for (size_t i = 0; i < all.size(); i++) {
    Command& c = all[i];
    if (said[i])
      held[c.player].weapon = c.weapon;
    else
      c.weapon = held[c.player].weapon;
    if (i > 0) s += ", ";
    s += "{\"player\": " + std::to_string(c.player) + ", \"length\": " + std::to_string(c.length) +
         ", \"buttons\": " + std::to_string(c.buttons) + ", \"view\": [" + number(c.view[0]) +
         ", " + number(c.view[1]) + ", " + number(c.view[2]) + "], \"move\": [" +
         number(c.move[0]) + ", " + number(c.move[1]) + ", " + number(c.move[2]) +
         "], \"choice\": " + std::to_string(c.choice) + ", \"mouse\": [" +
         std::to_string(c.mouse[0]) + ", " + std::to_string(c.mouse[1]) +
         "], \"weapon\": " + std::to_string(c.weapon) + ", \"fired\": " + std::to_string(c.fired) +
         "}";
  }
  return s + "]";
}

// § 7.3: one piece of the radar track.
inline std::string radar(Bytes piece) {
  Part p{piece};
  const uint8_t what = p.byte();
  std::string s = what == 'R'   ? "{\"players\": ["
                  : what == 'P' ? "{\"places\": ["
                                : "{\"outline\": [";
  if (what != 'R' && what != 'P' && what != 'O') return "\"unknown\"";
  const uint64_t n = p.varint();
  for (uint64_t i = 0; i < n && !p.bad; i++) {
    if (i > 0) s += ", ";
    if (what == 'R') {
      s += "{\"slot\": " + std::to_string(p.byte());
      s += ", \"name\": " + in_quotes(p.text());
      s += ", \"team\": " + in_quotes(p.text()) + "}";
    } else if (what == 'P') {
      s += "{\"slot\": " + std::to_string(p.byte());
      s += ", \"flags\": " + std::to_string(p.byte());
      s += ", \"x\": " + std::to_string(p.signed_varint());
      s += ", \"y\": " + std::to_string(p.signed_varint());
      s += ", \"heading\": " + std::to_string(p.byte()) + "}";
    } else {
      s += "[" + std::to_string(p.signed_varint());
      for (int k = 0; k < 3; k++) s += ", " + std::to_string(p.signed_varint());
      s += "]";
    }
  }
  return p.bad ? "\"damaged\"" : s + "]}";
}

// § 8: the description, in either of its two forms.
inline std::string description(Bytes v) {
  std::vector<uint8_t> plain(v.begin(), v.end());
  if (v.size() >= 4 && v[0] == 0x28 && v[1] == 0xB5 && v[2] == 0x2F && v[3] == 0xFD &&
      !unzstd(v, plain, size_t{32} << 20))
    return "\"damaged\"";
  std::string s(plain.begin(), plain.end());
  while (!s.empty() && s.back() == '\n') s.pop_back();
  return s;
}

// § 9: the pictures.
inline std::string pictures(Bytes v) {
  Part p{v};
  if (p.varint() != 1) return "\"a later format\"";
  std::string s = "[";
  const uint64_t n = p.varint();
  for (uint64_t i = 0; i < n && !p.bad; i++) {
    Part f{p.bytes()};
    s += i > 0 ? ", " : "";
    s += "{\"time\": " + std::to_string(f.varint());
    s += ", \"match\": " + std::to_string(f.varint());
    s += ", \"kind\": " + in_quotes(f.text());
    s += ", \"text\": " + in_quotes(f.text());
    s += ", \"width\": " + std::to_string(f.varint());
    s += ", \"height\": " + std::to_string(f.varint());
    s += ", \"encoding\": " + in_quotes(f.text());
    s += ", \"bytes\": " + std::to_string(f.bytes().size()) + "}";
    if (f.bad) return "\"damaged\"";
  }
  return p.bad ? "\"damaged\"" : s + "]";
}

// Appendix B: the match report.
inline std::string short_text(Part& p) {
  const Bytes b = p.take(p.byte());
  return {b.begin(), b.end()};
}

inline std::string report(Bytes text) {
  std::vector<uint8_t> raw;
  for (size_t i = 0; i + 1 < text.size(); i += 2) {
    const std::string two{static_cast<char>(text[i]), static_cast<char>(text[i + 1])};
    raw.push_back(static_cast<uint8_t>(std::strtoul(two.c_str(), nullptr, 16)));
  }
  Part p{raw};
  if (!p.mark("MTCH")) return "\"damaged\"";
  const uint8_t version = p.byte();
  std::string s =
      "{\"version\": " + std::to_string(version) + ", \"id\": " + std::to_string(p.fixed(8));
  for (const char* key : {"game", "game_version", "server", "address", "mode", "map", "sha256"})
    s += ", " + in_quotes(std::string_view(key)) + ": " + in_quotes(short_text(p));
  s += ", \"start\": " + std::to_string(p.signed_varint());
  s += ", \"duration\": " + std::to_string(p.signed_varint());
  s += ", \"end\": " + std::to_string(p.byte());
  std::vector<std::string> columns(p.byte());
  for (std::string& c : columns) c = in_quotes(short_text(p));
  s += ", \"columns\": " + list(columns, shown) + ", \"teams\": [";
  const uint8_t teams = p.byte();
  for (int i = 0; i < teams && !p.bad; i++) {
    s += (i > 0 ? ", " : "") + ("{\"name\": " + in_quotes(short_text(p)));
    s += ", \"score\": " + std::to_string(p.signed_varint());
    s += ", \"colour\": " + std::to_string(p.fixed(4)) + "}";
  }
  s += "], \"players\": [";
  const uint8_t players = p.byte();
  for (int i = 0; i < players && !p.bad; i++) {
    s += (i > 0 ? ", " : "") + ("{\"name\": " + in_quotes(short_text(p)));
    s += ", \"team\": " + in_quotes(short_text(p));
    s += ", \"account\": " + std::to_string(p.fixed(8));
    s += ", \"computer\": " + std::to_string(p.byte());
    for (const char* key : {"score", "frags", "deaths", "suicides", "team_kills", "seconds",
                            "ping_lowest", "ping_mean", "ping_highest"})
      s += ", " + in_quotes(std::string_view(key)) + ": " + std::to_string(p.signed_varint());
    std::vector<std::string> own(columns.size());
    for (std::string& c : own) c = std::to_string(p.signed_varint());
    s += ", \"columns\": " + list(own, shown);
    if (version >= 2) s += ", \"put_out\": " + in_quotes(short_text(p));
    if (version >= 3) {
      s += ", \"opponents\": [";
      const uint8_t n = p.byte();
      for (int k = 0; k < n && !p.bad; k++) {
        s += (k > 0 ? ", [" : "[") + std::to_string(p.byte());
        s += ", " + std::to_string(p.signed_varint());
        s += ", " + std::to_string(p.signed_varint()) + "]";
      }
      s += "]";
    }
    s += "}";
  }
  return p.bad || p.left() > 0 ? "\"damaged\"" : s + "]}";
}

inline std::vector<std::string> word_lines(const Words& all) {
  std::vector<std::string> out;
  for (const auto& [key, value] : all)
    out.push_back("[" + in_quotes(key) + ", " +
                  (key == "metadata"   ? description(value)
                   : key == "pictures" ? pictures(value)
                   : key == "report"   ? report(value)
                                       : in_quotes(value)) +
                  "]");
  return out;
}

struct Track {
  uint64_t number = 0;
  uint8_t kind = 0, packing = 0;
  std::string name;
};

// § 3.3, § 3.4: one block's body as lines; false when it is damaged.
inline bool block(Bytes body, const std::vector<Track>& tracks, Print& out, std::string& head) {
  Part p{body};
  head = "\"number\": " + std::to_string(p.varint());
  const int64_t time = p.signed_varint();
  head += ", \"time\": " + std::to_string(time);
  head += std::string(", \"keyframe\": ") + ((p.byte() & 1) != 0 ? "true" : "false");
  std::vector<std::string> pieces;
  for (uint64_t n = p.varint(); n > 0 && !p.bad; n--) {
    const uint64_t number = p.varint();
    const uint8_t packing = p.byte();
    const Bytes packed = p.bytes();
    const Track* track = nullptr;
    for (const Track& t : tracks)
      if (t.number == number) track = &t;
    if (p.bad || track == nullptr) return false;
    if (packing > 2) continue;  // § 12: passed over
    std::vector<uint8_t> plain(packed.begin(), packed.end());
    if (packing == 1 && !unzstd(packed, plain, size_t{64} << 20)) return false;
    Part all{plain};
    std::map<uint64_t, Command> held;  // § 7.2: a block starts anew
    int64_t at = time;
    while (all.left() > 0) {
      at += static_cast<int64_t>(all.varint());
      const Bytes piece = all.bytes();
      if (all.bad) return false;
      pieces.push_back("{\"track\": " + std::to_string(number) +
                       ", \"time\": " + std::to_string(at) + ", " +
                       (track->kind == 10  ? "\"commands\": " + commands(piece, held)
                        : track->kind == 9 ? "\"radar\": " + radar(piece)
                        : track->kind == 1 && track->name == "metadata"
                            ? "\"description\": " + description(piece)
                            : "\"bytes\": " + hex(piece)) +
                       "}");
    }
  }
  if (p.bad) return false;
  lines(out, "pieces", pieces, true);
  return true;
}

// A whole `.ged` as JSON, or "" when it is none.
inline void read_ged(Bytes file, Print& out) {
  Part p{file};
  if (!p.mark("demofile") || p.fixed(2) != 2) return out.line("\"not a .ged\"");
  out.line("{");
  out.step++;
  out.line("\"game\": " + in_quotes(p.text()) + ",");
  out.line("\"game_version\": " + std::to_string(p.signed_varint()) + ",");
  lines(out, "opening", word_lines(words(p)), false);
  out.line("\"game_bytes\": " + hex(p.bytes()) + ",");
  std::vector<Track> tracks;
  std::vector<std::string> shown_tracks;
  for (uint64_t n = p.varint(); n > 0 && !p.bad; n--) {
    Track t;
    t.number = p.varint();
    t.kind = p.byte();
    t.packing = p.byte();
    t.name = p.text();
    shown_tracks.push_back(
        "{\"number\": " + std::to_string(t.number) + ", \"kind\": " + std::to_string(t.kind) +
        ", \"packing\": " + std::to_string(t.packing) + ", \"name\": " + in_quotes(t.name) + "}");
    tracks.push_back(std::move(t));
  }
  lines(out, "tracks", shown_tracks, false);

  std::vector<size_t> places;
  std::vector<std::string> blocks;
  while (!p.bad && p.left() > 0) {
    Part b{file, p.at};
    if (!b.mark("BLCK")) break;
    const Bytes body = b.bytes();
    const uint64_t sum = b.fixed(4);
    if (b.bad || sum != sum_of(body)) break;
    Print one;
    one.step = 3;
    std::string head;
    if (!block(body, tracks, one, head)) break;
    blocks.push_back("{" + head + ",\n" + one.out + "    }");
    places.push_back(p.at);
    p.at = b.at;
  }
  lines(out, "blocks", blocks, false);

  // § 3.6: the closing part off the file's end; the blocks read above must lead to it.
  bool complete = false;
  if (file.size() >= 12) {
    Part tail{file, file.size() - 12};
    const uint64_t place = tail.fixed(8);
    if (tail.mark("INDX") && place < file.size() - 12) {
      Part end{file, static_cast<size_t>(place)};
      if (end.mark("LAST")) {
        Part body{end.bytes()};
        const Words closing = words(body);
        std::vector<std::string> index;
        for (uint64_t n = body.varint(); n > 0 && !body.bad; n--) {
          std::string e = "{\"place\": " + std::to_string(body.varint());
          e += ", \"time\": " + std::to_string(body.signed_varint());
          index.push_back(
              e + ((body.byte() & 1) != 0 ? ", \"keyframe\": true}" : ", \"keyframe\": false}"));
        }
        if (!end.bad && !body.bad) {
          lines(out, "closing", word_lines(closing), false);
          lines(out, "index", index, false);
          complete = p.at == place && index.size() == places.size();
        }
      }
    }
  }
  out.line(std::string("\"complete\": ") + (complete ? "true" : "false"));
  out.step--;
  out.line("}");
}

// § 10: a `.geds`; a `.ged` as well.
inline std::string read(Bytes file) {
  Print out;
  Part p{file};
  if (!p.mark("demolist")) {
    read_ged(file, out);
    return out.out;
  }
  if (p.fixed(2) != 1) return "\"a later .geds\"\n";
  out.line("{");
  out.step++;
  lines(out, "series", word_lines(words(p)), false);
  std::vector<std::string> demos;
  while (!p.bad && p.left() > 0) {
    if (!p.mark("DEMO")) break;
    const size_t from = p.at;
    std::string s = "{\n      \"name\": " + in_quotes(p.text()) + ",\n";
    Print in;
    in.step = 3;
    lines(in, "words", word_lines(words(p)), false);
    const Bytes ged = p.bytes();
    const size_t to = p.at;
    const uint64_t sum = p.fixed(4);
    if (p.bad || sum != sum_of(file.subspan(from, to - from))) break;
    Print whole;
    whole.step = 3;
    read_ged(ged, whole);
    demos.push_back(s + in.out + "      \"file\":\n" + whole.out + "    }");
  }
  lines(out, "demos", demos, true);
  out.step--;
  out.line("}");
  return out.out;
}

// Appendix A: the coder many games use for packing 2.
struct Chance {
  uint32_t p = 1024, n = 0;
};

inline void learn(Chance& c, bool one) {
  const uint32_t s = c.n == 0 ? 1 : c.n <= 2 ? 2 : c.n <= 6 ? 3 : c.n <= 14 ? 4 : 5;
  c.p = one ? c.p - (c.p >> s) : c.p + ((2048 - c.p) >> s);
  c.p = c.p < 1 ? 1 : c.p > 2047 ? 2047 : c.p;
  if (c.n < 31) c.n++;
}

struct Coder {
  Part in;
  uint32_t range = 0xFFFFFFFFu, code = 0;
  explicit Coder(Bytes b) : in{b} {
    for (int i = 0; i < 5; i++) code = code << 8 | in.byte();
  }
  void fill() {
    while (range < 0x1000000u) {
      range <<= 8;
      code = code << 8 | in.byte();
    }
  }
  uint32_t bit(Chance& c) {
    const uint32_t bound = (range >> 11) * c.p;
    uint32_t got = 0;
    if (code < bound) {
      range = bound;
    } else {
      code -= bound;
      range -= bound;
      got = 1;
    }
    learn(c, got != 0);
    fill();
    return got;
  }
  uint32_t raw() {
    range >>= 1;
    uint32_t got = 0;
    if (code >= range) {
      code -= range;
      got = 1;
    }
    fill();
    return got;
  }
  uint32_t tree(std::vector<Chance>& t, int k) {
    t.resize(size_t{1} << k);
    uint32_t node = 1;
    for (int i = 0; i < k; i++) node = 2 * node + bit(t[node]);
    return node - (1u << k);
  }
};

struct Whole {
  std::vector<Chance> length;
  std::array<Chance, 33> sign;
  std::array<std::vector<Chance>, 33> next;
  int32_t read(Coder& c) {
    const uint32_t n = c.tree(length, 6);
    if (n == 0 || n > 32) return 0;
    const bool less = c.bit(sign[n]) != 0;
    const uint32_t under = n - 1, by_tree = under < 3 ? under : 3;
    uint32_t v = 1;
    if (by_tree > 0) v = v << by_tree | c.tree(next[n], static_cast<int>(by_tree));
    for (uint32_t i = by_tree; i < under; i++) v = v << 1 | c.raw();
    return static_cast<int32_t>(less ? 0u - v : v);
  }
};

// The same coder's writer, as the appendix tells it.
struct CoderWriter {
  std::vector<uint8_t> out{0};
  uint32_t low = 0, range = 0xFFFFFFFFu;
  void add(uint32_t v) {
    low += v;
    if (low >= v) return;
    size_t i = out.size() - 1;
    while (out[i] == 0xFF) out[i--] = 0;
    out[i]++;
  }
  void byte_out() {
    out.push_back(static_cast<uint8_t>(low >> 24));
    low <<= 8;
  }
  void fill() {
    while (range < 0x1000000u) {
      range <<= 8;
      byte_out();
    }
  }
  void bit(Chance& c, bool one) {
    const uint32_t bound = (range >> 11) * c.p;
    if (one) {
      add(bound);
      range -= bound;
    } else {
      range = bound;
    }
    learn(c, one);
    fill();
  }
  void raw(bool one) {
    range >>= 1;
    if (one) add(range);
    fill();
  }
  void end() {
    for (int i = 0; i < 4; i++) byte_out();
  }
};

}  // namespace ged_document
