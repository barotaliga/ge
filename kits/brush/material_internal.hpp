// The material reader, the parts its files share (material.hpp): the limits, the word helpers
// (`is_word`, `pick` over a `Named` table, values and waves) and the `Reader` a definition is read
// by. Not part of the public API.
//
// ge:summary The material reader: the limits, word helpers and Reader material*.cpp share
// ge:keywords material shader script reader named-table wave-of
// ge:skill brush
// ge:test tests/brush_material_test.cpp
#pragma once

#include "brush/material.hpp"

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstdlib>
#include <initializer_list>

#include "brush/material_lex.hpp"

namespace ge::brush {
namespace detail::material {
using material_lex::Cursor;
using material_lex::ScriptText;

constexpr size_t kMostScripts = 4096;
constexpr size_t kMostStages = 8;
constexpr size_t kMostMoves = 4;
constexpr size_t kMostDeforms = 3;
constexpr int kMostFrames = 8;
constexpr size_t kLongestName = 63;      // a longer name is never looked up
constexpr uint32_t kFogContents = 0x40;  // a brush of fog

inline char lower(char c) { return c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c; }

// `word` against a lower-case `spelling`, ASCII case set aside; as a prefix when asked.
inline bool is_word(std::string_view word, std::string_view spelling, bool prefix = false) {
  if (word.size() < spelling.size() || (!prefix && word.size() != spelling.size())) return false;
  for (size_t i = 0; i < spelling.size(); ++i)
    if (lower(word[i]) != spelling[i]) return false;
  return true;
}

// A number as C reads one: the longest leading number, 0 when there is none.
inline double real(std::string_view word) {
  const std::string z(word);
  return std::strtod(z.c_str(), nullptr);
}
inline float number(std::string_view word) { return float(real(word)); }

// A colour channel from a real: cut toward zero and wrapped at 256; 0 when it is no 32-bit integer.
inline uint8_t channel(double v) {
  if (!(v > -2147483648.0 && v < 2147483648.0)) return 0;
  return uint8_t(uint32_t(int32_t(v)));
}

template <class T>
struct Named {
  std::string_view word;  // lower case
  T value;
};

template <class T, size_t N>
inline bool pick(std::string_view word, const Named<T> (&table)[N], T* out) {
  for (const Named<T>& row : table) {
    if (!is_word(word, row.word)) continue;
    *out = row.value;
    return true;
  }
  return false;
}

enum class Went : uint8_t { on, refused };

// Which rules take a word: a row's mask against the reader's rules.
namespace takes {
inline constexpr uint8_t kQ3 = 1, kWolfSingle = 2, kWolfMulti = 4;
inline constexpr uint8_t kWolf = kWolfSingle | kWolfMulti, kAll = kQ3 | kWolf;
}  // namespace takes
inline uint8_t rules_bit(MaterialRules rules) {
  return rules == MaterialRules::q3            ? takes::kQ3
         : rules == MaterialRules::rtcw_single ? takes::kWolfSingle
                                               : takes::kWolfMulti;
}

// One definition being read.
struct Reader {
  const ScriptText& text;
  Cursor cur;
  const MaterialFiles& files;
  Material& out;
  const MaterialOptions* options = nullptr;  // null: the defaults

  MaterialRules rules() const { return options ? options->rules : MaterialRules::q3; }

  std::string place() const { return text.where(cur.word_at()); }

  void note(std::string_view what) const {
    std::string said = place();
    said.append(": ").append(out.name).append(": ").append(what);
    out.notes.push_back(std::move(said));
  }

  Went refuse(std::string_view what) const {
    std::string said = place();
    said.append(": ").append(out.name).append(": ").append(what);
    said.append("; next: fix the script, or the name is drawn as the default material");
    out.fault = std::move(said);
    return Went::refused;
  }

  bool has_picture(std::string_view name) const {
    return !files.has_picture || files.has_picture(name);
  }
};

inline std::string quoted(std::string_view word) {
  std::string out("'");
  out.append(word).append("'");
  return out;
}

// Values on the word's line, in order, into `into`; false at the first one missing (those
// before it are stored).
inline bool values(Reader& r, std::initializer_list<float*> into) {
  for (float* v : into) {
    const std::string_view word = r.cur.word(true);
    if (word.empty()) return false;
    *v = number(word);
  }
  return true;
}

// `( a b ... )` with spaces round the parentheses; false, with a note, when it is not that.
inline bool vector_of(Reader& r, float* v, int count) {
  std::string_view fault;
  if (r.cur.word(true) != "(") fault = "a vector does not open with ' ( '";
  for (int filled = 0; fault.empty() && filled < count; ++filled) {
    const std::string_view word = r.cur.word(true);
    if (word.empty())
      fault = "a vector is short of a number";
    else
      v[filled] = number(word);
  }
  if (fault.empty() && r.cur.word(true) != ")") fault = "a vector does not close with ' ) '";
  if (!fault.empty()) r.note(fault);
  return fault.empty();
}

constexpr Named<Cycle> kCycles[] = {
    {"sin", Cycle::sine},
    {"square", Cycle::square},
    {"triangle", Cycle::triangle},
    {"sawtooth", Cycle::saw},
    {"inversesawtooth", Cycle::inverse_saw},
    {"noise", Cycle::noise},
};

inline Cycle cycle_of(Reader& r, std::string_view word) {
  Cycle c = Cycle::sine;
  if (!pick(word, kCycles, &c)) r.note("unknown wave " + quoted(word) + ", read as sin");
  return c;
}

// `<cycle> <base> <amplitude> <phase> <frequency>`: what is there is kept, the rest stays 0.
inline void wave_of(Reader& r, Wave* w) {
  const std::string_view name = r.cur.word(true);
  if (name.empty()) return;
  w->cycle = cycle_of(r, name);
  values(r, {&w->base, &w->amplitude, &w->phase, &w->frequency});
}

struct StageDraft {
  Stage stage;
  bool depth_write_said = false;
};
struct Blend {
  Factor src, dst;
  bool operator==(const Blend&) const = default;
};
constexpr Blend kOpaque{Factor::unset, Factor::unset};
constexpr Blend kAdd{Factor::one, Factor::one};
constexpr Blend kFilter{Factor::dst_colour, Factor::zero};
constexpr Blend kFilterBySource{Factor::zero, Factor::src_colour};
constexpr Blend kAlphaBlend{Factor::src_alpha, Factor::one_minus_src_alpha};

Went no_mipmaps(Reader& r);
Went no_picmip(Reader& r);
Went polygon_offset(Reader& r);
Went portal(Reader& r);
Went fog(Reader& r);
Went sky(Reader& r);
Went light(Reader& r);
Went sort(Reader& r);
void definition(Reader& r);
Went map(Reader& r, StageDraft& d);
Went detail(Reader&, StageDraft& d);
Went depth_write(Reader&, StageDraft& d);
Went stage(Reader& r);

}  // namespace detail::material

}  // namespace ge::brush
