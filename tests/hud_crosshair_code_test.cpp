// engine/hud/crosshair_code: a look written as a code reads back the same, to the code's steps, for
// every style and at every range's ends; case, spaces, dashes and the letters people mistake do not
// matter; one letter wrong, two swapped, a letter short, other text and a later version are each
// refused in a sentence and change nothing; a worn code gives another game the same settings,
// whatever it had on; the game's own mark and a picture have no code.
//
// ge:summary Tests the crosshair's code: round trips, refusals, wearing one, the command
// ge:keywords test crosshair crosshair_code crosshair-code share-code round-trip refused
// ge:skill ui testing
#include <cstdint>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "check.hpp"
#include "console/console.hpp"
#include "hud/crosshair_code.hpp"

namespace gh = ge::hud;
namespace con = ge::console;

namespace {

const gh::CrosshairLook kShaped = {.style = 9,
                                   .rgb = {0, 255, 160},
                                   .size = 1.35,
                                   .alpha = 0.8,
                                   .gap = -2.25,
                                   .thickness = 0.5,
                                   .outline = 2};

bool reads_back(const gh::CrosshairLook& look) {
  gh::CrosshairLook back;
  std::string why;
  const std::string code = gh::crosshair_code(look);
  return code.size() == 26 && gh::read_crosshair_code(code, &back, &why) && back == look &&
         gh::crosshair_code(back) == code;
}

// Whether `text` is refused with words and leaves the look alone.
bool refused(const std::string& text, std::string* why) {
  gh::CrosshairLook look = kShaped;
  why->clear();
  return !gh::read_crosshair_code(text, &look, why) && look == kShaped && !why->empty() &&
         why->back() != '\n';
}

}  // namespace

TEST(a_code_reads_back_as_the_same_look) {
  for (int32_t style = 1; style <= gh::kCrosshairStyles; ++style) {
    gh::CrosshairLook look = kShaped;
    look.style = style;
    CHECK(reads_back(look));
  }
  CHECK(reads_back({}));
  CHECK(reads_back({.style = 1,
                    .rgb = {0, 0, 0},
                    .size = gh::kCrosshairSizeLeast,
                    .alpha = 0,
                    .gap = gh::kCrosshairGapLeast,
                    .thickness = gh::kCrosshairThinnest,
                    .outline = 0}));
  CHECK(reads_back({.style = gh::kCrosshairStyles,
                    .rgb = {255, 255, 255},
                    .size = gh::kCrosshairSizeMost,
                    .alpha = 1,
                    .gap = gh::kCrosshairGapMost,
                    .thickness = gh::kCrosshairThickest,
                    .outline = gh::kCrosshairOutlineMost}));
  // Codes players have kept must read for good: this one is fixed.
  CHECK(gh::crosshair_code(kShaped) == "CH-2903Z-T08F8-271J6-8353G");
}

TEST(how_a_code_is_typed_does_not_matter) {
  const std::string code = gh::crosshair_code(kShaped);
  std::string plain, lower = "  ";
  for (const char c : code)
    if (c != '-') plain += c;
  for (const char c : code) {
    const char typed = c == '0' ? 'o' : c == '1' ? 'l' : c;
    lower += static_cast<char>(typed >= 'A' && typed <= 'Z' ? typed + 32 : typed);
    lower += c == '-' ? " " : "";
  }
  for (const std::string& text : {plain, plain.substr(2), lower, "\"" + code + "\"\n"}) {
    gh::CrosshairLook look;
    std::string why;
    CHECK(gh::read_crosshair_code(text, &look, &why) && look == kShaped);
  }
}

TEST(a_wrong_code_is_refused_in_words) {
  const std::string code = gh::crosshair_code(kShaped);
  std::string why;
  for (size_t i = 3; i < code.size(); ++i) {
    if (code[i] == '-') continue;
    std::string wrong = code;
    wrong[i] = wrong[i] == '7' ? '8' : '7';
    CHECK(refused(wrong, &why) && why.find("wrong or missing") != std::string::npos);
    wrong = code;
    wrong.erase(i, 1);
    CHECK(refused(wrong, &why));
    if (i + 1 < code.size() && code[i + 1] != '-' && code[i] != code[i + 1]) {
      wrong = code;
      std::swap(wrong[i], wrong[i + 1]);
      CHECK(refused(wrong, &why));
    }
  }
  for (const char* text : {"", "hello", "CSGO-abcde-fghij-kmnop-qrstu-vwxyz", "12345"})
    CHECK(refused(text, &why) && why.find("not a crosshair code") != std::string::npos);
  CHECK(refused("CH-", &why));
}

TEST(a_code_gives_another_game_the_same_crosshair) {
  std::vector<uint8_t> palette(768, 0);
  palette[size_t{12} * 3] = 255;  // colour 12 is red in this game alone
  con::Console first;
  gh::CrosshairSettings a;
  gh::add_crosshair_cvars(first.cvars(), a);
  std::string copied;
  gh::add_crosshair_code_command(
      first, a, [&] { return std::span<const uint8_t>(palette); },
      [&](std::string_view text) {
        copied = text;
        return true;
      });
  first.execute("crosshair_code");
  CHECK(copied.empty());  // the game's own mark has none
  first.execute(
      "r_crosshair 4; crosshair_color 12; crosshair_size 1.5; crosshair_alpha 0.75; "
      "crosshair_gap 3; crosshair_thickness 2; crosshair_outline 0; crosshair_code");
  CHECK(copied.size() == 26);

  con::Console other;
  gh::CrosshairSettings b;
  b.mark = 0;
  b.by_health = true;
  b.image = "skull";
  b.plain_colour = [&] { b.by_health = false; };
  gh::add_crosshair_cvars(other.cvars(), b);
  gh::add_crosshair_code_command(other, b, {}, {});
  other.execute("crosshair_code " + copied.substr(0, 20));
  CHECK(b.mark == 0 && b.style == 0 && b.image == "skull" && b.by_health);  // refused: untouched
  other.execute("crosshair_code " + copied);
  CHECK(b.mark == 1 && b.style == 4 && b.colour == "255 0 0" && b.image.empty());
  CHECK(b.size == 1.5 && b.alpha == 0.75 && b.gap == 3 && b.thickness == 2 && b.outline == 0);
  CHECK(!b.by_health);
  gh::CrosshairLook look_a, look_b;
  std::string why;
  CHECK(gh::crosshair_look(a, palette, &look_a, &why) && gh::crosshair_look(b, {}, &look_b, &why));
  CHECK(look_a == look_b);
}
