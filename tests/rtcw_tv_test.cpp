// A Return to Castle Wolfenstein match watched (rtcw/net/rtcw_tv.hpp): a match of bots recorded by
// the server core plays back as every player was shown it, from the start and from a seek, over a
// change of map; an entity meant for one player is in his view alone; what the bots' hands did is
// beside it, with the weapons they fired.
//
// ge:summary Test: a Return to Castle Wolfenstein match recorded whole and played back to each view
// ge:keywords test rtcw tv broadcast record playback seek player-view audience commands bots
// ge:skill net replay testing
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

#include "brush/write.hpp"
#include "check.hpp"
#include "gen3/text.hpp"
#include "replay/commands.hpp"
#include "server/playback.hpp"
#include "server/record.hpp"
#include "server/server.hpp"
#include "shooters_edge/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/rtcw/net/rtcw_match_dedicated.hpp"
#include "shooters_edge/rtcw/net/rtcw_server_game.hpp"
#include "shooters_edge/rtcw/net/rtcw_tv.hpp"
#include "shooters_edge/rtcw/server/rtcw_delta.hpp"
#include "temp_dir.hpp"

namespace {

namespace br = ge::brush;
namespace cn = shooters_edge::net;
namespace fs = std::filesystem;
namespace g3 = ge::gen3;
namespace gc = ge::classic;
namespace gs = ge::server;
namespace sv = shooters_edge::server;

using View = std::vector<uint8_t>;

// Two maps of one floor, a side's spot at each end.
fs::path floor_maps(std::string_view name) {
  const fs::path root = fs::temp_directory_path() / name;
  ge::test::clear_dir(root);
  br::BrushWorld world;
  world.models.resize(1);
  const float lo[3] = {-512, -512, -16}, hi[3] = {512, 512, 0};
  world.models[0].push_back(br::box_brush(lo, hi));
  const auto put = [&world](const char* what, const char* where) {
    world.entities.push_back({{{"classname", what}, {"origin", where}}});
  };
  put("team_CTF_redplayer", "-200 0 24");
  put("team_CTF_redspawn", "-200 0 24");
  put("team_CTF_blueplayer", "200 0 24");
  put("team_CTF_bluespawn", "200 0 24");
  std::vector<uint8_t> bytes;
  std::string why;
  CHECK_MSG(br::write_brush_world(world, &bytes, &why, br::Family::v46), why);
  const fs::path maps = root / "main" / "maps";
  fs::create_directories(maps);
  for (const char* file : {"mp_near.bsp", "mp_far.bsp"})
    std::ofstream(maps / file, std::ios::binary)
        .write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
  return root;
}

struct Watched {
  fs::path root;
  gs::Server server;
  bool open = false;

  explicit Watched(std::string_view folder) : root(floor_maps(folder)) {
    gs::ServerConfig c;
    c.root = root.string();
    c.map = "mp_near";
    c.maxclients = 8;
    c.offline = true;
    c.rules["g_warmup"] = "0";
    std::string error;
    open = gs::server_open(server, cn::rtcw_server_game(), c, nullptr, nullptr, error);
    CHECK_MSG(open, error);
  }
  Watched(const Watched&) = delete;
  Watched& operator=(const Watched&) = delete;
  ~Watched() {
    if (open) gs::server_close(server);
    ge::test::clear_dir(root);
  }
  bool type(const std::string& line) { return server.game->console(server.state, line); }
  std::vector<View> views(int players) {
    std::vector<View> out(static_cast<size_t>(players));
    for (int p = 0; p < players; ++p)
      server.game->player_view(server.state, p, out[static_cast<size_t>(p)]);
    return out;
  }
};

}  // namespace

TEST(a_recorded_match_plays_back_as_each_player_was_shown_it) {
  Watched w("ge_rtcw_tv_record");
  if (!w.open) return;
  CHECK(w.type("addbot Fritz 4 axis soldier"));
  CHECK(w.type("addbot Joe 4 allies medic"));
  for (int i = 0; i < 200; ++i) gs::server_frame(w.server);
  gs::Recording rec;
  rec.keyframe_seconds = 2;
  std::string error;
  CHECK_MSG(gs::record_begin(rec, w.server, error), error);

  const int seats = 8;
  std::vector<std::vector<View>> live;
  live.push_back(w.views(seats));
  for (int i = 0; i < 1600; ++i) {
    if (i == 900) CHECK(w.type("map mp_far"));
    gs::server_frame(w.server);
    gs::record_frame(rec, w.server);
    // Between two steps of the rules, told in one byte, a watcher still sees the last one.
    const bool stepped = w.server.tv_frame_bytes.size() > 1;
    live.push_back(stepped ? w.views(seats) : live.back());
  }
  gs::record_finish(rec, w.server);

  gs::Playback pb;
  CHECK_MSG(gs::playback_open(pb, cn::rtcw_server_game(), rec.bytes, error), error);
  CHECK_MSG(pb.frames.size() + 1 == live.size(), std::to_string(pb.frames.size()));
  CHECK(gs::playback_players(pb) >= 2);
  int wrong = 0, seen = 0;
  const auto hold = [&](int64_t frame) {
    for (int p = 0; p < seats; ++p) {
      View v;
      gs::playback_view(pb, p, v);
      seen += v.empty() ? 0 : 1;
      wrong += v == live[static_cast<size_t>(frame)][static_cast<size_t>(p)] ? 0 : 1;
    }
  };
  hold(0);
  while (gs::playback_step(pb, error)) hold(pb.at);
  CHECK_MSG(error.empty(), error);
  CHECK_MSG(wrong == 0, std::to_string(wrong) + " views differ from the live match's");
  CHECK_MSG(seen == 2 * static_cast<int>(live.size()), std::to_string(seen));
  for (const int64_t at : {int64_t{1}, int64_t{880}, int64_t{920}, int64_t{1600}}) {
    CHECK_MSG(gs::playback_seek(pb, at, error), error);
    hold(at);
  }
  CHECK_MSG(wrong == 0, std::to_string(wrong) + " views differ after a seek");
  CHECK_MSG(rec.bytes.size() < 96'000, std::to_string(rec.bytes.size()));

  // The bots' hands, with their buttons and weapons by name.
  ge::replay::CommandLayout names;
  std::vector<ge::replay::TimedCommand> did;
  CHECK_MSG(ge::replay::stream_commands(rec.bytes, names, did, error), error);
  CHECK_MSG(did.size() > 200, std::to_string(did.size()));
  int shots = 0;
  for (const ge::replay::TimedCommand& c : did) shots += c.command.fired != 0 ? 1 : 0;
  CHECK_MSG(shots > 0, "no shot told among " + std::to_string(did.size()) + " commands");
}

TEST(an_entity_for_one_player_is_in_his_view_alone) {
  cn::RtcwTvState m;
  m.server_time = 1000;
  for (const size_t n : {size_t{1}, size_t{40}}) m.players[n].present = true;
  m.entities[100].present = true;
  m.entities[100].state.number = 100;
  const auto views = [](const cn::RtcwTvState& of) {
    std::vector<View> out(3);
    g3::tv_view(of, 1, out[0]);
    g3::tv_view(of, 40, out[1]);
    g3::tv_view(of, 2, out[2]);
    return out;
  };
  const std::vector<View> all = views(m);
  CHECK(!all[0].empty() && !all[1].empty() && all[2].empty());
  m.entities[100].client = 40;
  m.entities[100].audience = g3::TvFor::only;
  const std::vector<View> one = views(m);
  CHECK(one[0].size() < all[0].size() && one[1] == all[1]);
  m.entities[100].audience = g3::TvFor::all_but;
  const std::vector<View> rest = views(m);
  CHECK(rest[0] == all[0] && rest[1].size() < all[1].size());
  // The last seat, the last text and the last entity the wire has a number for read back.
  m.strings.back() = "the last";
  m.players[63].present = true;
  m.entities[m.entities.size() - 2].present = true;
  m.entities[m.entities.size() - 2].state.number = int32_t(m.entities.size()) - 2;
  std::vector<uint8_t> bytes;
  g3::tv_write_keyframe(m, bytes);
  cn::RtcwTvState back;
  std::string error;
  CHECK_MSG(g3::tv_read(back, bytes, error), error);
  CHECK(back.strings == m.strings && g3::tv_players(back) == 64);
  CHECK(views(back) == views(m));
}

TEST(a_watched_player_is_where_he_stands_and_the_fallen_who_wait_have_no_body) {
  cn::RtcwTvState m;
  m.players[5].present = true;
  gc::RtcwPlayerState& ps = m.players[5].state;
  ps.origin[0] = 64;
  ps.velocity[1] = -32;
  ps.view_angles[1] = 90;
  ps.stats[gc::kRtcwStatHealth] = 80;
  const auto place = [&m](int slot) {
    sv::WatchPlace out;
    cn::rtcw_watch_place()(&m, slot, out);
    return out;
  };
  CHECK(place(5).in && place(5).alive && place(5).origin.x == 64 && place(5).velocity.y == -32 &&
        place(5).yaw == 90);
  ps.move_flags = gc::kRtcwFlagLimbo;
  CHECK(place(5).in && !place(5).alive);
  ps.move_flags = 0;
  ps.move_type = gc::kRtcwMoveSpectator;
  CHECK(!place(5).in && !place(4).in && !place(64).in);
}

TEST(every_weapon_and_button_of_a_recording_has_a_name) {
  const gs::ServerGame& game = cn::rtcw_server_game();
  const auto count = [](const char* names) { return int(g3::split_words(names).size()); };
  CHECK_MSG(count(game.command_weapons) == gc::kRtcwMpWeaponCount - 1,
            std::to_string(count(game.command_weapons)));
  CHECK_MSG(count(game.command_buttons) == 15, game.command_buttons);
}
