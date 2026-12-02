// Every classic-enhance effect a switch (games/shooters_edge/classic/enhance_switches.hpp; the
// bakes, games/shooters_edge/classicenhance/switches.hpp): the catalog's ids are unique and each
// names a field of its own; every group has switches and every switch a group; the cvars are named
// by the ids, archived, at the catalog's defaults, and writing one writes the value; the bake
// switches reach the pipeline's options.
//
// ge:summary Tests the classic-enhance switches' catalog, their cvars and their bake options
// ge:keywords test classicenhance switches catalog cvar toggle bake options defaults
// ge:skill classicenhance testing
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
  // Every bool of Switches is in the catalog.
  CHECK(ge::classic::kSwitchCount * sizeof(bool) == sizeof(ge::classic::Switches));
  for (size_t g = 0; g < ge::classic::kSwitchGroupCount; g++) {
    int n = 0;
    for (const ge::classic::SwitchSpec& s : ge::classic::switches())
      n += s.group == ge::classic::kSwitchGroups[g];
    CHECK_MSG(n > 0, std::string(ge::classic::kSwitchGroups[g]) + " has no switch");
  }
  // What the player asked for by name.
  for (const char* id : {"r_decals", "r_flames", "r_skies", "r_water", "r_lava",
                         "r_muzzleflash_smoke", "r_teleports"}) {
    CHECK_MSG(ge::classic::find_switch(id) != nullptr, std::string(id) + " is not a switch");
  }
  CHECK(ge::classic::find_switch("nothing") == nullptr);
}

TEST(each_switch_is_an_archived_cvar_that_writes_its_value) {
  ge::console::Cvars cvars;
  ge::classic::Switches values;
  values.decals = false;  // binding writes the fallback
  ge::classic::bind_switches(cvars, &values);
  CHECK(values.decals && !values.rounded);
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
  CHECK(cvars.set("r_models_rounded", "1", ge::console::Source::local) ==
        ge::console::SetResult::changed);
  CHECK(values.rounded);
}

TEST(the_bake_switches_reach_the_pipeline_options) {
  ge::classic::Switches values;
  ce::RunOptions opts;
  ce::apply_bakes(values, &opts);
  CHECK(opts.models.round == 0);
  CHECK(opts.cached_network == ce::kUpscalerWeights.sha256);  // the cache's weights, when there
  values.rounded = true;
  values.upscaler = false;
  ce::apply_bakes(values, &opts);
  CHECK(opts.models.round == 4);
  CHECK(opts.textures.network == nullptr);
  CHECK(opts.cached_network.empty());
  int bakes = 0;
  for (const ge::classic::SwitchSpec& s : ge::classic::switches()) bakes += s.bake;
  CHECK(bakes == 2);
}
