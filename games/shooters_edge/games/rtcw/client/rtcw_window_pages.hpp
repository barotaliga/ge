// THE CAMPAIGN'S PAGES IN THE WINDOW: menu/rtcw_pages.hpp run over a level being played. The level
// opens them (a briefing, a paper, a book), the player his notebook; while one is up it has the
// keys and the pointer, and every one but a book makes the level stand.
//
//   pages.follow(view, map, levels);              // each frame of a level played, before the HUD
//   if (pages.ask().up) pages.input(in), pages.draw(dl, art, w, h);
//
// - What a page tests is asked of what it set itself, then of what the server tells (the level's
//   name, the episode, the objectives met), then of the settings.
// - A briefing the packs do not have begins the level at once.
// - While a scene's camera has the view, ESCAPE, SPACE and ENTER ask the level to end the scene,
//   and no key opens the menu.
// - The credits roll over the last level; put away, the game is left for the title.
//
// ge:summary Return to Castle Wolfenstein's briefing, notebook, books and papers over the window
// ge:keywords rtcw window-pages rtcwwindowpages notebook briefing page_input draw_page pointer
// ge:keywords key-of-usage level-begins objectives episode skip-scene
// ge:skill ui shooter
// ge:test tests/rtcw_window_pages_test.cpp
#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <string_view>

#include "gen3/picture_book.hpp"
#include "gen3/screen_field.hpp"
#include "shooters_edge/client/module/game_screen.hpp"
#include "shooters_edge/games/rtcw/menu/rtcw_pages.hpp"

namespace shooters_edge::client {

struct RtcwDemoView;

class RtcwWindowPages {
 public:
  // `binds` the game's (null: none), `console` what the pages' scripts run their words in (null:
  // nowhere). `art` draws the pages. All outlive this.
  RtcwWindowPages(ge::gen3::PictureBook& art, const std::map<std::string, std::string>* binds,
                  ge::console::Console* console);

  // The packs' pages read (once for each set of files); nothing is open.
  void read(const ge::gen3::ScriptOpen& open);
  // A frame of the level `map`, the player's `levels`th: what it told opens and closes the pages.
  void follow(const RtcwDemoView& view, std::string_view map, int levels);
  void close();
  void open_notebook();
  void roll_credits();

  PageAsk ask() const;
  // The frame's keys and pointer. True when ESCAPE was a page's.
  bool input(const PageInput& in);
  void draw(ge::ui::DrawList& dl, double t, int width, int height);
  // While `map` loads (its file or its bare name): its briefing over the whole window. False: the
  // packs have none.
  bool draw_loading(ge::ui::DrawList& dl, std::string_view map, int width, int height);

  bool pointed = true;  // the game's own pointer is drawn over them
  menu::RtcwPages pages;
  menu::RtcwPages outside;  // what the main menu's files hold: a loading level's page, the credits

 private:
  menu::RtcwPagesHost host();
  void leave();  // the game is over: for the title
  std::string setting(std::string_view name) const;
  void key(int32_t key, bool down, bool book_key);
  bool skips_scene(const PageInput& in);  // true: by ESCAPE
  menu::RtcwPages& front() { return rolling_ ? outside : pages; }

  ge::gen3::PictureBook& art_;
  const std::map<std::string, std::string>* binds_;
  ge::console::Console* console_;
  std::map<std::string, std::string> set_;  // what the pages' own scripts set
  std::string coming_;                      // the level loading, while its page is drawn
  std::string map_, system_;                // the level's name, and what its server tells of it
  int levels_ = -1;
  int32_t opened_ = 0, closed_ = 0, told_ = 0;  // as last followed
  int32_t started_ = 0;                         // rtcw_play_started() as the briefing opened
  bool playing_ = false, rolling_ = false;      // rolling: the credits are up
  bool scene_ = false;                          // a scene's camera has the view
  float pointer_x_ = 0, pointer_y_ = 0;         // on the field of 640 x 480
};

}  // namespace shooters_edge::client
