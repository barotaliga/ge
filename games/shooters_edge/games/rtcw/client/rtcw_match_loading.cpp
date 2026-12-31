// ge:summary Return to Castle Wolfenstein's match loading picture and connecting screen laid out
// ge:keywords rtcw rtcw_joining_pieces rtcw_level_shot join-step centred-line
// ge:keywords download-progress
// ge:skill ui net
// ge:test tests/rtcw_match_loading_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_match_loading.hpp"

#include <utility>

#include "gen3/screen_field.hpp"
#include "shooters_edge/client/join/download_words.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_language.hpp"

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
  switch (shown.step) {
    case JoinShown::Step::challenge:
      return hud::rtcw_say("Awaiting challenge...%i", {std::to_string(shown.asked)});
    case JoinShown::Step::connection:
      return hud::rtcw_say("Awaiting connection...%i", {std::to_string(shown.asked)});
    case JoinShown::Step::level:
      break;
  }
  return hud::rtcw_say("Awaiting gamestate...");
}

// The file coming down, on a grey band: what is told of it, a line each, and below the band how
// much of it is here.
void download_pieces(const JoinShown& shown, const g3::MenuFonts& fonts,
                     std::vector<g3::MenuPiece>& out) {
  constexpr g3::MenuColour kYellow{1, 1, 0, 1};
  constexpr float kBandTop = 315, kBandHigh = 83, kToldLeft = 260, kCopiedFoot = 470;
  g3::MenuPiece& band = out.emplace_back();
  band.rect = {0, kBandTop, g3::kFieldWide, kBandHigh};
  band.colour = {0.3F, 0.3F, 0.3F, 0.8F};
  const auto put = [&](g3::MenuPiece line) {
    line.text.colour = kYellow;
    out.push_back(std::move(line));
  };
  const auto from = [&](float left, float foot, std::string words) {
    if (words.empty()) return;
    g3::MenuPiece line = centred(std::move(words), foot, fonts);
    line.text.x = left;
    put(std::move(line));
  };
  const auto plain = [&](float foot, std::string words) {
    g3::MenuPiece line = centred(std::move(words), foot, fonts);
    line.text.style = 0;
    put(std::move(line));
  };

  DownloadWords words = download_words(shown);
  struct Told {
    const char* name;
    float left, foot;
    std::string DownloadWords::*is;
  };
  constexpr Told kTold[] = {{"Downloading:", 92, 340, &DownloadWords::file},
                            {"Estimated time left:", 35, 365, &DownloadWords::left},
                            {"Transfer rate:", 86, 390, &DownloadWords::rate}};
  // Until the time can be told, its word stands in the middle.
  const bool guessing = words.rate.empty() || shown.size <= 0;
  for (const Told& t : kTold) {
    from(t.left, t.foot, hud::rtcw_say(t.name));
    if (guessing && t.is == &DownloadWords::left)
      plain(t.foot, words.left);
    else
      from(kToldLeft, t.foot, words.*t.is);
  }
  plain(kCopiedFoot, std::move(words.copied));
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
  out.push_back(centred(hud::rtcw_say("Connecting to %s", {shown.server}), kServerFoot, fonts));
  if (shown.file.empty())
    out.push_back(centred(step_line(shown), kStepFoot, fonts));
  else
    download_pieces(shown, fonts, out);
}

}  // namespace shooters_edge::client
