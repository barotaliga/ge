// `type <name>`: a preset's grid and a level's changes, a macro setting's levels, an alias opened
// with what it calls, a setting with what sets it, another name, a command and an unknown word.
//
// ge:summary Tests type: preset grid, would-change lists, metas, aliases opened, set-by lines
// ge:keywords test type type_answer preset meta alias would-change set-by
// ge:skill console testing
#include "check.hpp"
#include "console/console.hpp"
#include "console/preset.hpp"
#include "console/type.hpp"

using namespace ge::console;

namespace {

constexpr PresetRow kRows[] = {
    {"r_shade", "0 1 1"},
    {"r_scale", "0.5 0.5 1"},
    {"r_water", "low  high high"},
};
constexpr PresetTable kTable{"r_quality", 3, kRows};

struct Fixture {
  Console con;
  Fixture() {
    con.cvars().add({.name = "r_shade", .fallback = "1", .kind = CvarKind::boolean});
    con.cvars().add({.name = "r_scale", .fallback = "1", .min = 0.25, .max = 1});
    con.cvars().add({.name = "r_water", .fallback = "high", .kind = CvarKind::text});
    add_preset_command(con, kTable, "r_quality <level>: The picture's quality.");
  }
  // The lines `line` printed.
  std::vector<std::string> run(std::string_view line) {
    con.clear_output();
    con.execute(line);
    return con.output();
  }
};

bool has(const std::vector<std::string>& lines, std::string_view part) {
  for (const std::string& l : lines)
    if (l.find(part) != std::string::npos) return true;
  return false;
}

}  // namespace

TEST(a_preset_shows_its_grid_and_the_level_now) {
  Fixture f;
  const auto out = f.run("type r_quality");
  CHECK_MSG(out[0] ==
                "r_quality is a preset: one command that sets 3 settings, a column for each "
                "level from 0 to 2.",
            out[0]);
  CHECK(out[1] == "The settings make level 2 now.");
  CHECK_MSG(out[2] == "  setting  0    1     2     now", out[2]);
  CHECK_MSG(out[4] == "  r_scale  0.5  0.5   1     1", out[4]);
  CHECK_MSG(out[5] == "  r_water  low  high  high  high", out[5]);
  CHECK(out.back() == "type r_quality <level> says what a level would change.");
}

TEST(a_level_says_what_it_would_change_and_sets_nothing) {
  Fixture f;
  const auto out = f.run("type r_quality 0");
  CHECK_MSG(out[0] == "r_quality 0 would change 3 of its 3 settings, from now to then:", out[0]);
  CHECK(out[1] == "  r_shade: 1 -> 0");
  CHECK(out[3] == "  r_water: high -> low");
  CHECK(f.con.cvars().find("r_water")->value == "high");  // nothing set
  f.run("r_quality 1");
  const auto one = f.run("type r_quality 0");
  CHECK_MSG(one[0] == "r_quality 0 would change 2 of its 3 settings, from now to then:", one[0]);
  CHECK(one.back() == "The other 1 are already at level 0.");
  CHECK(f.run("type r_quality 1")[0] ==
        "r_quality 1 would change nothing: all 3 settings are already there.");
  CHECK(f.run("type r_quality 7")[0] == "r_quality has levels 0 to 2.");
}

TEST(a_custom_mix_names_the_nearest_level) {
  Fixture f;
  f.run("r_quality 0; r_water high");
  CHECK_MSG(f.run("type r_quality")[1] ==
                "The settings make no level now: nearest is 0, but for "
                "r_water.",
            f.run("type r_quality")[1]);
}

TEST(a_setting_names_the_presets_and_metas_that_set_it) {
  Fixture f;
  std::string error;
  CHECK(f.con.cvars().add_meta("sv_fast", {{"0", {}}, {"1", {{"r_shade", "0"}}}}, error));
  const auto out = f.run("type r_shade");
  CHECK_MSG(out[0] == "r_shade is a setting: \"1\" (default \"1\").", out[0]);
  CHECK_MSG(out[1] == "It takes 0 or 1.", out[1]);
  CHECK_MSG(out[2] == "Set by r_quality (a preset) and sv_fast (a macro setting).", out[2]);
}

TEST(a_meta_shows_its_levels_with_includes_opened_and_what_one_would_change) {
  Fixture f;
  std::string error;
  CHECK(f.con.cvars().add_meta(
      "sv_fast",
      {{"0", {}}, {"1", {{"r_shade", "0"}}}, {"2", {{"sv_fast", "1"}, {"r_water", "low"}}}},
      error));
  const auto out = f.run("type sv_fast");
  CHECK(out[0].starts_with("sv_fast is a macro setting: "));
  CHECK_MSG(out[3] == "  2: r_shade 0, r_water low", out[3]);
  const auto two = f.run("type sv_fast 2");
  CHECK_MSG(two[0] == "sv_fast 2 would change 2 settings, from now to then:", two[0]);
  CHECK(has(two, "r_water: high -> low"));
  CHECK(f.run("type sv_fast 5")[0] == "sv_fast has the levels 0, 1 and 2.");
}

TEST(an_alias_is_opened_with_the_aliases_and_presets_it_calls) {
  Fixture f;
  f.run("alias low \"r_quality 0; echo low\"");
  f.run("alias go \"low; wait; +attack\"");
  f.run("alias loop \"loop\"");
  const auto out = f.run("type go");
  CHECK_MSG(out[0] == "go is an alias: low; wait; +attack", out[0]);
  CHECK_MSG(out[1] == "  low is an alias: r_quality 0; echo low", out[1]);
  CHECK_MSG(out[2] == "    r_quality is a preset of 3 settings: type r_quality shows them.",
            out[2]);
  CHECK(out.size() == 3);
  CHECK(has(f.run("type loop"), "already opened (a loop)"));
}

TEST(commands_other_names_and_unknown_words) {
  Fixture f;
  CHECK(f.run("type echo")[0].starts_with("echo is a command: "));
  f.con.cvars().add_synonym("gl_shade", "r_shade");
  const auto syn = f.run("type gl_shade");
  CHECK_MSG(syn[0] == "gl_shade is another name for r_shade.", syn[0]);
  CHECK(syn[1].starts_with("r_shade is a setting"));
  CHECK(f.run("type")[0] == "Usage: type <name> [<level>]");
  CHECK(f.run("type nosuchname")[0].starts_with("Nothing is called nosuchname."));
}

TEST(a_setting_shows_its_values_with_the_one_it_holds_marked) {
  Fixture f;
  f.con.cvars().add({.name = "r_glow",
                     .fallback = "1",
                     .kind = CvarKind::integer,
                     .min = 0,
                     .max = 2,
                     .values = "0: no glow; 1: the classic glow; 2: glow and bloom"});
  const auto out = f.run("type r_glow");
  CHECK_MSG(out[1] == "It takes a whole number 0 to 2.", out[1]);
  CHECK_MSG(out[2] == "  0: no glow", out[2]);
  CHECK_MSG(out[3] == "> 1: the classic glow", out[3]);
  CHECK_MSG(out[4] == "  2: glow and bloom", out[4]);
}
