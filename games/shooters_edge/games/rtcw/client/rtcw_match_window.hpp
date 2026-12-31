// A MATCH'S PAGES IN THE WINDOW: menu/rtcw_match_pages.hpp run over a joined multiplayer server.
//
//   window.read(open);                       // once for each set of files
//   window.follow(view, now_ms);             // each frame of a joined match
//   if (window.ask().up) window.input(in), window.draw(dl, t, w, h);
//   rtcw_own_hands().setup = window.pages.pick.setup();
//
// - **The page of the sides opens by itself** when the player begins to watch, waits for the next
//   wave or the match has not begun, and goes when none of these holds; a player who puts it away
//   is left alone until the next time one begins. Never as the match's end is shown, and never to
//   one who joined to watch (`RtcwDemoView::watches`) until he has been on a side.
// - **Words**: `openlimbomenu`, `closelimbomenu`, `mp_quickmessage` (by
//   numbers), `voicechat <call>` to all and `voiceteamchat <call>` to the side.
// - What a player will come back as is told in the middle of the screen (`told`).
//
// ge:summary Return to Castle Wolfenstein's side and class page and things to say, in the window
// ge:keywords rtcw multiplayer rtcwmatchwindow openlimbomenu mp_quickmessage voicechat limbo
// ge:keywords cg_popuplimbomenu page-film auto-open
// ge:skill ui shooter
// ge:test tests/rtcw_match_pages_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>

#include "gen3/films.hpp"
#include "gen3/picture_book.hpp"
#include "shooters_edge/client/module/game_screen.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_state.hpp"
#include "shooters_edge/games/rtcw/menu/rtcw_match_pages.hpp"

namespace shooters_edge::client {

struct RtcwDemoView;

class RtcwMatchWindow {
 public:
  // Both outlive this; `console` null: the pages' words go nowhere.
  RtcwMatchWindow(ge::gen3::PictureBook& art, ge::console::Console* console);

  void read(const ge::gen3::ScriptOpen& open);
  void follow(const RtcwDemoView& view, int32_t now_ms);
  void close();

  PageAsk ask() const { return {.up = pages.up(), .stands = false, .own_pointer = true}; }
  bool input(const PageInput& in);
  void draw(ge::ui::DrawList& dl, double t, int width, int height);
  // While a match's level (its bare name) loads: its picture. While its server is asked to take
  // the player: how far that has come. False: the packs hold no match's pages.
  bool draw_loading(ge::ui::DrawList& dl, const std::string& map, int width, int height);
  bool draw_joining(ge::ui::DrawList& dl, const JoinShown& shown, int width, int height);
  // Where the page of the sides leaves the game to be seen; `w` 0 while it is not up.
  ViewRect view_box(int width, int height) const;

  menu::RtcwMatchPages pages;
  bool pointed = true;        // the game's own pointer is drawn over them
  bool pops_up = true;        // the page of the sides opens by itself
  bool say_by_number = true;  // what to say is picked by its number
  std::string told;           // what the player comes back as, and when it was said
  int32_t told_at = 0;

 private:
  menu::RtcwMatchPagesHost host();
  void add_words();
  void open_sides();
  void keep(const char* name, int32_t number);
  void keep_pick();
  void took_side(const ge::classic::RtcwPlayerState& me);
  void cover(ge::ui::DrawList& dl, std::span<const ge::gen3::MenuPiece> pieces, int width,
             int height);

  ge::gen3::PictureBook& art_;
  ge::console::Console* console_;
  ge::gen3::ScriptOpen open_;
  int32_t language_ = 0;  // the pages were read in
  ge::gen3::Films films_;
  int32_t side_ = 0;  // as last followed; 0 while another is watched
  int32_t took_ = 0;  // the side and class he last stood in, as one number
  int32_t now_ms_ = 0;
  bool readable_ = false;                 // the packs lay out the page of the sides
  bool joined_ = false, called_ = false;  // called: one of the reasons to be up holds
  bool played_ = false;                   // on a side at some time since he joined
  float pointer_x_ = 0, pointer_y_ = 0;
};

}  // namespace shooters_edge::client
