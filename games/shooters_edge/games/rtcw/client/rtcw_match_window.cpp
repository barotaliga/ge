// A match's pages in the window (rtcw_match_window.hpp).
//
// ge:summary Return to Castle Wolfenstein's match pages over the window: opened, their words, drawn
// ge:keywords rtcw multiplayer rtcwmatchwindow openlimbomenu mp_quickmessage voicechat limbomessage
// ge:skill ui shooter
// ge:test tests/rtcw_match_pages_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_match_window.hpp"

#include <utility>
#include <vector>

#include "console/console.hpp"
#include "gen3/keys.hpp"
#include "gen3/menu_show.hpp"
#include "gen3/text.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_demo_play.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_match_loading.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_page_keys.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_language.hpp"

namespace shooters_edge::client {

namespace {

namespace g3 = ge::gen3;
namespace gc = ge::classic;

constexpr size_t kKeptSide = 3;
constexpr const char *kTeamKept = "mp_team", *kClassKept = "mp_playerType", *kGunKept = "mp_weapon";

std::string value_of(const ge::console::Console& c, std::string_view name) {
  const ge::console::Cvar* v = c.cvars().find(name);
  return v != nullptr ? v->value : std::string();
}

}  // namespace

RtcwMatchWindow::RtcwMatchWindow(g3::PictureBook& art, ge::console::Console* console)
    : pages(host()), art_(art), console_(console) {
  if (console_ != nullptr) add_words();
}

menu::RtcwMatchPagesHost RtcwMatchWindow::host() {
  menu::RtcwMatchPagesHost h;
  h.menus.set = [this](std::string_view name, const std::string& value) {
    if (console_ != nullptr) console_->execute(std::string(name) + " \"" + value + "\"");
  };
  h.menus.command = [this](const std::string& line) {
    if (console_ != nullptr) console_->execute(line);
  };
  h.frame.setting = [this](std::string_view name) {
    if (console_ == nullptr) return std::string();
    const ge::console::Cvar* cvar = std::as_const(*console_).cvars().find(name);
    return cvar != nullptr ? cvar->value : std::string();
  };
  h.picked = [this] { keep_pick(); };
  h.film = [this](const std::string& name) {
    std::string bytes;
    return open_ && open_(g3::film_path(name), bytes);
  };
  return h;
}

void RtcwMatchWindow::keep(const char* name, int32_t number) {
  const std::string text = std::to_string(number);
  if (console_ != nullptr && value_of(*console_, name) != text)
    console_->cvars().set(name, text, ge::console::Source::local);
}

void RtcwMatchWindow::keep_pick() {
  if (pages.pick.side == hud::kRtcwWatchers) return;  // the side he last fought on is kept
  keep(kTeamKept, pages.pick.team());
  keep(kClassKept, int32_t(pages.pick.play_as));
  keep(kGunKept, pages.pick.gun);
}

void RtcwMatchWindow::add_words() {
  using ge::console::Args, ge::console::Console;
  console_->add_command("openlimbomenu",
                        "openlimbomenu: Opens the page to pick a side, a class and a weapon.",
                        [this](Console&, const Args&) { open_sides(); });
  console_->add_command("closelimbomenu", "closelimbomenu: Puts that page away.",
                        [this](Console&, const Args&) {
                          if (pages.sides_up()) pages.close();
                        });
  console_->add_command(
      "mp_quickmessage", "mp_quickmessage: Opens the list of things to say.",
      [this](Console&, const Args&) {
        if (joined_ && !pages.sides_up())
          pages.open_messages(say_by_number ? menu::kRtcwSayListByNumber : menu::kRtcwSayList);
      });
  const auto call = [this](const char* word, const char* help, std::string_view ask) {
    console_->add_command(word, help, [this, ask](Console& c, const Args& a) {
      if (joined_ && a.size() == 2) c.execute(std::string(ask) + " " + a[1]);
    });
  };
  call("voicechat", "voicechat <call>: Calls something out to everyone in the match.", "cmd vsay");
  call("voiceteamchat", "voiceteamchat <call>: Calls something out to your side.", "cmd vsay_team");
  console_->add_command("limbomessage",
                        "limbomessage <side> <class> <weapon>: Says what you will come back as.",
                        [this](Console&, const Args& a) {
                          constexpr size_t kWords = 4;
                          if (a.size() != kWords) return;
                          told = hud::rtcw_say("You will spawn as an");
                          for (const size_t n : {1, 2, 0, 3})
                            told.append(" ").append(hud::rtcw_say(n == 0 ? "with a" : a[n]));
                          told += '.';
                          told_at = now_ms_;
                        });
}

void RtcwMatchWindow::read(const g3::ScriptOpen& open) {
  open_ = open;
  films_ = {};
  language_ = hud::rtcw_language();
  // The campaign's packs lay out none: nothing opens.
  readable_ = pages.read(hud::rtcw_page_open(open), nullptr);
}

void RtcwMatchWindow::close() {
  pages.close();
  films_ = {};
  joined_ = called_ = played_ = false;
  took_ = 0;
  told.clear();
}

void RtcwMatchWindow::open_sides() {
  if (joined_) pages.open_sides(side_);
}

// A side come to without the page (a typed word, the server's own choice): the pick follows it.
void RtcwMatchWindow::took_side(const gc::RtcwPlayerState& me) {
  if (side_ == 0 || side_ == hud::kRtcwWatchers || pages.sides_up()) return;
  if (me.move_type != gc::kRtcwMoveNormal || (me.move_flags & gc::kRtcwFlagLimbo) != 0) return;
  const auto now = menu::RtcwPlayAs(std::clamp(me.stats[gc::kRtcwStatPlayerClass], 0, 3));
  const int32_t stands = side_ * 4 + int32_t(now);
  if (std::exchange(took_, stands) == stands) return;
  if (pages.pick.side != side_ || pages.pick.play_as != now)
    pages.pick = {.side = side_, .play_as = now, .gun = 0};
  keep_pick();
}

void RtcwMatchWindow::follow(const RtcwDemoView& view, int32_t now_ms) {
  const gc::RtcwPlayerState& me = view.player;
  if (!std::exchange(joined_, true) && console_ != nullptr) {
    const auto kept = [this](const char* name) { return value_of(*console_, name); };
    pages.pick = menu::RtcwMatchPick::kept(kept(kTeamKept), kept(kClassKept), kept(kGunKept));
  }
  now_ms_ = now_ms;
  if (language_ != hud::rtcw_language() && open_) {  // the pages again, in its words
    read(g3::ScriptOpen(open_));
    called_ = false;
  }
  const int32_t side = me.persistant[kKeptSide];
  side_ = (me.move_flags & gc::kRtcwFlagFollow) != 0 ? 0 : side;
  played_ = played_ || (side_ != 0 && side_ != hud::kRtcwWatchers);
  took_side(me);
  pages.tell(view.match.texts, view.match.page_chat);
  const bool over = me.move_type == gc::kRtcwMoveIntermission;
  const bool begins = view.match.texts && view.match.texts->counts_to != 0;
  const bool wanted =
      !over && ((me.move_flags & gc::kRtcwFlagLimbo) != 0 || side == hud::kRtcwWatchers || begins);
  if (std::exchange(called_, wanted) == wanted || !pops_up) return;
  if (wanted && view.watches && !played_) return;  // his key still opens it
  if (wanted)
    open_sides();
  else if (pages.sides_up())
    pages.close();
}

bool RtcwMatchWindow::input(const PageInput& ask) {
  if (!pages.up() || ask.queue == nullptr) return false;
  if (rtcw_page_pointer(ask, pointer_x_, pointer_y_)) pages.pointer(pointer_x_, pointer_y_);
  bool escape = false;
  rtcw_page_keys(ask, [&](int32_t key, bool down, std::string_view /*name*/) {
    if (key < 0 || !pages.up()) return;
    escape = escape || (key == g3::kKeyyEscape && down);
    pages.key(key, down);
  });
  return escape;
}

// Over the whole window, black where the field ends.
void RtcwMatchWindow::cover(ge::ui::DrawList& dl, std::span<const g3::MenuPiece> pieces, int width,
                            int height) {
  dl.rect({0, 0, float(width), float(height)}, {0, 0, 0, 1});
  g3::draw_menu_pieces(dl, art_, pages.fonts(), pieces, rtcw_page_field(width, height));
}

bool RtcwMatchWindow::draw_loading(ge::ui::DrawList& dl, const std::string& map, int width,
                                   int height) {
  if (!readable_) return false;
  std::string shot = rtcw_level_shot(map);
  if (g3::named_picture(art_, shot) == nullptr) shot = rtcw_level_shot({});
  std::vector<g3::MenuPiece> pieces{rtcw_loading_piece(std::move(shot))};
  rtcw_greeting_pieces(rtcw_play_greeting(map).greeting, pages.fonts(), pieces);
  cover(dl, pieces, width, height);
  return true;
}

bool RtcwMatchWindow::draw_joining(ge::ui::DrawList& dl, const JoinShown& shown, int width,
                                   int height) {
  if (!readable_) return false;
  std::vector<g3::MenuPiece> pieces;
  rtcw_joining_pieces(shown, pages.fonts(), pieces);
  cover(dl, pieces, width, height);
  return true;
}

ViewRect RtcwMatchWindow::view_box(int width, int height) const {
  constexpr ge::ui::Rect kSeen{10, 158, 420, 312};
  if (!pages.sides_up() || width <= 0 || height <= 0) return {};
  const ge::ui::Rect at = rtcw_page_field(width, height).fit(kSeen)(kSeen);
  return {int(at.x), int(at.y), int(at.w), int(at.h)};
}

void RtcwMatchWindow::draw(ge::ui::DrawList& dl, double t, int width, int height) {
  if (!pages.up()) return;
  const auto now = int32_t(int64_t(t * 1000));
  pages.advance(now);
  std::vector<g3::MenuPiece> pieces;
  pages.draw(pieces);
  const g3::ScreenField field = rtcw_page_field(width, height);
  const g3::FilmRead read = [this](std::string_view path, std::string& bytes) {
    return open_ && open_(std::string(path), bytes);
  };
  const g3::MenuPieceHook film = [&](const g3::MenuPiece& piece, const g3::FieldFit& fit) {
    if (piece.kind != g3::MenuPieceKind::film) return;
    const int32_t playing =
        g3::film_play(films_, read, piece.picture, 0, 0, 0, 0, g3::kFilmLoop, now);
    if (playing < 0) return;
    g3::film_run(films_, playing, now);
    const ge::ui::Image* frame = g3::film_picture(films_, playing);
    if (frame == nullptr) return;
    ge::ui::Box box;
    box.rect = fit({piece.rect.x, piece.rect.y, piece.rect.w, piece.rect.h});
    box.fill = ge::ui::solid({1, 1, 1, 1});
    box.image = frame;
    box.uv = {0, 0, float(frame->width), float(frame->height)};
    box.feather = 0;
    dl.box(box);
  };
  g3::draw_menu_pieces(dl, art_, pages.fonts(), pieces, field, g3::FieldSide::middle, film);
  if (pointed && pages.sides_up()) draw_rtcw_page_pointer(dl, art_, field, pointer_x_, pointer_y_);
}

}  // namespace shooters_edge::client
