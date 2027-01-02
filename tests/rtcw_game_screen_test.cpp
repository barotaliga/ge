// Tests: Return to Castle Wolfenstein's own screen (games/shooters_edge/games/rtcw/client/
// rtcw_game_screen.hpp) over a playback: its HUD's file drawn for the watched player, the shared
// crosshair settings and 2D switch answered, the packs' texts said in the messages, a scripted
// scene's lens between its bands, and another game's frame left alone.
//
// ge:summary Tests of Return to Castle Wolfenstein's own screen: HUD, texts, a scene's bands
// ge:keywords test rtcw game-screen hud-draw letterbox lens crosshair-settings draw2d
// ge:skill testing ui
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <numbers>
#include <string>
#include <utility>
#include <vector>

#include "check.hpp"
#include "hud/crosshair.hpp"
#include "lab/png.hpp"
#include "rtcw_tape.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/client/content/classic_pictures.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/remix/remix.hpp"
#include "shooters_edge/client/sound/directed_music.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_game_screen.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_hud_draw.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_lent.hpp"
#include "ui/draw.hpp"
#include "vfs/zip.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace cn = shooters_edge::net;
using Op = shooters_edge::hud::RtcwHudOp;
using rtcw_tape::Tape;
using rtcw_tape::Watch;

std::vector<uint8_t> bytes_of(const char* text) {
  const std::string s(text);
  return {s.begin(), s.end()};
}

// A HUD of one item, the health, a text by name and a camera's path.
cl::SearchPath packs() {
  cl::SearchPath path;
  std::string error;
  const auto zip = ge::vfs::write_stored_zip(
      {{"ui/hud.txt", bytes_of("{ loadMenu { \"ui/one.menu\" } }")},
       {"ui/one.menu", bytes_of("{ menuDef { name \"left\" visible 1 rect 40 440 100 32\n"
                                "itemDef { rect 5 0 32 32 visible 1 ownerdraw 4 textscale .5 "
                                "forecolor 1 1 1 1 } } }")},
       // A picture file of one pixel, plain.
       {"gfx/2d/backtile.tga", {0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 1, 0, 24, 0, 9, 9, 9}},
       {"text/strings.txt",
        bytes_of("\"0\" \"1\" \"2\" \"3\" \"4\" \"5\" \"You found a secret area!\"")}});
  CHECK_MSG(ge::classic::content::add_archive(path, "pak0.pk3", zip, error), error);
  return path;
}

bool says(const cl::RtcwGameScreen& s, std::string_view text) {
  return std::any_of(s.ops.begin(), s.ops.end(), [&](const Op& op) { return op.text == text; });
}

struct Window {
  cl::SearchPath files = packs();
  cl::Screen2D shared;
  cl::RtcwGameScreen screen{*cl::client_module("rtcw"), {.files = &files, .shared_2d = &shared}};
  ge::ui::DrawList list;
  ge::hud::CrosshairSettings crosshair;
  // Whether the screen has a lens of its own for the frame, on a window as tall as three to four.
  bool lens_of(const cl::DemoState& s, double* out) const {
    constexpr uint32_t kAcross = 1024;
    return screen.demo_fov_y(s, 90, true, kAcross, kAcross / 4 * 3, *out);
  }
  bool draw(const cl::DemoState& s, bool with_crosshair = true) {
    list.begin(1280, 720);
    return screen.draw_recorded(list, s, nullptr, 0, 1, 1280, 720, {},
                                with_crosshair ? &crosshair : nullptr);
  }
};

int crosshairs(const cl::RtcwGameScreen& s) {
  return int(std::count_if(s.ops.begin(), s.ops.end(), [](const Op& op) {
    return op.name.find("crosshair") != std::string::npos;
  }));
}

}  // namespace

// The window that plays a match's recording has the campaign's packs open: the match's HUD comes
// from the match's own, and the campaign's is back for a recording of the campaign.
TEST(a_recording_is_drawn_with_the_packs_of_its_own_program) {
  const std::filesystem::path root =
      std::filesystem::temp_directory_path() / "ge_rtcw_screen_packs";
  std::filesystem::remove_all(root);
  std::filesystem::create_directories(root / "main");
  // One item, a word: the campaign's HUD says one, the match's another.
  const auto pack = [&root](const char* name, const std::string& word) {
    const std::string page =
        "{ menuDef { name \"left\" visible 1 rect 40 440 100 32\nitemDef { "
        "rect 5 0 90 32 visible 1 type 0 text \"" +
        word + "\" textscale .5 forecolor 1 1 1 1 } } }";
    const auto zip =
        ge::vfs::write_stored_zip({{"ui/hud.txt", bytes_of("{ loadMenu { \"ui/one.menu\" } }")},
                                   {"ui_mp/hud.txt", bytes_of("{ loadMenu { \"ui/one.menu\" } }")},
                                   {"ui/one.menu", bytes_of(page.c_str())}});
    CHECK(ge::lab::write_file((root / "main" / name).string(), zip));
  };
  pack("pak0.pk3", "both");
  pack("sp_pak1.pk3", "campaign");
  pack("mp_pak0.pk3", "match");
  cl::SearchPath files;
  std::string error;
  CHECK_MSG(ge::classic::content::open_game_dir(root.string(), "", files, error,
                                                *ge::classic::content::find_profile("rtcw")),
            error);
  cl::Screen2D shared;
  cl::RtcwGameScreen screen{*cl::client_module("rtcw"), {.files = &files, .shared_2d = &shared}};
  ge::ui::DrawList list;
  const auto shows = [&](const cl::DemoState& s, const char* word) {
    list.begin(1280, 720);
    return screen.draw_recorded(list, s, nullptr, 0, 1, 1280, 720, {}, nullptr) &&
           says(screen, word);
  };
  Tape<cn::RtcwSpRecords> alone(49);
  alone.begin();
  alone.tick();
  Watch campaign(std::move(alone.file));
  campaign.next();
  Tape<cn::RtcwMpRecords> many(60);
  many.begin();
  many.tick();
  Watch match(std::move(many.file));
  match.next();
  CHECK(shows(campaign.demo.state, "campaign"));
  CHECK(shows(match.demo.state, "match"));
  CHECK(shows(campaign.demo.state, "campaign"));
  std::filesystem::remove_all(root);
}

TEST(the_hud_of_the_packs_is_drawn_for_the_watched_player) {
  Tape<cn::RtcwSpRecords> t(49);
  t.now.player.weapon = 3;
  t.begin();
  t.tick();
  t.tick({"cp secretarea"});
  Window w;
  ge::ui::DrawList nothing;
  nothing.begin(640, 480);
  // The texts are at hand once the level begins to load.
  CHECK(!w.screen.draw_loading(nothing, "rtcw", "village1", 640, 480));
  Watch play(std::move(t.file));
  play.next();
  const cl::DemoState& s = play.demo.state;
  CHECK(w.draw(s));
  CHECK(says(w.screen, "80"));
  CHECK(crosshairs(w.screen) == 1);
  CHECK(w.draw(s, false) && crosshairs(w.screen) == 0);
  w.shared.draw2d = 1;  // all but the status bar
  CHECK(w.draw(s) && !says(w.screen, "80") && crosshairs(w.screen) == 1);
  w.shared.draw2d = 0;
  CHECK(w.draw(s) && w.screen.ops.empty());
  w.shared.draw2d = 2;
  play.next();
  CHECK(w.draw(s));
  CHECK_MSG(says(w.screen, "You found a secret area!"), "the message is not drawn");
  w.screen.set_aside();
}

TEST(a_shared_style_is_drawn_in_the_marks_place) {
  const auto look = [](auto& t) {
    t.begin();
    t.tick();
    Window w;
    Watch play(std::move(t.file));
    play.next();
    const cl::DemoState& s = play.demo.state;
    CHECK(w.draw(s));
    const size_t plain = w.list.size();
    w.crosshair.style = 1;
    w.crosshair.alpha = 0.5;
    w.crosshair.gap = 6, w.crosshair.thickness = 2, w.crosshair.outline = 0;
    CHECK(w.draw(s) && w.list.size() > plain);
    CHECK(std::ranges::count(w.screen.ops, shooters_edge::hud::kRtcwStyledMark, &Op::name) == 1);
    CHECK(w.screen.art.crosshair_style.alpha == 1);  // as solid as the game's default gets
    CHECK(w.screen.art.crosshair_style.gap == 6);
    CHECK(w.screen.art.crosshair_style.thickness == 2 && w.screen.art.crosshair_style.outline == 0);
    CHECK(crosshairs(w.screen) == 1);
    CHECK(w.draw(s, false) && crosshairs(w.screen) == 0);
    w.screen.set_aside();
  };
  Tape<cn::RtcwSpRecords> campaign(49);
  campaign.now.player.weapon = 3;
  look(campaign);
  Tape<cn::RtcwMpRecords> match(60);
  match.now.player.weapon = 3;
  look(match);
}

TEST(a_match_says_itself_whom_you_watch_and_that_you_only_watch) {
  const auto told = [](int32_t side, int32_t flags) {
    Tape<cn::RtcwMpRecords> t(60);
    t.now.player.persistant[3] = side;
    t.now.player.move_flags = flags;
    t.begin();
    t.tick();
    Window w;
    Watch play(std::move(t.file));
    play.next();
    CHECK(w.draw(play.demo.state));
    const bool says = w.screen.says_watched();
    w.screen.set_aside();
    return says;
  };
  CHECK(!told(1, 0));  // a player's own eyes
  CHECK(told(1, ge::classic::kRtcwFlagFollow));
  CHECK(told(3, 0));  // SPECTATOR
}

// On an upright video's small screen the game's own line names the watched player, the bars are
// larger than the field's width makes them, and nothing leaves the screen.
TEST(an_upright_videos_hud_is_large_and_whole) {
  constexpr int kAcross = 324, kDown = 390;
  constexpr float kPlain = float(kAcross) / 640;
  Tape<cn::RtcwMpRecords> t(60);
  t.now.player.persistant[3] = 1;
  t.begin();
  t.tick();
  Window w;
  Watch play(std::move(t.file));
  play.next();
  w.screen.aim_at = ge::ui::Vec2{float(kAcross) / 2, 300};
  w.list.begin(kAcross, kDown);
  CHECK(
      w.screen.draw_recorded(w.list, play.demo.state, nullptr, 0, 1, kAcross, kDown, {}, nullptr));
  CHECK(w.screen.says_watched() && says(w.screen, "following"));
  w.screen.set_aside();

  using Kind = Op::Kind;
  std::vector<Op> ops;
  ops.reserve(4);
  const auto add = [&ops](Kind kind, Op::Side side, shooters_edge::hud::RtcwRect at) {
    Op& op = ops.emplace_back();
    op.kind = kind, op.side = side, op.at = at;
  };
  add(Kind::fill, Op::Side::left, {10, 440, 20, 30});
  add(Kind::fill, Op::Side::right, {610, 440, 20, 30});
  add(Kind::fill, Op::Side::middle, {40, 100, 560, 10});  // a long line: no larger than fits
  add(Kind::fill, Op::Side::middle, {0, 0, 640, 480});    // the whole screen
  w.list.begin(kAcross, kDown);
  cl::draw_rtcw_hud(w.list, w.screen.art, ops, kAcross, kDown, {.grow = 2, .top = 100});
  std::vector<ge::ui::Box> boxes;
  boxes.reserve(w.list.size());
  for (const ge::ui::Cmd& drawn : w.list.cmds()) boxes.push_back(drawn.box);
  CHECK(boxes.size() == 4);
  if (boxes.size() != 4) return;
  const auto near = [](float a, float b) { return std::abs(a - b) < 0.01f; };
  CHECK(near(boxes[0].rect.w, 20 * kPlain * 2) && near(boxes[0].rect.x, 10 * kPlain * 2));
  CHECK(near(boxes[0].rect.y + boxes[0].rect.h, kDown - 10 * kPlain * 2));
  CHECK(near(boxes[1].rect.x + boxes[1].rect.w, kAcross - 10 * kPlain * 2));
  CHECK(boxes[2].rect.x >= 0 && boxes[2].rect.x + boxes[2].rect.w <= kAcross + 0.01f);
  CHECK(boxes[2].rect.y > 100);
  CHECK(near(boxes[3].rect.w, kAcross) && near(boxes[3].rect.h, kDown));
}

TEST(another_games_crosshair_is_drawn_until_it_is_taken_back) {
  const auto look = [](auto& t, std::string_view own) {
    t.begin();
    t.tick();
    Window w;
    Watch play(std::move(t.file));
    play.next();
    const cl::DemoState& s = play.demo.state;
    const auto drawn = [&](std::string_view name) {
      CHECK(w.draw(s));
      return std::ranges::count(w.screen.ops, name, &Op::name);
    };
    cl::ClassicPictures pics;
    pics.crosshair.game = "q1";
    pics.crosshair.density = 2;
    pics.crosshair.marks.resize(3);
    for (ge::ui::Image& m : pics.crosshair.marks) {
      m.width = m.height = 16;
      m.rgba.assign(size_t{16} * 16 * 4, 255);
    }
    pics.crosshair.marks[0].width = 32;
    pics.crosshair.marks[0].rgba.assign(size_t{32} * 16 * 4, 255);
    w.screen.pictures(pics);
    w.crosshair.alpha = 0.25;
    // This game's default number is the other's default mark, its first; this game's own half-seen
    // mark is a whole one there.
    CHECK(drawn("lent-crosshair/4") == 1);
    const auto first = std::ranges::find(w.screen.ops, "lent-crosshair/4", &Op::name);
    CHECK(first->at.w == 16 && first->tint.a == 0.5F);
    w.screen.on.crosshair = 2;
    CHECK(drawn("lent-crosshair/2") == 1 && drawn(own) == 0);
    const auto op = std::ranges::find(w.screen.ops, "lent-crosshair/2", &Op::name);
    CHECK(op->at.w == 8 && op->at.x == 316);
    w.screen.on.crosshair = 0;
    CHECK(drawn("lent-crosshair/0") == 0 && drawn(own) == 0);
    w.screen.on.crosshair = 2;
    w.screen.pictures({});
    CHECK(drawn("lent-crosshair/2") == 0 && drawn(own) == 1);
    w.screen.set_aside();
  };
  Tape<cn::RtcwSpRecords> campaign(49);
  campaign.now.player.weapon = 3;
  look(campaign, "gfx/2d/crosshairc");
  Tape<cn::RtcwMpRecords> match(60);
  match.now.player.weapon = 3;
  look(match, "gfx/2d/crosshairc");
}

// Rules that tell the weapons by number (Quake II's), and a screen that asks for the bar alone
// (Quake III Arena's), which keeps a graph of its own in the lower right.
TEST(a_crosshair_picture_of_the_players_stands_in_the_marks_place) {
  const auto look = [](auto& t) {
    t.begin();
    t.tick();
    Window w;
    Watch play(std::move(t.file));
    play.next();
    const cl::DemoState& s = play.demo.state;
    w.crosshair.read_image = [](std::string_view name, ge::ui::Image* out) {
      if (name != "ring") return false;
      out->width = 64, out->height = 32;
      out->rgba.assign(size_t{64} * 32 * 4, 255);
      return true;
    };
    const auto mine = [&w] {
      return std::ranges::find_if(
          w.screen.ops, [](const Op& op) { return op.name.starts_with("players-crosshair/"); });
    };
    w.crosshair.image = "ring";
    w.crosshair.size = 2;
    CHECK(w.draw(s) && crosshairs(w.screen) == 1 && mine() != w.screen.ops.end());
    if (mine() != w.screen.ops.end()) {
      const Op& op = *mine();
      CHECK(op.at.w == 48 && op.at.h == 24);
    }
    w.crosshair.image = "";
    CHECK(w.draw(s) && crosshairs(w.screen) > 0 && mine() == w.screen.ops.end());
  };
  Tape<cn::RtcwSpRecords> campaign(49);
  campaign.now.player.weapon = 3;
  look(campaign);
  Tape<cn::RtcwMpRecords> match(60);
  match.now.player.weapon = 3;
  look(match);
}

TEST(this_games_bar_is_drawn_over_another_games_player) {
  Window w;
  cl::RemixFiles remix;
  remix.files = packs();
  shooters_edge::profiles::RemixArms arms;
  arms.items = "rtcw";
  remix.arms = &arms;
  w.screen.remix_reset(remix);
  shooters_edge::hud::Status st;
  st.health = 63;
  w.list.begin(1280, 720);
  const auto listen = [&] {
    return w.screen.draw_listen(w.list, nullptr, w.files, remix, st, false, &w.crosshair, {}, 1,
                                1280, 720);
  };
  CHECK(!listen());  // rules that tell nothing of it
  st.lent.set = true;
  st.lent.carried = 1U << 1;
  st.lent.in_hand = 1;
  st.lent.held[1] = ge::classic::lent_named(shooters_edge::server::rtcw_lent().arms, "mp40")->held;
  CHECK(listen() && says(w.screen, "63") && crosshairs(w.screen) == 1);

  st.t = 2;
  st.health = 41;
  CHECK(w.screen.draw_over(w.list, {.items = "rtcw", .status = &st}, 1280, 720));
  CHECK(says(w.screen, "41") && crosshairs(w.screen) == 0);
  CHECK(!w.screen.draw_over(w.list, {.items = "q2", .status = &st}, 1280, 720));
  w.screen.remix_reset({});
  CHECK(!w.screen.draw_over(w.list, {.items = "rtcw", .status = &st}, 1280, 720));
}

TEST(a_scripted_scene_is_seen_through_its_lens_between_two_bands) {
  Tape<cn::RtcwSpRecords> t(49);
  t.begin();
  t.tick();
  Window w;
  Watch play(std::move(t.file));
  play.next();
  cl::DemoState s = play.demo.state;
  double lens = 0;
  CHECK(!w.lens_of(s, &lens));  // the player's own
  auto seen = std::make_shared<cl::RtcwDemoView>(*cl::rtcw_demo_view(s));
  seen->camera = true;
  seen->fov = 90;
  s.module_view = seen;
  CHECK(w.lens_of(s, &lens));
  CHECK(std::fabs(lens * 180 / std::numbers::pi - 73.74) < 0.01);
  CHECK(w.draw(s));
  CHECK(w.screen.ops.size() == 2 && w.screen.ops[1].at.y == 444 && w.screen.ops[1].tint.a == 1);
}

TEST(a_smaller_view_has_a_border_until_the_level_is_over) {
  Tape<cn::RtcwSpRecords> t(49);
  t.begin();
  t.tick();
  Watch play(std::move(t.file));
  play.next();
  cl::DemoState s = play.demo.state;
  Window w;
  CHECK(w.draw(s));
  const size_t whole = w.list.size();
  w.screen.view_share = 60;
  CHECK(w.screen.view_size() == 60);
  CHECK(w.draw(s) && w.list.size() > whole);
  s.intermission = true;
  CHECK(w.draw(s));
  CHECK(w.screen.view_size() == 100);
}

TEST(another_games_frame_is_left_to_the_shared_screen) {
  Window w;
  CHECK(!w.draw(cl::DemoState{}));
  double lens = 0;
  CHECK(!w.lens_of(cl::DemoState{}, &lens));
}

TEST(the_servers_music_is_asked_for_and_its_end_followed) {
  Tape<cn::RtcwSpRecords> t(49);
  t.game.strings[2] = "sound/music/in sound/music/on";
  t.begin();
  t.tick();
  t.tick({"snd_fade 0.5 0"});
  t.tick();
  Watch play(std::move(t.file));
  Window w;
  cl::MusicAsk ask;
  CHECK(!w.screen.direct_music({}, ask));
  play.next();
  CHECK(w.screen.direct_music({.shown = &play.demo.state}, ask));
  CHECK_MSG(ask.file == "sound/music/in.wav" && !ask.loop && ask.music == 1, ask.file);
  play.next();
  CHECK(w.screen.direct_music({.shown = &play.demo.state, .ended = true}, ask));
  CHECK_MSG(ask.file == "sound/music/on.wav" && ask.loop, ask.file);
  CHECK(ask.music == 0.5f && ask.sounds == 0.5f);
}
