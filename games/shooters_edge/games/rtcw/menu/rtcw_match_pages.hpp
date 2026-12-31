// A MULTIPLAYER MATCH'S OWN PAGES, as the packs lay them out (`ui_mp/ingame.txt`): the one where a
// player takes a side, a class and a weapon and reads the goals, and the lists of things to say.
// The third generation's kit runs the files (gen3/menu_stage.hpp); here is what the game adds.
//
//   RtcwMatchPages pages(host);
//   if (!pages.read(open, &why)) ...
//   pages.tell(texts, chat);                      // each frame: what the server tells of the match
//   pages.open_sides(own_side);                   // 0: whoever is watched has another
//   pages.open_messages(kRtcwSayList);
//   pages.advance(now_ms);  pages.draw(pieces);   // each frame, over the HUD
//   move.class_setup = pages.pick.setup();        // each move of a joined match
//
// - **The pick** (`RtcwMatchPick`) holds from one opening to the next. A side taken, and a class,
//   puts the side's own gun back; a medic and an engineer carry no other. A soldier picks among
//   seven, a lieutenant among the first three.
// - **Put away by its button**, the page asks the server for the side when it is a new one, and the
//   player is told what comes back as; put away by Escape it asks for nothing.
// - **A goal** is shown by the words for the side picked and its picture, a film where the map
// names
//   one; the map's own while none is chosen.
// - The match shows through the page's own picture while the goals are not up.
//
// ge:summary Return to Castle Wolfenstein's side, class and weapon page, and its things to say
// ge:keywords rtcw multiplayer match-pages rtcw_match_pages rtcwmatchpick team-menu class-menu
// ge:keywords limbo weapon-list spawn-list quick-message voice-menu class-setup objectives-page
// ge:skill ui gen3
// ge:test tests/rtcw_match_pages_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "gen3/menu_draw.hpp"
#include "gen3/menu_file.hpp"
#include "gen3/menu_font.hpp"
#include "gen3/menu_stage.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_match_told.hpp"

namespace shooters_edge::menu {

inline constexpr const char* kRtcwMatchPages = "ui_mp/ingame.txt";
inline constexpr const char* kRtcwSidePage = "wm_limboView";
inline constexpr const char* kRtcwSayList = "wm_quickmessage";
inline constexpr const char* kRtcwSayListByNumber = "wm_quickmessageAlt";

// The classes as the server numbers them.
enum class RtcwPlayAs : uint8_t { soldier, medic, engineer, lieutenant };

struct RtcwMatchPick {
  int32_t side = hud::kRtcwAxis;
  RtcwPlayAs play_as = RtcwPlayAs::soldier;
  int32_t gun = 0;  // the weapon's number; 0 until something was picked
  // What every move carries of it.
  int8_t setup() const;
  // The three settings that keep it (`mp_team`, `mp_playerType`, `mp_weapon`), numbers as text; one
  // that names nothing is the first of its kind.
  static RtcwMatchPick kept(const std::string& team, const std::string& type,
                            const std::string& weapon);
  int32_t team() const { return side - hud::kRtcwAxis; }  // as `mp_team` counts
  // What the server is told to put him there.
  std::string asks() const;
};

struct RtcwMatchPagesHost {
  // What the menus ask of the game; `word`, `chosen` and the pages' own settings are theirs.
  ge::gen3::MenuHost menus;
  ge::gen3::MenuFrame frame;                          // what they show of it
  std::function<bool(const std::string& name)> film;  // whether the packs have it
  std::function<void()> picked;                       // the page is put away with its pick made
};

class RtcwMatchPages {
 public:
  explicit RtcwMatchPages(RtcwMatchPagesHost host);
  RtcwMatchPages(const RtcwMatchPages&) = delete;
  RtcwMatchPages& operator=(const RtcwMatchPages&) = delete;

  // Every page of the list. False when the packs lay out no page for the sides.
  bool read(const ge::gen3::ScriptOpen& open, std::string* why);
  void tell(std::shared_ptr<const hud::RtcwMatchTexts> texts,
            std::span<const hud::RtcwSaidLine> chat);

  // `side` the player's own as the server has it, 0 to leave the last pick; false: no such page.
  bool open_sides(int32_t side);
  bool open_messages(std::string_view list);
  void close();

  bool up() const { return stage_.showing() > 0; }
  bool sides_up() const { return up() && sides_; }

  void pointer(float x, float y) { stage_.pointer(x, y); }
  void key(int32_t key, bool down);
  void advance(int32_t now_ms);
  void draw(std::vector<ge::gen3::MenuPiece>& out) const;
  const ge::gen3::MenuFonts& fonts() const { return fonts_; }

  RtcwMatchPick pick;

 private:
  using Args = ge::gen3::MenuArgs;
  struct Word {
    std::string_view name;
    void (RtcwMatchPages::*run)(Args&);
  };
  static std::span<const Word> words();

  ge::gen3::MenuHost host_of(ge::gen3::MenuHost menus);
  ge::gen3::MenuFrame frame_of(ge::gen3::MenuFrame frame);
  std::string setting(std::string_view name) const;
  void keep(std::string_view name, std::string value);

  void word_name(Args& args);
  void word_pick(Args& args);
  void word_part(Args& args);
  void word_spawns(Args& args);
  void word_goal(Args& args);
  void word_done(Args& args);
  void word_say(Args& args);
  void word_class(Args& args);
  void word_first_view(Args& args);
  void word_arms(Args& args);

  void take(int32_t kind, int32_t number);
  void chosen(float feeder, int32_t row);
  void put_picture(std::string_view item, const std::string& picture);
  void show(std::string_view item, bool on);
  void show_goal(int32_t goal);
  void show_pick();
  void chat_lines(std::vector<ge::gen3::MenuPiece>& out, const ge::gen3::MenuPiece& at) const;

  std::function<bool(const std::string&)> film_;
  std::function<void()> picked_;
  std::function<void(std::string_view, const std::string&)> set_out_;
  std::function<void(const std::string&)> command_;
  std::function<std::string(std::string_view)> setting_out_;
  std::map<std::string, std::string, std::less<>> own_;  // the pages' own settings
  std::shared_ptr<const hud::RtcwMatchTexts> texts_;
  std::vector<hud::RtcwSaidLine> chat_;
  int32_t side_now_ = 0;  // as the server had it when the page opened
  int32_t spawn_ = 0;     // the row chosen, 0 any
  bool sides_ = false;

  ge::gen3::MenuSet set_;
  ge::gen3::MenuFonts fonts_;
  ge::gen3::MenuFrame frame_;
  ge::gen3::MenuStage stage_;
};

}  // namespace shooters_edge::menu
