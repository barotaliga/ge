// Every classic-enhance effect a switch (games/shooters_edge/classic/enhance_switches.hpp; the
// bakes, games/shooters_edge/classicenhance/switches.hpp): the catalog's ids are unique and each
// names a field of its own; every group has switches and every switch a group; the cvars are named
// by the ids, archived, at the catalog's defaults, and writing one writes the value; the
// choice of upscaler is one number, a row for each value, and reaches the pipeline's options.
//
// ge:summary Tests the classic-enhance switches' catalog, their cvars and their bake options
// ge:keywords test classicenhance switches catalog cvar toggle bake options defaults
// ge:skill classicenhance testing
#include <cstdint>
#include <iterator>
#include <set>
#include <string>

#include "check.hpp"
#include "console/cvar.hpp"
#include "shooters_edge/classicenhance/switches.hpp"
#include "shooters_edge/classicenhance/upscaler.hpp"

namespace ce = ge::classicenhance;

TEST(every_switch_has_its_own_id_field_and_group) {
  std::set<std::string_view> ids;
  std::set<const bool*> fields;
  const ge::classic::Switches probe;
  for (const ge::classic::SwitchSpec& s : ge::classic::switches()) {
    CHECK_MSG(ids.insert(s.id).second, std::string(s.id) + " is in the catalog twice");
    CHECK_MSG(fields.insert(&(probe.*s.field)).second,
              std::string(s.id) + " shares another's field");
    CHECK(!s.text.empty() && s.hint.find("Off:") != std::string_view::npos);
    bool grouped = false;
    for (size_t g = 0; g < ge::classic::kSwitchGroupCount; g++)
      grouped |= ge::classic::kSwitchGroups[g] == s.group;
    CHECK_MSG(grouped, std::string(s.id) + "'s group is not in kSwitchGroups");
    CHECK(ge::classic::find_switch(s.id) == &s);
  }
  // Every bool of Switches is in the catalog: what is left is the upscaler's number and padding.
  const size_t rest = sizeof(ge::classic::Switches) - ge::classic::kSwitchCount * sizeof(bool);
  CHECK(rest >= sizeof(int32_t) && rest < 2 * sizeof(int32_t));
  for (size_t g = 0; g < ge::classic::kSwitchGroupCount; g++) {
    int n = 0;
    for (const ge::classic::SwitchSpec& s : ge::classic::switches())
      n += s.group == ge::classic::kSwitchGroups[g];
    CHECK_MSG(n > 0, std::string(ge::classic::kSwitchGroups[g]) + " has no switch");
  }
  // What the player asked for by name.
  for (const char* id : {"r_decals", "r_flames", "r_skies", "r_water", "r_lava",
                         "r_muzzleflash_smoke", "r_teleports", "r_teleports_lit"}) {
    CHECK_MSG(ge::classic::find_switch(id) != nullptr, std::string(id) + " is not a switch");
  }
  CHECK(ge::classic::find_switch("nothing") == nullptr);
}

TEST(each_switch_is_an_archived_cvar_that_writes_its_value) {
  ge::console::Cvars cvars;
  ge::classic::Switches values;
  values.decals = false;  // binding writes the fallback
  ge::classic::bind_switches(cvars, &values);
  CHECK(values.decals);
  for (const ge::classic::SwitchSpec& s : ge::classic::switches()) {
    const ge::console::Cvar* c = cvars.find(s.id);
    CHECK_MSG(c != nullptr, std::string(s.id) + " was not bound");
    if (c == nullptr) continue;
    CHECK((c->flags & ge::console::kArchive) != 0);
    CHECK(c->kind == ge::console::CvarKind::boolean);
    CHECK(c->on() == ge::classic::Switches{}.*s.field);
  }
  CHECK(cvars.set("r_decals", "0", ge::console::Source::local) == ge::console::SetResult::changed);
  CHECK(!values.decals);
  CHECK(cvars.set("r_models_smooth", "0", ge::console::Source::local) ==
        ge::console::SetResult::changed);
  CHECK(!values.smooth);
}

TEST(the_upscaler_is_one_setting_with_a_row_for_every_choice) {
  ge::console::Cvars cvars;
  ge::classic::Switches values;
  ge::classic::bind_switches(cvars, &values);
  const ge::console::Cvar* c = cvars.find("r_upscaler");
  CHECK(c != nullptr);
  if (c == nullptr) return;
  CHECK(c->kind == ge::console::CvarKind::integer && (c->flags & ge::console::kArchive) != 0);
  CHECK(values.upscaler == 1 && c->value == "1");  // the trained network, as it always was
  CHECK(int32_t(std::size(ge::classic::kUpscalers)) == ge::classic::kUpscalerCount);
  for (int32_t v = 0; v < ge::classic::kUpscalerCount; v++) {
    const ge::classic::UpscalerRow& row = ge::classic::upscaler_row(v);
    CHECK(row.value == v && ge::classic::find_upscaler(row.word) == &row);
    CHECK_MSG(c->values.find(std::to_string(v) + ": ") != std::string::npos,
              "r_upscaler's words leave out " + std::to_string(v));
  }
  cvars.set("r_upscaler", "2", ge::console::Source::local);
  CHECK(values.upscaler == 2);
}

TEST(the_upscaler_reaches_the_pipeline_options) {
  ge::classic::Switches values;
  ce::RunOptions opts;
  ce::apply_bakes(values, &opts);
  CHECK(opts.cached_network == ce::kUpscalerWeights.sha256);  // the cache's weights, when there
  CHECK(!ge::classic::draws_apart(ge::classic::upscaler_row(opts.upscaler)));
  values.upscaler = 2;  // the walls apart, the rest by the network still
  ce::apply_bakes(values, &opts);
  CHECK(opts.cached_network == ce::kUpscalerWeights.sha256);
  CHECK(ge::classic::draws_apart(ge::classic::upscaler_row(opts.upscaler)));
  values.upscaler = 0;
  ce::apply_bakes(values, &opts);
  CHECK(opts.textures.network == nullptr);
  CHECK(opts.cached_network.empty());
}
