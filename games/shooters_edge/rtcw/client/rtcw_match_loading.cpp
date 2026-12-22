// ge:summary Return to Castle Wolfenstein's match loading picture and connecting screen laid out
// ge:keywords rtcw rtcw_joining_pieces rtcw_level_shot join-step centred-line
// ge:skill ui net
// ge:test tests/rtcw_match_loading_test.cpp
#include "shooters_edge/rtcw/client/rtcw_match_loading.hpp"

#include <utility>

#include "gen3/screen_field.hpp"

namespace shooters_edge::client {

namespace {

namespace g3 = ge::gen3;

constexpr float kServerFoot = 178, kStepFoot = 210, kLetters = 0.4F;

g3::MenuPiece centred(std::string line, float foot, const g3::MenuFonts& fonts,
                      float letters = kLetters) {
  g3::MenuPiece piece;
  piece.kind = g3::MenuPieceKind::text;
  g3::MenuTextRun& run = piece.text;
  run.scale = letters;
  run.style = g3::kMenuShadowMore;
  run.colour = {1, 1, 1, 1};
  run.x = (g3::kFieldWide - float(fonts.width(line, letters))) / 2;
  run.y = foot;
  run.text = std::move(line);
  return piece;
}

std::string step_line(const JoinShown& shown) {
  if (!shown.file.empty()) return "Downloading: " + shown.file;
  switch (shown.step) {
    case JoinShown::Step::challenge:
      return "Awaiting challenge..." + std::to_string(shown.asked);
    case JoinShown::Step::connection:
      return "Awaiting connection..." + std::to_string(shown.asked);
    case JoinShown::Step::level:
      break;
  }
  return "Awaiting gamestate...";
}

}  // namespace

std::string rtcw_level_shot(std::string_view map) {
  return map.empty() ? "menu/art/unknownmap" : "levelshots/" + std::string(map) + ".tga";
}

g3::MenuPiece rtcw_loading_piece(std::string picture) {
  g3::MenuPiece piece;
  piece.kind = g3::MenuPieceKind::picture;
  piece.rect = {0, 0, g3::kFieldWide, g3::kFieldHigh};
  piece.picture = std::move(picture);
  return piece;
}

void rtcw_greeting_pieces(std::string_view words, const g3::MenuFonts& fonts,
                          std::vector<g3::MenuPiece>& out) {
  if (words.empty()) return;
  constexpr float kStripTop = 448, kStripHigh = 14, kSmall = 0.22F;
  g3::MenuPiece& strip = out.emplace_back();
  strip.rect = {0, kStripTop, g3::kFieldWide, kStripHigh};
  strip.colour = {0.5F, 0.5F, 0.5F, 0.3F};
  out.push_back(centred(std::string(words), kStripTop + kStripHigh - 3, fonts, kSmall));
}

void rtcw_joining_pieces(const JoinShown& shown, const g3::MenuFonts& fonts,
                         std::vector<g3::MenuPiece>& out) {
  out.push_back(rtcw_loading_piece(rtcw_level_shot({})));
  out.push_back(centred("Connecting to " + shown.server, kServerFoot, fonts));
  out.push_back(centred(step_line(shown), kStepFoot, fonts));
}

}  // namespace shooters_edge::client
