// engine/hud/layout: the HUD as data. Elements stack at their anchors in table order; a hidden
// one closes its gap; an offset, an anchor or a scale set by `hud_element` moves that element
// alone and a value it does not take is refused; the corners' rule and the `under` rule keep the
// centre clear; a fade reaches every command an element drew; the player's places are saved as
// `hud_element` lines and come back in a fresh start, a line for another HUD's element is kept,
// `hud_save` and `hud_load` carry a layout file, and `hud_reset` puts a place back; the older
// per-element cvars still work while a game binds them; a mirrored layout swaps left and right but
// for a fixed-side element, and a flush one sits on the screen's edge.
//
// ge:summary Tests the HUD layout: stacking, hiding, hud_element, clearance, fade, saves, hud_reset
// ge:keywords test hud layout element hud_element hud_reset hud_save hud_load archive anchor
// ge:keywords offset scale alpha save-part kept-lines layout-file cvars seta
// ge:keywords under-corners stack hide
// ge:skill ui testing
#include <cmath>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "check.hpp"
#include "console/console.hpp"
#include "console/words.hpp"
#include "hud/layout.hpp"

using namespace ge::hud;
namespace ui = ge::ui;
namespace con = ge::console;

namespace {

bool near(float a, float b, float eps = 1e-3f) { return std::fabs(a - b) <= eps; }

// Three readouts top left, one top right, a big number top centre under the corners, a banner
// kept under it.
struct Three {
  Layout l;
  int a, b, c, right, mid, banner;
  Three() {
    a = l.add({.id = "a", .kind = Kind::readout});
    b = l.add({.id = "b", .kind = Kind::readout});
    c = l.add({.id = "c", .kind = Kind::readout});
    right = l.add({.id = "right", .kind = Kind::readout, .anchor = Anchor::top_right});
    mid = l.add({.id = "mid", .kind = Kind::big, .anchor = Anchor::top, .under_corners = true});
    banner =
        l.add({.id = "banner", .kind = Kind::banner, .anchor = Anchor::center, .under = "mid"});
    for (const int i : {a, b, c, right}) {
      Content& k = l.content(i);
      k.on = true;
      k.value = "A LONG VALUE " + std::to_string(i);
      k.caption = "CAPTION";
    }
  }
};

ui::Rect box_of(const std::vector<Placed>& placed, const std::string& id) {
  for (const Placed& p : placed)
    if (p.name == id) return p.rect;
  return {-1, -1, 0, 0};
}

std::vector<Placed> draw(Three& t, int w = 1280, int h = 720) {
  const Style st;
  ui::DrawList dl;
  dl.begin(w, h);
  return t.l.draw(dl, t.l.frame(w, h, st), st);
}

}  // namespace

TEST(anchor_words_round_trip_and_an_unknown_word_is_none) {
  for (int i = 0; i < 9; ++i) {
    const Anchor a = static_cast<Anchor>(i);
    CHECK(anchor_from(anchor_name(a)) == a);
  }
  CHECK(!anchor_from("middle").has_value());
}

TEST(elements_at_one_anchor_stack_and_a_hidden_one_closes_its_gap) {
  Three t;
  const auto shown = draw(t);
  const ui::Rect a = box_of(shown, "a"), b = box_of(shown, "b"), c = box_of(shown, "c");
  CHECK(b.y > a.bottom() && c.y > b.bottom());
  t.l.content(t.b).on = false;
  const auto hidden = draw(t);
  CHECK(box_of(hidden, "b").w == 0);
  CHECK(near(box_of(hidden, "c").y, b.y));
}

TEST(a_mirrored_layout_swaps_left_and_right_but_keeps_a_fixed_side_and_a_flush_row) {
  Layout l;
  const int left = l.add({.id = "left", .kind = Kind::readout, .anchor = Anchor::bottom_left});
  ElementSpec bar{.id = "bar", .kind = Kind::readout, .anchor = Anchor::bottom_left};
  bar.fixed_side = true;
  bar.flush = true;
  const int fixed = l.add(bar);
  for (const int i : {left, fixed}) {
    l.content(i).on = true;
    l.content(i).value = "100";
  }
  const Style st;
  auto drawn = [&] {
    ui::DrawList dl;
    dl.begin(1280, 720);
    return l.draw(dl, l.frame(1280, 720, st), st);
  };
  const auto plain = drawn();
  const ui::Rect pl = box_of(plain, "left"), pb = box_of(plain, "bar");
  CHECK(near(pb.bottom(), 720));  // flush: no margin under it
  l.mirror = true;
  const auto mirrored = drawn();
  const ui::Rect ml = box_of(mirrored, "left"), mb = box_of(mirrored, "bar");
  CHECK(near(ml.x + ml.w / 2, 1280 - (pl.x + pl.w / 2)) && near(ml.y, pl.y));
  CHECK(near(mb.x, pb.x) && near(mb.y, pb.y));
}

TEST(hud_element_moves_only_the_element_it_names) {
  Three t;
  con::Console console;
  add_hud_console(console, t.l);
  const auto before = draw(t);
  console.execute("hud_element b x 0.1; hud_element right anchor bottom_right");
  const auto after = draw(t);
  const Frame f = t.l.frame(1280, 720, Style{});
  CHECK(near(box_of(after, "b").x, box_of(before, "b").x + 0.1f * f.safe.w));
  CHECK(near(box_of(after, "b").y, box_of(before, "b").y));
  CHECK(near(box_of(after, "right").bottom(), f.safe.bottom()));
  for (const char* id : {"a", "c"}) {
    CHECK(near(box_of(after, id).x, box_of(before, id).x));
    CHECK(near(box_of(after, id).y, box_of(before, id).y));
  }
  console.execute("hud_element c show 0");
  CHECK(box_of(draw(t), "c").w == 0);
}

TEST(hud_elements_values_read_as_the_values_grammar) {
  Three t;
  con::Console console;
  add_hud_console(console, t.l);
  std::vector<con::ValueEntry> values;
  CHECK(con::parse_values(console.commands().at("hud_element").values, values));
  CHECK(values.size() == 8);
}

TEST(a_value_hud_element_does_not_take_is_refused_and_the_place_kept) {
  Three t;
  con::Console console;
  add_hud_console(console, t.l);
  const auto before = draw(t);
  for (const char* line :
       {"hud_element a anchor somewhere", "hud_element a x 2", "hud_element a scale big",
        "hud_element a show 5", "hud_element a parent right", "hud_element a size 2",
        "hud_element nothing"}) {
    console.clear_problems();
    console.execute(line);
    CHECK(!console.problems().empty());
  }
  const auto after = draw(t);
  CHECK(near(box_of(after, "a").x, box_of(before, "a").x));
  CHECK(t.l[static_cast<size_t>(t.a)].player == 0);
}

TEST(an_unknown_anchor_cvar_word_keeps_the_games_anchor) {
  Three t;
  con::Console console;
  add_hud_cvars(console, t.l);
  const auto before = draw(t);
  console.execute("hud_a_anchor somewhere");
  const auto after = draw(t);
  CHECK(near(box_of(after, "a").x, box_of(before, "a").x));
}

TEST(a_scale_sizes_the_element_and_the_whole_hud_scales_every_one) {
  Three t;
  con::Console console;
  add_hud_console(console, t.l);
  const ui::Rect a0 = box_of(draw(t), "a"), r0 = box_of(draw(t), "right");
  console.execute("hud_element a scale 2");
  const auto one = draw(t);
  CHECK(near(box_of(one, "a").w, a0.w * 2, 0.5f));
  CHECK(near(box_of(one, "right").w, r0.w));
  console.execute("hud_element a scale 1; hud_scale 1.5");
  const auto all = draw(t);
  CHECK(near(box_of(all, "a").w, a0.w * 1.5f, 0.5f));
  CHECK(near(box_of(all, "right").w, r0.w * 1.5f, 0.5f));
}

TEST(the_centre_drops_under_the_corners_only_where_it_meets_them) {
  Three t;
  Content& m = t.l.content(t.mid);
  m.on = true;
  m.value = "1.23";
  m.unit = "S";
  // Wide: the corners' columns leave the top centre clear.
  const auto wide = draw(t, 1280, 720);
  const Frame fw = t.l.frame(1280, 720, Style{});
  CHECK(near(box_of(wide, "mid").y, fw.safe.y));
  // Narrow: the number would sit on the columns, so it goes under the taller one.
  const auto narrow = draw(t, 390, 844);
  CHECK(box_of(narrow, "mid").y > box_of(narrow, "c").bottom());
  CHECK(layout_problems(t.l.frame(390, 844, Style{}), narrow).empty());
}

TEST(an_element_stays_under_the_one_it_names) {
  Three t;
  Content& m = t.l.content(t.mid);
  m.on = true;
  m.value = "1.23";
  Content& b = t.l.content(t.banner);
  b.on = true;
  b.value = "STUCK";
  b.caption = "PRESS R";
  con::Console console;
  add_hud_console(console, t.l);
  console.execute("hud_element banner y -0.5");  // up into the top centre
  const auto placed = draw(t);
  CHECK(box_of(placed, "banner").y >= box_of(placed, "mid").bottom());
  t.l.content(t.mid).on = false;
  const auto alone = draw(t);
  CHECK(box_of(alone, "banner").y < box_of(placed, "banner").y);
}

TEST(an_alpha_fades_every_command_the_element_drew) {
  Three t;
  con::Console console;
  add_hud_console(console, t.l);
  console.execute("hud_element a alpha 0.5");
  for (const int i : {t.b, t.c, t.right}) t.l.content(i).on = false;
  const Style st;
  ui::DrawList dl;
  dl.begin(1280, 720);
  t.l.draw(dl, t.l.frame(1280, 720, st), st);
  CHECK(dl.size() > 0);
  for (const ui::Cmd& c : dl.cmds())
    if (c.kind == ui::CmdKind::text) CHECK(c.text.color.a <= 0.5f);
}

TEST(the_players_places_are_saved_as_lines_and_hud_reset_puts_them_back) {
  Three t;
  con::Console console;
  add_hud_console(console, t.l);
  CHECK(console.save_text().find("hud_element") == std::string::npos);
  t.l.set_place(t.c, Prop::x, "0.3");  // the game's own move: never saved
  console.execute("hud_element a x 0.25; hud_element b y 0.1");
  const std::string saved = console.save_text();
  CHECK(saved.find("hud_element a x \"0.25\"") != std::string::npos);
  CHECK(saved.find("hud_element b y \"0.1\"") != std::string::npos);
  CHECK(saved.find("hud_element c") == std::string::npos);
  CHECK(saved.find("hud_a_x") == std::string::npos);
  console.execute("hud_reset a x");
  CHECK(t.l[static_cast<size_t>(t.a)].place.x == 0);
  CHECK(console.save_text().find("hud_element a") == std::string::npos);
  console.execute("hud_reset");
  CHECK(t.l[static_cast<size_t>(t.b)].place.y == 0);
  CHECK(console.save_text().find("hud_element") == std::string::npos);
  console.clear_problems();
  console.execute("hud_reset nothing");
  CHECK(!console.problems().empty());
  // The save part is a part a scope may leave out.
  console.execute("hud_element a x 0.25");
  CHECK(console.save_text({.parts = [](std::string_view) { return false; }}).find("hud_element") ==
        std::string::npos);
}

TEST(a_line_for_another_huds_element_is_kept_and_applied_when_one_has_it) {
  Three t;
  con::Console console;
  add_hud_console(console, t.l);
  console.clear_problems();
  console.execute("hud_element compass show 1");
  CHECK(console.problems().empty());
  CHECK(console.save_text().find("hud_element compass show \"1\"") != std::string::npos);
  Layout other;
  other.add({.id = "compass", .kind = Kind::readout, .show = false});
  add_hud_console(console, other);
  CHECK(other[0].place.show);
  CHECK(other[0].player != 0);
  CHECK(console.save_text().find("hud_element compass show \"1\"") != std::string::npos);
  // Both layouts answer the one command.
  console.execute("hud_element compass x 0.2; hud_element a y 0.1");
  CHECK(other[0].place.x == 0.2 && t.l[static_cast<size_t>(t.a)].place.y == 0.1);
}

TEST(hud_save_writes_the_layout_and_hud_load_brings_it_back_over_the_games) {
  Three t;
  con::Console console;
  std::map<std::string, std::string, std::less<>> files;
  console.set_files(
      [&files](std::string_view name, std::string& text) {
        const auto it = files.find(name);
        if (it == files.end()) return false;
        text = it->second;
        return true;
      },
      [&files](std::string_view name, std::string_view text) {
        files[std::string(name)] = std::string(text);
        return true;
      });
  add_hud_console(console, t.l);
  console.execute("hud_element a x 0.25; hud_element c show 0; hud_save mine");
  CHECK(files.count("huds/mine.cfg") == 1);
  console.execute("hud_reset; hud_element b scale 2");
  console.execute("hud_load mine");
  CHECK(t.l[static_cast<size_t>(t.a)].place.x == 0.25);
  CHECK(!t.l[static_cast<size_t>(t.c)].place.show);
  CHECK(t.l[static_cast<size_t>(t.b)].place.scale == 1);  // the file starts from the game's
  console.clear_problems();
  console.execute("hud_load ../away; hud_load missing");
  CHECK(console.problems().size() == 2);
}

TEST(the_older_cvars_still_set_and_save_a_place_while_a_game_binds_them) {
  Three t;
  con::Console console;
  add_hud_cvars(console, t.l);
  console.execute("seta hud_a_x 0.25; hud_element b y 0.1");
  const std::string saved = console.save_text();
  CHECK(saved.find("seta hud_a_x \"0.25\"") != std::string::npos);
  CHECK(saved.find("hud_b_y \"0.1\"") != std::string::npos);
  CHECK(saved.find("hud_element") == std::string::npos);
  console.execute("hud_reset");
  CHECK(t.l[static_cast<size_t>(t.b)].place.y == 0);
  CHECK(console.save_text().find("hud_b_y") == std::string::npos);
}

TEST(a_saved_layout_comes_back_the_same_in_a_fresh_start) {
  Three t;
  con::Console console;
  add_hud_console(console, t.l);
  console.execute(
      "hud_element b x 0.1; hud_element right anchor bottom; hud_element a scale 1.5; "
      "hud_element c show 0; seta hud_alpha 0.8");
  const auto before = draw(t);
  const std::string saved = console.save_text();
  Three fresh;
  con::Console again;
  add_hud_console(again, fresh.l);
  again.execute(saved);
  const auto after = draw(fresh);
  CHECK(before.size() == after.size());
  for (size_t i = 0; i < before.size() && i < after.size(); ++i) {
    CHECK(before[i].name == after[i].name);
    const ui::Rect a = before[i].rect, b = after[i].rect;
    CHECK(a.x == b.x && a.y == b.y && a.w == b.w && a.h == b.h);
  }
  CHECK(fresh.l.alpha == 0.8);
}
