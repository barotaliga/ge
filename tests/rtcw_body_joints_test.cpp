// Where a character's joints are on Return to Castle Wolfenstein's server
// (games/rtcw/server/rtcw_body_joints.hpp) and what goes by them: its box, a round in the head, the
// part struck, what it sees, and how its dead body is pushed (rtcw_game_corpses.hpp).
//
// ge:summary Test: a character's box, head, struck part, eyes and corpse go by its figure's pose
// ge:keywords test rtcw body-joints headshot box pose corpse slide stairs wall eye
// ge:skill shooter testing
#include <cmath>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "bsp/map.hpp"
#include "bsp/read.hpp"
#include "bsp/trace.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "morph/bone_model.hpp"
#include "morph/write.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move_scenarios.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_player_entity.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_shots.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_harm.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"

namespace {

namespace br = ge::bsp;
namespace gc = ge::classic;
namespace mo = ge::morph;
namespace sv = shooters_edge::server;
using J = sv::RtcwJoint;

// The clips: a frame each. It stands with its neck 32 over its origin, bows with it 10 up and 30
// ahead, stretches with it 90 up, lies with it 30 ahead at 20 below.
enum Pose : uint8_t { kStands, kBows, kStretches, kLies };

mo::BoneModel::Frame posed(float root, float reach_pitch, float long_by) {
  mo::BoneModel::Frame f;
  f.radius = 64;
  f.root = {0, 0, root};
  f.bones.resize(4);
  f.bones[1].toward = {reach_pitch, 0};  // the neck
  f.bones[2].toward = {0, -90};          // the right arm
  f.bones[3].toward = {90, 0};           // the left leg
  f.bones[0].angles = {0, 0, 0};
  f.root[2] += long_by;
  return f;
}

std::string figure_bytes() {
  mo::BoneModel m;
  m.bones = {{"pelvis", -1, 0, 0, false},
             {"neck", 0, 0, 30, false},
             {"arm", 0, 0, 12, false},
             {"leg", 0, 0, 14, false}};
  m.frames = {posed(2, -90, 0), posed(10, 0, 0), posed(2, -90, 58), posed(-20, 0, 0)};
  mo::BoneModel::Surface s;
  s.name = "u_body";
  s.fewest_vertices = 3;
  for (int n = 0; n < 3; ++n) {
    mo::BoneModel::Vertex v;
    v.normal = {1, 0, 0};
    v.first_weight = uint32_t(n);
    v.weight_count = 1;
    s.weights.push_back({0, 1, {float(n == 0), float(n == 1), float(n == 2)}});
    s.vertices.push_back(v);
  }
  s.indices = {0, 1, 2};
  s.collapse = {0, 0, 1};
  s.bone_refs = {0};
  m.surfaces = {s};
  m.tags = {{"tag_head", 1}, {"tag_torso", 0}, {"tag_armright", 2}, {"tag_legleft", 3}};
  const std::vector<uint8_t> bytes = mo::write_bone_model(m);
  return {bytes.begin(), bytes.end()};
}

std::string head_bytes() {
  mo::Model m;
  m.st = {0, 0, 1, 0, 0, 1};
  m.indices = {0, 1, 2};
  m.source_vertex = {0, 1, 2};
  mo::Frame f;
  f.positions = {0, 0, 0, 4, 0, 0, 0, 4, 0};
  m.frames = {f};
  mo::Surface s;
  s.name = "h_head";
  s.materials = {"own.tga"};
  s.vertex_count = s.index_count = 3;
  m.surfaces = {s};
  const std::vector<uint8_t> bytes = mo::write_model3(m);
  return {bytes.begin(), bytes.end()};
}

bool read_figure(void*, const std::string& path, std::string& bytes) {
  static const std::map<std::string, std::string> kFiles = {
      {"head_default.skin", "h_head,models/players/doll/head.tga\n"},
      {"head.md3", head_bytes()},
      {"body_default.skin", "u_body,models/players/doll/body.tga\n"},
      {"body.mds", figure_bytes()},
      {"wolfanim.cfg",
       "VERSION 2\nSKELETAL\nSTARTANIMS\nstands 0 1 1 20 0\nbows 1 1 1 20 0\n"
       "stretches 2 1 1 20 0\nlies 3 1 1 20 0\nENDANIMS\n"}};
  const std::string dir = "models/players/doll/";
  const auto it = path.starts_with(dir) ? kFiles.find(path.substr(dir.size())) : kFiles.end();
  if (it == kFiles.end()) return false;
  bytes = it->second;
  return true;
}

constexpr int32_t kSlipsEast = 0x4000000 | 0x20000000;
constexpr float kFeet = 24.125f;

// A floor, slippery eastward past y 200; a wall whose face is x 300; a beam 80 up over y -200.
struct Hall {
  br::Map map;
  std::unique_ptr<br::BrushTracer> tracer;
  std::unique_ptr<sv::RtcwGameRules> rules = std::make_unique<sv::RtcwGameRules>();
  int32_t now = 1000;

  Hall() {
    br::BrushWorld world;
    world.models.resize(1);
    const auto add = [&](std::array<float, 3> lo, std::array<float, 3> hi, int32_t surface) {
      br::WorldBrush b = br::box_brush(lo.data(), hi.data());
      for (auto& side : b.sides) side.flags = surface;
      world.models[0].push_back(b);
    };
    add({-600, -600, -32}, {600, 200, 0}, 0);
    add({-600, 200, -32}, {600, 600, 0}, kSlipsEast);
    add({300, -600, 0}, {332, 600, 256}, 0);
    add({-600, -240, 80}, {290, -160, 96}, 0);
    std::vector<uint8_t> bytes;
    std::string why;
    CHECK_MSG(br::write_brush_world(world, &bytes, &why, br::Family::v46), why);
    CHECK_MSG(br::read_bsp(bytes, &map, &why), why);
    tracer = std::make_unique<br::BrushTracer>(map);
    sv::RtcwGameRules& r = *rules;
    r.set.map_name = "hall";
    r.set.max_clients = 8;
    r.set.anims = {nullptr, read_figure};
    CHECK_MSG(sv::rtcw_rules_start(r,
                                   "{\n\"classname\" \"worldspawn\"\n}\n"
                                   "{\n\"classname\" \"info_player_start\"\n"
                                   "\"origin\" \"0 0 24\"\n}\n",
                                   sv::rtcw_brush_collide(*tracer), now, 7),
              r.fault);
    CHECK(sv::rtcw_rules_connect(r, 0, "\\name\\BJ", true).empty());
    sv::rtcw_rules_begin(r, 0);
    r.campaign.gathering = false;
    ps(0).origin[2] = kFeet;
    frames(1);
  }

  gc::RtcwPlayerState& ps(int slot) { return rules->game.clients[size_t(slot)]; }
  sv::RtcwEnt& ent(int slot) { return rules->game.ents[size_t(slot)]; }
  float top(int slot) { return ent(slot).r.maxs.z; }
  void frames(int n) {
    for (; n > 0; --n) sv::rtcw_rules_frame(*rules, now += 50);
  }

  // A soldier in slot 1 at (x, y), facing +x, on the clip `pose`.
  void stand(float x, float y, Pose pose, const char* skin = "doll/default") {
    sv::RtcwGameRules& r = *rules;
    ps(1) = gc::rtcw_spawn_state({x, y, kFeet});
    ps(1).client = 1;
    ps(1).ai_character = int32_t(gc::RtcwCastCharacter::kSoldier);
    sv::RtcwEnt& e = ent(1);
    e.s.type = gc::kRtcwTypePlayer;
    e.r.origin = {x, y, kFeet};
    e.r.contents = gc::kRtcwBody;
    e.r.sv_flags = sv::kRtcwSvCast;
    sv::RtcwCampaignCast cast;
    cast.spawner = cast.slot = 1;
    cast.setup.character = gc::RtcwCastCharacter::kSoldier;
    gc::rtcw_cast_box(cast.setup.character, cast.setup.mins, cast.setup.maxs);
    for (int i = 0; i < 3; ++i) {
      ps(1).mins[i] = e.r.mins[i] = cast.setup.mins[i];
      ps(1).maxs[i] = e.r.maxs[i] = cast.setup.maxs[i];
    }
    ge::gen3::space_link(r.space, e);
    r.campaign.cast_in[1] = int32_t(r.campaign.casts.size());
    r.campaign.casts.push_back(cast);
    const size_t faults = r.game.anims.faults.size();  // the player's own figure is not here
    sv::rtcw_joints_wear(r.game, 1, skin, "default");
    CHECK_MSG(r.game.anims.faults.size() == faults, r.game.anims.faults.back());
    play(pose);
  }
  // The clip taken up, its joints as a frame that is over leaves them.
  void play(Pose pose) {
    sv::RtcwEnt& e = ent(1);
    ps(1).legs_anim = ps(1).torso_anim = int32_t(pose);
    gc::RtcwMoveKeep keep;
    gc::rtcw_player_to_entity(ps(1), keep, e.s, gc::RtcwRelease::kSingle, true);
    for (int n = 0; n < 10; ++n) {
      rules->game.level_time = now += 50;
      sv::rtcw_joints_frame(rules->game);
    }
  }
  int32_t struck(ge::shooter::Vec3f at, ge::shooter::Vec3f way) {
    const int32_t before = ps(1).stats[gc::kRtcwStatHealth];
    sv::rtcw_harm(*rules, {.target = 1,
                           .attacker = 0,
                           .way = way,
                           .at = at,
                           .damage = 10,
                           .cause = gc::kRtcwDeathMp40});
    return before - ps(1).stats[gc::kRtcwStatHealth];
  }
};

bool near(float a, float b) { return std::fabs(a - b) < 0.01f; }

}  // namespace

TEST(joints_stand_in_the_world_where_the_pose_has_them) {
  Hall t;
  t.stand(100, 40, kStands);
  const gc::RtcwJointAt* head = sv::rtcw_joint(t.rules->game, 1, J::kHead);
  CHECK(head != nullptr);
  if (head == nullptr) return;
  CHECK(near(head->at[0], 100) && near(head->at[1], 40));
  CHECK(near(head->at[2], kFeet + 32) && near(sv::rtcw_joint_up(*head, 5).z, kFeet + 37));
  CHECK(sv::rtcw_joint(t.rules->game, 1, J::kChest) == nullptr);  // the figure has none
  CHECK(sv::rtcw_joint(t.rules->game, 0, J::kHead) == nullptr);   // nor has the player
  CHECK(sv::rtcw_joint_struck(t.rules->game, 1, {100, 40, 70}) == 1);
  CHECK(sv::rtcw_joint_struck(t.rules->game, 1, {110, 40, 25}) == 3);
  CHECK(sv::rtcw_joint_struck(t.rules->game, 1, {104, 26, 27}) == 5);
  CHECK(sv::rtcw_joint_struck(t.rules->game, 1, {100, 40, 6}) == 8);
  t.stand(100, 40, kStands, "doll");  // no skin named: the default one
  CHECK(sv::rtcw_joint(t.rules->game, 1, J::kHead) != nullptr);
  sv::rtcw_joints_wear(t.rules->game, 1, "", "");
  CHECK(sv::rtcw_joint_struck(t.rules->game, 1, {100, 40, 70}) == 0);
}

// A hand's breadth over the head, no higher than thirty over its standing height, and never into
// what is above it.
TEST(a_character_s_box_reaches_over_its_head) {
  Hall t;
  t.stand(100, 40, kStands);
  t.frames(1);
  CHECK_MSG(near(t.top(1), 32 + 11), std::to_string(t.top(1)));
  CHECK(near(t.ps(1).maxs[2], t.top(1)));
  t.play(kBows);
  t.frames(1);
  CHECK_MSG(near(t.top(1), 10 + 11), std::to_string(t.top(1)));
  t.play(kStretches);
  t.frames(1);
  CHECK_MSG(near(t.top(1), 48 + 30), std::to_string(t.top(1)));

  Hall low;  // the beam lies 80 over the floor, 56 over its origin
  low.stand(100, -200, kStands);
  low.frames(1);
  low.play(kStretches);
  low.frames(1);
  CHECK_MSG(near(low.top(1), 32 + 11), std::to_string(low.top(1)));
}

TEST(a_round_finds_the_head_where_the_pose_has_it) {
  const ge::shooter::Vec3f along{1, 0, 0};
  Hall t;
  t.stand(100, 0, kStands);
  const float neck = kFeet + 32;
  CHECK(t.struck({82, 0, neck + 6}, along) > 10);
  CHECK((t.ps(1).entity_flags & sv::kRtcwFlagHatOff) != 0);
  Hall bowed;  // its neck 30 ahead of it and 10 up: nothing is left at its standing height
  bowed.stand(100, 0, kBows);
  CHECK(bowed.struck({82, 0, neck + 6}, along) <= 10);
  CHECK(bowed.struck({118, 0, kFeet + 16}, along) > 10);
}

TEST(a_dead_body_comes_out_of_the_wall_its_head_is_in) {
  Hall t;
  t.stand(280, 0, kLies);  // the wall's face is 20 ahead of it, its neck 30
  t.ps(1).stats[gc::kRtcwStatHealth] = 0;
  t.ps(1).move_type = gc::kRtcwMoveDead;
  t.ps(1).entity_flags |= gc::kRtcwFlagDead;
  t.rules->campaign.lives[1].died_at = t.now;
  t.play(kLies);
  t.frames(30);
  const float x = t.ps(1).origin[0];
  CHECK_MSG(x < 270 && x > 200, std::to_string(x));
  CHECK(t.rules->campaign.lives[1].rests);
  // Six seconds dead, it is let lie.
  Hall old;
  old.stand(280, 0, kLies);
  old.ps(1).stats[gc::kRtcwStatHealth] = 0;
  old.ps(1).move_type = gc::kRtcwMoveDead;
  old.ps(1).entity_flags |= gc::kRtcwFlagDead;
  old.rules->campaign.lives[1].died_at = old.now - 6000;
  old.play(kLies);
  old.frames(30);
  CHECK(near(old.ps(1).origin[0], 280));
}

TEST(a_dead_body_slides_down_slippery_stairs_until_its_head_meets_something) {
  Hall t;
  t.stand(0, 300, kLies);
  t.ps(1).stats[gc::kRtcwStatHealth] = 0;
  t.ps(1).move_type = gc::kRtcwMoveDead;
  t.ps(1).entity_flags |= gc::kRtcwFlagDead;
  t.rules->campaign.lives[1].died_at = t.now;
  t.play(kLies);
  t.frames(20);
  CHECK_MSG(t.ps(1).origin[0] > 40, std::to_string(t.ps(1).origin[0]));
  CHECK(near(t.ps(1).origin[1], 300));
  t.frames(200);
  CHECK(t.rules->campaign.lives[1].rests);
  CHECK_MSG(t.ps(1).origin[0] < 300, std::to_string(t.ps(1).origin[0]));
}
