// A MAP FILE UNDER THE MOD SERVER: the 29 fixture map read into a MapSpec (its world's hulls, its
// entity lump) and loaded by the test mod; a player spawned on a deathmatch spot in the hall falls
// onto its floor and stands there; the server's visibility hook answers from the map's PVS and
// hearing from its PHS (the hall hears the vault it cannot see); a 38 map builds no hulls and hands
// its brushes over for the rules that trace them.
//
// ge:summary Test: a fixture map file loaded by the mod server: a player stands, the PVS and PHS
// ge:keywords test shooters-edge bsp map read_bsp_map use_map_sets pvs phs vis load_map fixture
// ge:skill shooter quakec bsp testing
#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include "bsp/write.hpp"
#include "check.hpp"
#include "shooters_edge/games/q1/server/qc_server.hpp"
#include "shooters_edge/games/q1/server/test_mod.hpp"
#include "shooters_edge/server/bsp_map.hpp"

namespace {

namespace br = ge::bsp;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;

std::vector<uint8_t> written(br::Family f) {
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK(br::write_bsp(br::sample_fixture(), f, &bytes, &error));
  return bytes;
}

}  // namespace

TEST(a_player_spawned_in_the_fixture_hall_stands_on_its_floor) {
  ge::quakec::Progs progs;
  std::string error;
  CHECK_MSG(sv::build_test_mod(progs, error), error);
  sv::QcServerOptions o;
  o.loop.max_edicts = 1024;
  std::unique_ptr<sv::QcServer> s = sv::make_qc_server(progs, o, error);
  CHECK_MSG(s != nullptr, error);
  if (!s) return;

  sv::BspMap map;
  sv::MapSpec spec;
  CHECK_MSG(sv::read_bsp_map(written(br::Family::v29), "halls", &map, &spec, error), error);
  CHECK(spec.models.size() == 1);
  CHECK(spec.entities.find("worldspawn") != std::string::npos);
  spec.entities += "{\n\"classname\" \"info_player_deathmatch\"\n\"origin\" \"256 192 64\"\n}\n";
  CHECK_MSG(sv::load_map(*s, spec, error), error);
  sv::use_map_sets(*s, map);
  CHECK(s->models[1] == "maps/halls.bsp");

  sv::connect(*s, 0, "one", false, true);
  sh::Packet p;
  p.client = 0;
  for (sh::MoveCmd& c : p.cmds) c.msec = 13;
  for (int frame = 0; frame < 60; frame++) {
    p.sequence = frame + 1;
    sv::qc_frame(*s, &p, 1);
  }
  const sh::Vec3f at = s->sv.edicts[1].origin;
  CHECK_MSG(std::fabs(at.z - 24) < 0.1f, "z " + std::to_string(at.z));
  CHECK(at.x > 0 && at.x < 512 && at.y > 0 && at.y < 384);
}

TEST(the_server_s_sets_are_the_map_s_pvs_and_phs) {
  sv::BspMap map;
  sv::MapSpec spec;
  std::string error;
  CHECK_MSG(sv::read_bsp_map(written(br::Family::bsp2), "halls", &map, &spec, error), error);
  CHECK(!map.map.phs.empty());
  ge::quakec::Progs progs;
  CHECK_MSG(sv::build_test_mod(progs, error), error);
  std::unique_ptr<sv::QcServer> s = sv::make_qc_server(progs, {}, error);
  CHECK_MSG(s != nullptr, error);
  if (!s) return;
  sv::use_map_sets(*s, map);
  const sh::Vec3f hall{256, 192, 64}, corridor{224, 600, 64}, vault{544, 672, 64};
  CHECK(s->vis(s->vis_ctx, hall, corridor, true));
  CHECK(!s->vis(s->vis_ctx, hall, vault, true));
  CHECK(s->vis(s->vis_ctx, hall, vault, false));
  // Outside the map: a leaf with no cluster sees and hears nothing.
  CHECK(!s->vis(s->vis_ctx, {-100, -100, -100}, hall, true));
}

// The hook remembers each point's cluster; asked again and again, across far more points than it
// keeps, every answer is still the map's own.
TEST(the_server_s_sets_answer_from_memory_as_the_map_does) {
  sv::BspMap map;
  sv::MapSpec spec;
  std::string error;
  CHECK_MSG(sv::read_bsp_map(written(br::Family::bsp2), "halls", &map, &spec, error), error);
  ge::quakec::Progs progs;
  CHECK_MSG(sv::build_test_mod(progs, error), error);
  std::unique_ptr<sv::QcServer> s = sv::make_qc_server(progs, {}, error);
  CHECK_MSG(s != nullptr, error);
  if (!s) return;
  sv::use_map_sets(*s, map);
  const auto cluster = [&](sh::Vec3f p) {
    const float at[3] = {p.x, p.y, p.z};
    return map.map.leaves[br::leaf_at(map.map, at)].cluster;
  };
  const sh::Vec3f eye{256, 192, 64};
  int wrong = 0, seen = 0;
  for (int pass = 0; pass < 2; pass++) {
    for (int x = -64; x < 832; x += 12) {
      for (int y = -64; y < 832; y += 12) {
        for (int z = -16; z < 160; z += 44) {
          const sh::Vec3f p{static_cast<float>(x) + 0.5f, static_cast<float>(y),
                            static_cast<float>(z)};
          const bool sees = s->vis(s->vis_ctx, eye, p, true);
          const bool hears = s->vis(s->vis_ctx, p, eye, false);
          wrong += sees != br::cluster_sees(map.map, cluster(eye), cluster(p));
          wrong += hears != br::cluster_hears(map.map, cluster(p), cluster(eye));
          seen += sees;
        }
      }
    }
  }
  CHECK(wrong == 0);
  CHECK(seen > 0);
}

// What a client is sent goes by the body's box and the eye's surroundings: a body whose middle
// stands in a room out of sight is there when any of it reaches into one the eye sees, and an eye
// just over a doorway's edge sees what the other side of the edge does.
TEST(a_body_half_out_of_sight_is_seen_by_the_part_that_shows) {
  sv::BspMap map;
  sv::MapSpec spec;
  std::string error;
  CHECK_MSG(sv::read_bsp_map(written(br::Family::bsp2), "halls", &map, &spec, error), error);
  ge::quakec::Progs progs;
  CHECK_MSG(sv::build_test_mod(progs, error), error);
  std::unique_ptr<sv::QcServer> s = sv::make_qc_server(progs, {}, error);
  CHECK_MSG(s != nullptr, error);
  if (!s) return;
  sv::use_map_sets(*s, map);
  const sh::Vec3f eye{256, 192, 64}, vault{544, 672, 64}, one{1, 1, 1};
  CHECK(!s->vis_box(s->vis_ctx, eye, vault - one, vault + one));
  // Across the map: a box is seen wherever its middle is, and at places where its middle is not.
  int beyond_middle = 0, missed = 0;
  for (int pass = 0; pass < 2; pass++) {
    for (int x = 0; x < 832; x += 12) {
      for (int y = 0; y < 832; y += 12) {
        const sh::Vec3f at{static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f, 40};
        const bool boxed =
            s->vis_box(s->vis_ctx, eye, at - sh::Vec3f{16, 16, 24}, at + sh::Vec3f{16, 16, 32});
        const bool middle = s->vis(s->vis_ctx, eye, at, true);
        missed += middle && !boxed;
        beyond_middle += boxed && !middle;
      }
    }
  }
  CHECK(missed == 0);
  CHECK(beyond_middle > 0);
}

TEST(a_map_that_sweeps_through_brushes_hands_its_brushes_over_and_builds_no_hulls) {
  sv::BspMap map;
  sv::MapSpec spec;
  std::string error;
  CHECK_MSG(sv::read_bsp_map(written(br::Family::v38), "halls", &map, &spec, error), error);
  CHECK(spec.name == "halls" && spec.models.empty() && !spec.entities.empty());
  CHECK(spec.brushes.get() == &map.map);  // a view of the map read, kept alive by the caller
  CHECK(map.world.models.empty());
}
