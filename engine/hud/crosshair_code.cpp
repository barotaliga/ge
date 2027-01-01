// The crosshair's code: the bits in order through one list of fields, the letters, the check.
//
// ge:summary The crosshair code's bits, letters and check, and the crosshair_code command
// ge:keywords crosshair crosshair_code crosshair-code share-code base32 checksum
// ge:skill ui
// ge:test tests/hud_crosshair_code_test.cpp
#include "hud/crosshair_code.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace ge::hud {

namespace {

namespace gc = ge::console;

constexpr std::string_view kLetters = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";
constexpr int kCount = 20, kDataLetters = 16;  // letters in a code; the last four are the check
constexpr uint32_t kVersion = 1;

// A code's numbers in their order, and how many bits each takes (80 in all).
constexpr int kBits[] = {4, 6, 8, 8, 8, 10, 7, 9, 10, 10};
constexpr size_t kFields = std::size(kBits);
using Fields = std::array<uint32_t, kFields>;
using Values = std::array<int, kCount>;  // each letter's five bits

uint32_t steps(double v, double least, double most, double per_step) {
  const double held = std::isfinite(v) ? std::clamp(v, least, most) : least;
  return static_cast<uint32_t>(std::lround((held - std::min(least, 0.0)) * per_step));
}

uint32_t check_of(const Values& v) {
  uint32_t h = 2166136261u;  // FNV-1a over the letters' values, folded to 20 bits
  for (int i = 0; i < kDataLetters; ++i)
    h = (h ^ static_cast<uint32_t>(v[static_cast<size_t>(i)])) * 16777619u;
  return (h ^ (h >> 20)) & 0xfffffu;
}

// Bit `bit` of the 80, the first letter's highest first.
int place(int bit) { return 4 - bit % 5; }

int value_of(char c) {
  if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
  if (c == 'O') c = '0';
  if (c == 'I' || c == 'L') c = '1';
  const size_t at = kLetters.find(c);
  return at == std::string_view::npos ? -1 : static_cast<int>(at);
}

bool refuse(std::string* why, std::string_view words) {
  if (why) *why = words;
  return false;
}

}  // namespace

bool crosshair_look(const CrosshairSettings& s, std::span<const uint8_t> palette,
                    CrosshairLook* out, std::string* why) {
  if (!draws_crosshair_style(s))
    return refuse(why,
                  "Only the ten crosshair styles have a code. Pick one of them first, without a "
                  "picture of your own.");
  const ui::Color c = crosshair_tint(s, palette);
  const auto byte = [](float v) { return static_cast<uint8_t>(std::lround(v * 255)); };
  *out = {.style = s.style,
          .rgb = {byte(c.r), byte(c.g), byte(c.b)},
          .size = s.size,
          .alpha = s.alpha,
          .gap = s.gap,
          .thickness = s.thickness,
          .outline = s.outline};
  return true;
}

std::string crosshair_code(const CrosshairLook& l) {
  const Fields fields = {kVersion,
                         static_cast<uint32_t>(std::clamp(l.style, 1, kCrosshairStyles)),
                         l.rgb[0],
                         l.rgb[1],
                         l.rgb[2],
                         steps(l.size, kCrosshairSizeLeast, kCrosshairSizeMost, 100),
                         steps(l.alpha, 0, 1, 100),
                         steps(l.gap, kCrosshairGapLeast, kCrosshairGapMost, 4),
                         steps(l.thickness, kCrosshairThinnest, kCrosshairThickest, 100),
                         steps(l.outline, 0, kCrosshairOutlineMost, 100)};
  Values v{};
  int at = 0;
  for (size_t f = 0; f < kFields; ++f)
    for (int b = kBits[f] - 1; b >= 0; --b, ++at)
      v[static_cast<size_t>(at / 5)] |= static_cast<int>(fields[f] >> b & 1u) << place(at);
  const uint32_t check = check_of(v);
  for (size_t i = kDataLetters; i < v.size(); ++i)
    v[i] = static_cast<int>(check >> (5 * (v.size() - 1 - i)) & 31u);
  std::string out = "CH";
  for (size_t i = 0; i < v.size(); ++i) {
    if (i % 5 == 0) out += '-';
    out += kLetters[static_cast<size_t>(v[i])];
  }
  return out;
}

bool read_crosshair_code(std::string_view text, CrosshairLook* out, std::string* why) {
  std::string word;
  for (const char c : text)
    if (c != '-' && c != ' ' && c != '\t' && c != '\r' && c != '\n' && c != '"') word += c;
  const bool named =
      word.size() >= 2 && (word[0] == 'C' || word[0] == 'c') && (word[1] == 'H' || word[1] == 'h');
  // Without its CH a code is still one when its letters are all there.
  if (named && word.size() != kCount) word.erase(0, 2);
  Values v{};
  bool letters = true;
  for (size_t i = 0; i < word.size() && letters; ++i) {
    const int value = value_of(word[i]);
    letters = value >= 0;
    if (letters && i < v.size()) v[i] = value;
  }
  if (word.size() != kCount || !letters)
    return refuse(why, named ? "That crosshair code has a letter wrong or missing. Copy all of it "
                               "and try again."
                             : "That is not a crosshair code. One looks like CH-01234-56789-ABCDE-"
                               "FGHJK.");
  uint32_t check = 0;
  for (size_t i = kDataLetters; i < v.size(); ++i) check = check << 5 | static_cast<uint32_t>(v[i]);
  if (check != check_of(v))
    return refuse(why,
                  "That crosshair code has a letter wrong or missing. Copy all of it and try "
                  "again.");
  Fields fields{};
  int at = 0;
  for (size_t f = 0; f < kFields; ++f)
    for (int b = 0; b < kBits[f]; ++b, ++at)
      fields[f] =
          fields[f] << 1 | static_cast<uint32_t>(v[static_cast<size_t>(at / 5)] >> place(at) & 1);
  CrosshairLook l;
  l.style = static_cast<int32_t>(fields[1]);
  for (size_t k = 0; k < 3; ++k) l.rgb[k] = static_cast<uint8_t>(fields[2 + k]);
  l.size = fields[5] / 100.0;
  l.alpha = fields[6] / 100.0;
  l.gap = fields[7] / 4.0 + kCrosshairGapLeast;
  l.thickness = fields[8] / 100.0;
  l.outline = fields[9] / 100.0;
  // Each number is in its range when writing the look again gives the same letters.
  std::string letters_again;
  for (const char c : crosshair_code(l).substr(2))
    if (c != '-') letters_again += c;
  bool same = true;
  for (size_t i = 0; i < v.size(); ++i) same = same && value_of(letters_again[i]) == v[i];
  if (!same)
    return refuse(why,
                  "That crosshair code was made by a newer version of the game. Update to use it.");
  *out = l;
  return true;
}

bool wear_crosshair(gc::Cvars& cvars, const CrosshairSettings& s, const CrosshairLook& look,
                    std::string* why) {
  // The style first: the one setting a classic look holds, so a refusal leaves the rest alone.
  const auto set = [&](const char* name, const std::string& value) {
    const gc::SetResult r = cvars.set(name, value, gc::Source::local);
    if (r == gc::SetResult::changed || r == gc::SetResult::same) return true;
    const gc::Cvar* c = cvars.find(name);
    return refuse(why, c ? gc::set_result_text(r, *c) : gc::set_result_text(r, name));
  };
  if (!set("r_crosshair", std::to_string(look.style))) return false;
  const bool white = look.rgb == std::array<uint8_t, 3>{255, 255, 255};
  const std::string colour = white
                                 ? ""
                                 : std::to_string(look.rgb[0]) + " " + std::to_string(look.rgb[1]) +
                                       " " + std::to_string(look.rgb[2]);
  if (s.mark == 0 && !set("crosshair", "1")) return false;
  if (s.plain_colour) s.plain_colour();
  return set("crosshair_image", "") && set("crosshair_color", colour) &&
         set("crosshair_size", gc::number_text(look.size)) &&
         set("crosshair_alpha", gc::number_text(look.alpha)) &&
         set("crosshair_gap", gc::number_text(look.gap)) &&
         set("crosshair_thickness", gc::number_text(look.thickness)) &&
         set("crosshair_outline", gc::number_text(look.outline));
}

void add_crosshair_code_command(gc::Console& con, CrosshairSettings& s,
                                std::function<std::span<const uint8_t>()> palette,
                                std::function<bool(std::string_view)> copy) {
  con.add_command(
      "crosshair_code",
      "crosshair_code [<code>]: Gives your crosshair as a short code to share, copied so you can "
      "paste it anywhere, or puts on the crosshair a code carries.",
      [&s, palette = std::move(palette), copy = std::move(copy)](gc::Console& c,
                                                                 const gc::Args& a) {
        std::string why;
        CrosshairLook look;
        if (a.size() < 2) {
          if (!crosshair_look(s, palette ? palette() : std::span<const uint8_t>{}, &look, &why)) {
            c.print(why);
            return;
          }
          const std::string code = crosshair_code(look);
          c.print(copy && copy(code) ? "Your crosshair: " + code + " (copied)"
                                     : "Your crosshair: " + code);
          return;
        }
        if (read_crosshair_code(a.rest(0), &look, &why) && wear_crosshair(c.cvars(), s, look, &why))
          c.print("You have the crosshair of that code now.");
        else
          c.print(why);
      });
  con.set_command_values("crosshair_code",
                         "a code: CH- and four groups of five letters and digits");
  con.set_command_related("crosshair_code", "r_crosshair crosshair_color crosshair_gap");
}

}  // namespace ge::hud
