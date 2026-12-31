// Shooter's Edge's picture quality: every row a cvar the window registers and a value it keeps,
// a fresh config reads the shipped level, every drawn classic-enhance switch is in the table,
// each level differs from its neighbours, `r_quality N` writes the settings and nothing else, and
// the menu's QUALITY row shows the level the settings make or CUSTOM.
//
// ge:summary Tests the picture quality 0 to 10: the table against the console, the menu's row
// ge:keywords test quality r_quality quality-preset custom menu-quality preset_level
// ge:keywords r_budget quality-auto classic-mode v_breath v_body
// ge:skill console testing
#include <cstdlib>
#include <string>
#include <string_view>

#include "camera/cvars.hpp"
#include "check.hpp"
#include "console/console.hpp"
#include "console/preset.hpp"
#include "hud/crosshair.hpp"
#include "shooters_edge/app/look.hpp"
#include "shooters_edge/classic/classic_mode.hpp"
#include "shooters_edge/classic/enhance_switches.hpp"
#include "shooters_edge/client/view/present.hpp"
#include "shooters_edge/menu/main_menu.hpp"
#include "shooters_edge/menu/quality.hpp"
#include "shooters_edge/view/hand.hpp"

// r_quality sets classic enhance's switches, so it exists only when classic enhance is built in.
#if SE_CLASSIC_ENHANCE
namespace gc = ge::console;
namespace sm = shooters_edge::menu;

namespace {

struct Window {
  shooters_edge::look::Picture picture;
  ge::hud::CrosshairSettings crosshair;
  gc::Console con;
  shooters_edge::view::ViewSettings held;  // the weapon switch's time is a row too
  ge::camera::CameraCvars camera;          // the first-person view's (v_body, v_breath)
  sm::QualityAuto automatic;
  Window() {
    shooters_edge::look::add_picture_cvars(con, picture);
    shooters_edge::view::add_view_cvars(con.cvars(), held);
    shooters_edge::client::add_view_camera_cvars(con.cvars(), camera);
    ge::hud::add_crosshair_cvars(con.cvars(), crosshair);
    sm::add_quality(con, &automatic);
  }
  // A second of frames at `span` ms of GPU time each, 1920x1080; the last level stepped to.
  int frames(double span, int n = 120) {
    int stepped = -1;
    for (int i = 0; i < n; i++) {
      const int to = sm::quality_auto_frame(con, automatic, span, 1920, 1080);
      if (to >= 0) stepped = to;
    }
    return stepped;
  }
};

}  // namespace

TEST(every_row_is_a_cvar_the_window_keeps) {
  Window w;
  for (const std::string& f : gc::check_preset(w.con.cvars(), sm::quality_table()))
    CHECK_MSG(false, f);
}

TEST(a_fresh_config_reads_the_shipped_level) {
  Window w;
  CHECK_MSG(gc::preset_level(w.con.cvars(), sm::quality_table()) == sm::kQualityShipped,
            std::to_string(gc::preset_level(w.con.cvars(), sm::quality_table())));
}

TEST(every_drawn_switch_is_in_the_table) {
  const gc::PresetTable& t = sm::quality_table();
  for (const ge::classic::SwitchSpec& s : ge::classic::switches()) {
    const std::string name(s.id);
    bool in = false;
    for (const gc::PresetRow& r : t.rows) in = in || r.cvar == name;
    const bool wanted = s.group != "SOUND";
    CHECK_MSG(in == wanted, name + (wanted ? " is missing from the table" : " must stay out"));
  }
}

// A level costs at least the one under it: over level 1, no row is switched off or turned down
// as the level climbs (a number never falls, low < medium < high). Level 0 is the classic look,
// apart; how the smaller picture is enlarged, and the full one smoothed (r_scale_smooth, a mode,
// and r_scale_sharpen), climbs on each side of full size.
TEST(no_row_falls_as_the_level_climbs) {
  const gc::PresetTable& t = sm::quality_table();
  const auto rank = [](std::string_view v) {
    if (v == "low") return 0.0;
    if (v == "medium") return 1.0;
    if (v == "high") return 2.0;
    return std::strtod(std::string(v).c_str(), nullptr);
  };
  for (const gc::PresetRow& r : t.rows) {
    const std::string name(r.cvar);
    if (name == "vid_classic" || name == "r_scale_smooth" || name == "r_scale_sharpen") continue;
    for (int level = 2; level < t.levels; ++level)
      CHECK_MSG(rank(gc::preset_value(r, level)) >= rank(gc::preset_value(r, level - 1)),
                std::string(r.cvar) + " falls from level " + std::to_string(level - 1) + " to " +
                    std::to_string(level));
  }
}

TEST(each_level_differs_from_its_neighbours_and_zero_is_classic) {
  const gc::PresetTable& t = sm::quality_table();
  for (int level = 1; level < t.levels; ++level) {
    int differ = 0;
    for (const gc::PresetRow& r : t.rows)
      differ += gc::preset_value(r, level) != gc::preset_value(r, level - 1);
    CHECK_MSG(differ > 0, "level " + std::to_string(level) + " is level " +
                              std::to_string(level - 1) + " again");
  }
  CHECK(std::string(t.rows[0].cvar) == "vid_classic" && gc::preset_value(t.rows[0], 0) == "1");
  for (const gc::PresetRow& r : t.rows) CHECK(std::string(r.cvar) != "r_look");  // vid_classic's
}

// Every level above 0 asks for the lamps' own light where it suits the game (r_living -1); one a
// player turned off is their own mix until the next level is picked.
TEST(every_level_over_zero_lights_the_rooms_by_their_lamps) {
  Window w;
  w.con.execute("r_quality 1");
  CHECK(w.picture.living == -1);
  CHECK(w.picture.lamps == 2);  // hung only where a lamp belongs
  w.con.execute("r_living 0");
  CHECK(w.picture.living == 0 && gc::preset_level(w.con.cvars(), sm::quality_table()) == -1);
  w.con.execute("r_quality 9");
  CHECK(w.picture.living == -1);
  w.con.execute("r_quality 0");
  CHECK(w.picture.living == 0);
}

// The figures' shadows under the lamps' own light climb too, from one lamp's up to four. Under 4 no
// figure has one (Stop::off): the one there is left to what a fire burns on, which is the level's.
TEST(a_figures_shadows_climb_with_the_level) {
  Window w;
  const int want[] = {0, 1, 1, 1, 1, 1, 2, 2, 3, 3, 4};
  for (int level = 1; level < sm::kQualityLevels; ++level) {
    w.con.execute("r_quality " + std::to_string(level));
    const ge::bsp::app::Options o =
        shooters_edge::look::world_options(shooters_edge::look::look_of(w.picture), {}, w.picture,
                                           shooters_edge::look::custom_stops(w.picture));
    CHECK_MSG(o.living_shades == want[level],
              "level " + std::to_string(level) + ": " + std::to_string(o.living_shades));
  }
}

TEST(a_level_writes_the_settings_and_they_stay_the_players) {
  Window w;
  w.con.execute("r_quality 5");
  CHECK(w.picture.render_scale == 1 && w.picture.ce.shadows && w.picture.ce.water);
  CHECK(gc::preset_level(w.con.cvars(), sm::quality_table()) == 5);
  w.con.execute("r_quality 0");
  CHECK(w.picture.classic && !w.picture.ce.textures);
  // vid_classic 1 (level 0's) holds the later settings off: a change is refused and says why and
  // how to turn classic mode off; a modern setting outside the table, marked where it is
  // registered (`classic_mode`), the same.
  w.con.execute("r_textures_upscale 1");
  CHECK(!w.picture.ce.textures);
  CHECK_MSG(w.con.output().back() ==
                "Classic mode (vid_classic 1) has disabled r_textures_upscale. Type vid_classic 0 "
                "to turn classic mode off.",
            w.con.output().back());
  w.con.execute("r_raytrace 2");
  CHECK(w.picture.raytrace == 0);
  CHECK_MSG(w.con.output().back() == ge::classic::classic_mode_refusal("r_raytrace"),
            w.con.output().back());
  w.con.execute("r_living 1");
  CHECK(w.picture.living == 0);
  w.con.execute("r_bloom_strength 0.5");  // a strength: held at its default
  CHECK(w.con.cvars().find("r_bloom_strength")->is_default());
  // The crosshair's colour and see-through stay the game's own too, then come back as set.
  w.con.execute("crosshair_alpha 0.5");
  w.con.execute("crosshair_color 79");
  CHECK(w.crosshair.alpha == 1 && w.crosshair.colour.empty());
  w.con.execute("vid_classic 0");
  CHECK(w.crosshair.alpha == 0.5 && w.crosshair.colour == "79");
  CHECK(w.picture.raytrace == 2 && !w.picture.classic);  // the player's own, back
  CHECK(w.picture.living == 1);
  w.con.execute("r_textures_upscale 1");  // the player's own change holds: no override
  CHECK(w.picture.ce.textures);
  const size_t before = w.con.output().size();
  w.con.execute("r_quality");  // the level, then its help and each level's words
  CHECK(w.con.output().size() > before + 1);
  CHECK_MSG(w.con.output()[before] ==
                "r_quality is custom: nearest is 0, but for vid_classic, r_living and "
                "r_textures_upscale.",
            w.con.output()[before]);
  CHECK(w.con.output().back().starts_with("Related: "));  // after the levels
  CHECK(w.con.output()[w.con.output().size() - 4].find("a fourth shadow for each figure") !=
        std::string::npos);
  CHECK(w.con.output()[w.con.output().size() - 3].find("auto: the level") != std::string::npos);
}

// The classic view has no breath, no jolt and no body of your own: classic mode holds v_breath,
// v_jolt and v_body at 0 and refuses a change; classic mode off, the default is back, or the change
// the player asked for while it was held.
TEST(classic_mode_holds_the_breath_the_jolt_and_the_body_off) {
  Window w;
  CHECK(w.camera.breath == 0 && !w.camera.body);  // the default holds the head still
  CHECK(w.camera.jolt == 1);                      // and feels a blast
  w.con.execute("v_breath 1");
  CHECK(w.camera.breath == 1);
  w.con.execute("vid_classic 1");
  CHECK(w.camera.breath == 0 && w.camera.jolt == 0 && !w.camera.body);
  w.con.execute("vid_classic 0");
  CHECK(w.camera.jolt == 1);
  CHECK_MSG(w.camera.breath == 1, std::to_string(w.camera.breath));  // the player's own, back
  w.con.execute("vid_classic 1");
  w.con.execute("v_breath 0.5");
  CHECK(w.camera.breath == 0);
  CHECK_MSG(w.con.output().back() == ge::classic::classic_mode_refusal("v_breath"),
            w.con.output().back());
  w.con.execute("v_body 1");
  CHECK(!w.camera.body);
  w.con.execute("vid_classic 0");
  CHECK(w.camera.breath == 0.5 && w.camera.body);  // the player's own, back
}

TEST(auto_steps_down_while_the_gpu_is_over_budget_and_never_back_over) {
  Window w;
  w.con.execute("r_quality auto");
  CHECK(w.automatic.on);
  CHECK(w.frames(11.3, 90) == sm::kQualityShipped - 1);  // 30 settling, then 60 read: 9 to 8
  CHECK(gc::preset_level(w.con.cvars(), sm::quality_table()) == sm::kQualityShipped - 1);
  CHECK(w.frames(6.0, 900) == -1);  // under budget but above three quarters of it: it stays
  CHECK(w.frames(2.0, 900) == -1);  // far under, but 9 was over budget here: never back to it
  CHECK(gc::preset_level(w.con.cvars(), sm::quality_table()) == sm::kQualityShipped - 1);
}

TEST(auto_steps_up_to_the_shipped_level_and_stops_on_a_hand_change) {
  Window w;
  w.con.execute("r_quality 4");
  w.con.execute("r_quality auto");
  CHECK(w.frames(2.0, 900) == sm::kQualityShipped);  // one level a read, up to 9, never 10
  CHECK(gc::preset_level(w.con.cvars(), sm::quality_table()) == sm::kQualityShipped);
  w.con.execute("r_ao 0");  // the player's own mix: auto lets go
  CHECK(w.frames(20.0) == -1 && !w.automatic.on);
  w.con.execute("r_quality auto");
  w.con.execute("r_quality 3");  // a level typed ends auto too
  CHECK(!w.automatic.on && w.frames(20.0) == -1);
}

TEST(the_menu_row_shows_the_level_or_custom) {
  Window w;
  ge::ui::Menu m = sm::build_menu();
  sm::Host host{.console = &w.con};
  sm::refresh(m, host);
  const ge::ui::Item* row = m.page("video")->find("r_quality");
  CHECK(row != nullptr);
  if (row == nullptr) return;
  CHECK(!row->disabled);
  CHECK(row->choice == sm::kQualityShipped && row->choices.size() == sm::kQualityLevels);
  w.con.execute("r_ao 0");
  sm::refresh(m, host);
  CHECK(row->choices.back() == "CUSTOM" && row->choice == sm::kQualityLevels);
  w.con.execute("r_quality 6");
  sm::refresh(m, host);
  CHECK(row->choice == 6 && row->choices.size() == sm::kQualityLevels);
}
#endif  // SE_CLASSIC_ENHANCE

TEST(type_shows_every_setting_the_quality_levels_write) {
  Window w;
  w.con.execute("r_quality 5");
  const size_t before = w.con.output().size();
  w.con.execute("type r_quality");
  const std::vector<std::string>& out = w.con.output();
  CHECK_MSG(out[before].starts_with("r_quality is a preset: one command that sets "), out[before]);
  CHECK(out[before + 1] == "The settings make level 5 now.");
  // A row for each of the table's settings, between the grid's head and the closing hint.
  CHECK(out.size() == before + 4 + sm::quality_table().rows.size());
  for (const gc::PresetRow& r : sm::quality_table().rows) {
    bool found = false;
    for (size_t i = before + 3; i < out.size(); ++i)
      found = found || out[i].starts_with("  " + std::string(r.cvar) + " ");
    CHECK_MSG(found, std::string(r.cvar));
  }
}
