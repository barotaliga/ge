// Quake III Arena's recording through the shared demo reader (games/q3/client/q3_demo_play.hpp):
// opened by its bytes, each usable snapshot a frame of the shared state, a copy playing on alone;
// lost messages and a cut file; warm-up, the level's picture, sounds and voices, low ammunition,
// the eye's glide, votes, forced figures, team lines and places.
//
// ge:summary Tests: a Quake III Arena recording read by open_demo and next_frame, copied mid-way
// ge:keywords q3 demo dm_68 open_demo next_frame demo-state copy seek config-string test
// ge:skill shooter replay testing

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>
#include "audio/synth.hpp"
#include "audio/wav.hpp"
#include "bsp/map.hpp"
#include "check.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/demo_heard.hpp"
#include "shooters_edge/client/demos/demo_hotspots.hpp"
#include "shooters_edge/client/demos/demo_lerp.hpp"
#include "shooters_edge/client/demos/demo_scan.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/view/view_jolt.hpp"
#include "shooters_edge/games/q3/client/q3_announcer.hpp"
#include "shooters_edge/games/q3/client/q3_cvars.hpp"
#include "shooters_edge/games/q3/client/q3_demo_dm68.hpp"
#include "shooters_edge/games/q3/client/q3_demo_play.hpp"
#include "shooters_edge/games/q3/client/q3_demo_script.hpp"
#include "shooters_edge/games/q3/client/q3_event_sounds.hpp"
#include "shooters_edge/games/q3/defs/q3_arms.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/defs/q3_items.hpp"
#include "shooters_edge/games/q3/net/q3_server_message.hpp"
#include "vfs/pak.hpp"

namespace {

namespace cl = shooters_edge::client;

namespace cn = shooters_edge::net;

namespace gc = ge::classic;

// What a frame shows, folded: the clock, the eye, the status and every entity present.
uint64_t fold(uint64_t h, const cl::DemoState& s) {
  const auto mix = [&h](const void* bytes, size_t n) {
    const uint8_t* b = static_cast<const uint8_t*>(bytes);
    for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 1099511628211ull;
  };
  mix(&s.time, sizeof s.time);
  mix(&s.eye, sizeof s.eye);
  mix(&s.angles, sizeof s.angles);
  mix(s.stats, sizeof s.stats);
  mix(s.title.data(), s.title.size());
  for (size_t i = 0; i < s.entities.size(); i++) {
    const cl::DemoEntity& e = s.entities[i];
    if (!e.present) continue;
    mix(&i, sizeof i);
    mix(&e.origin, sizeof e.origin);
    mix(&e.model, sizeof e.model);
  }
  for (const cl::DemoPrint& p : s.prints) mix(p.text.data(), p.text.size());
  return h;
}

uint64_t play_out(cl::Demo& d, int64_t* frames = nullptr) {
  uint64_t h = 14695981039346656037ull;
  std::string error;
  while (cl::next_frame(d, error) == cl::DemoRead::frame) {
    h = fold(h, d.state);
    if (frames) ++*frames;
  }
  CHECK(error.empty());
  return h;
}

// A recording made by a red player, each snapshot's message carrying the server's lines `said[k]`
// and the player's state as `each` leaves it for snapshot k.
std::vector<uint8_t> commanded(const std::vector<std::vector<std::string>>& said,
                               const std::function<void(cn::Q3PlayerState&, size_t)>& each = {}) {
  std::vector<uint8_t> file;
  std::vector<uint8_t> buffer(ge::gen3::kMaxMessage);
  cn::Q3GameState game;
  game.strings[cn::kQ3CsServerInfo] = "\\mapname\\q3dm7\\g_gametype\\3";
  game.strings[cn::kQ3CsSystemInfo] = "\\sv_serverid\\5";
  game.strings[size_t(cl::kQ3CsPlayers) + 2] = "n\\Cy\\t\\1\\model\\keel";
  game.client = 2;
  int32_t sequence = 4;
  {
    ge::gen3::BitWriter w{buffer};
    w.write_long(0);
    cn::q3_write_game_state(w, game);
    w.write_byte(ge::gen3::kSvcEnd);
    cl::q3_demo_append(file, sequence++, {buffer.data(), w.size()});
  }
  cn::Q3PlayerState me = {};
  me.client = 2;
  me.stats[gc::kQ3StatHealth] = 100;
  int32_t command = 0;
  for (size_t k = 0; k < said.size(); k++, sequence++) {
    ge::gen3::BitWriter w{buffer};
    w.write_long(0);
    for (const std::string& line : said[k]) cn::q3_write_server_command(w, ++command, line);
    if (each) each(me, k);
    cn::Q3SnapshotOut to{9000 + int32_t(k) * 100, 0, {}, &me, {}};
    cn::q3_write_snapshot(w, to, nullptr, 0, game.baselines);
    w.write_byte(ge::gen3::kSvcEnd);
    cl::q3_demo_append(file, sequence, {buffer.data(), w.size()});
  }
  cl::q3_demo_end(file);
  return file;
}

// How many of the frame's started sounds are the file `name`.
int heard_times(const cl::DemoState& s, std::string_view name) {
  int n = 0;
  for (const cl::DemoSound& x : s.started)
    if (x.name != nullptr && std::string_view(x.name) == name) ++n;
  return n;
}

}  // namespace

namespace {

// Another game of the same generation, whose reader takes any recording of the shared shape.
bool other_begin(std::span<const uint8_t>, cl::Demo& out);
const cl::ClientModule kOther{.id = "other", .demo_begin = &other_begin};
bool other_begin(std::span<const uint8_t>, cl::Demo& out) {
  out.state.format = cl::DemoFormat::gen3;
  out.state.module = &kOther;
  return true;
}

}  // namespace

TEST(the_loaded_game_is_asked_first_whether_a_recording_is_its_own) {
  cl::Demo d;
  std::string error;
  const std::vector<uint8_t> bytes = cl::write_q3_demo({});
  CHECK(cl::open_demo(bytes, d, error, &kOther) && d.state.module == &kOther);
  CHECK(d.state.format == cl::DemoFormat::gen3 && cl::third_generation(d.state.format));
  CHECK(cl::open_demo(bytes, d, error) && d.state.format == cl::DemoFormat::q3);
  CHECK(cl::third_generation(cl::DemoFormat::q3) && !cl::third_generation(cl::DemoFormat::q2));
}

TEST(a_scripted_recording_opens_and_plays_frame_by_frame) {
  cl::Demo d;
  std::string error;
  CHECK(cl::open_demo(cl::write_q3_demo({}), d, error));
  CHECK(d.state.format == cl::DemoFormat::q3 && d.state.protocol == 68);
  CHECK(d.state.module != nullptr && std::string(d.state.module->id) == "q3");
  CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
  const cl::DemoState& s = d.state;
  CHECK(s.map == "q3dm17" && s.title == "The scripted arena" && s.levels == 1);
  CHECK(s.time == 10.0 && s.frames == 1 && s.player == 0);
  // The eye rides the player's origin by his view height; the status is his.
  CHECK(s.eye.x == 300.0f && s.eye.y == 0.0f && s.eye.z == 24.125f + 26.0f);
  CHECK(s.angles.y == 90.0f && s.velocity.y == 300.0f);
  CHECK(s.stats[cl::kStatHealth] == 100 && s.stats[cl::kStatActiveWeapon] == 2);
  CHECK(s.stats[cl::kStatAmmo] == 50);
  // The areas shown, a set bit each: the snapshot's own bits name the hidden ones.
  CHECK(s.areas.size() == 2 && s.areas[0] == 0x03 && s.areas[1] == 0x00);
  // The level's named model keeps its index; an item's is its table row's world model.
  CHECK(s.models[0].empty());
  CHECK(cl::q3_demo_stream(d) != nullptr);
  // The frame carries the game's own view: the player's whole state on the server's clock.
  const cl::Q3DemoView* view = cl::q3_demo_view(s);
  CHECK(view != nullptr && view->server_time == 10000 && view->player.weapon == 2);
  // And what moves in it, sorted for a drawer: the item, and the player's own figure last.
  CHECK(view->scene.time_ms == 10000 && !view->scene.items.empty());
  CHECK(view->scene.items[0].item == 10 && view->scene.items[0].origin.x == -256.0f);
  CHECK(!view->scene.figures.empty() && view->scene.figures.back().own);
  // The module hands the same scene to the world's drawer, with each client's look.
  CHECK(s.module != nullptr && s.module->frame_things != nullptr);
  const cl::FrameThings things = s.module->frame_things(s);
  CHECK(things.q3 == &view->scene && things.figures.data() == s.figure_keys.data());
  CHECK(things.skins.size() == s.skins.size());
  cl::DemoState other = s;
  other.format = cl::DemoFormat::q2;
  CHECK(cl::q3_demo_view(other) == nullptr);
  CHECK(s.module->frame_things(other).q3 == nullptr);
  CHECK(cl::q3_demo_stream(d)->game.strings[32] == "models/items/one.md3");
  const cl::DemoEntity& item = s.entities[70];
  CHECK(item.present && item.origin.x == -256.0f && item.origin.z == 16.0f);
  CHECK(item.model >= cl::kQ3NamedModels);
  CHECK(s.models[size_t(item.model)] == gc::q3_items()[10].models[0]);
  // The other player: in the entity list and in his slot.
  CHECK(s.entities[1].present && s.players[1].present && s.players[1].vwep == 5);
  CHECK(s.players[1].frame == 22);

  int64_t frames = 1;
  int prints = 0;
  bool rocket_flew = false;
  while (cl::next_frame(d, error) == cl::DemoRead::frame) {
    frames++;
    prints += int(s.prints.size());
    // A rocket is where its path puts it at the frame's time: 900 units a second inward.
    const cl::DemoEntity& rocket = s.entities[101];
    if (s.frames == 26 && rocket.present) {
      const float r =
          std::sqrt(rocket.origin.x * rocket.origin.x + rocket.origin.y * rocket.origin.y);
      rocket_flew = std::fabs(r - std::fabs(300.0f - 900.0f * 0.25f)) < 0.01f;
    }
  }
  CHECK(error.empty() && frames == 200 && s.frames == 200 && d.ended);
  CHECK(prints == 5 && rocket_flew);
  CHECK(s.title == "The scripted arena, later");
  CHECK(s.frags[0] == 199 / 80 && s.time == 19.95);
}

TEST(a_copy_taken_part_way_plays_on_to_the_same_end) {
  cl::Demo d;
  std::string error;
  CHECK(cl::open_demo(cl::write_q3_demo({}), d, error));
  for (int i = 0; i < 77; i++) CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
  cl::Demo copy = d;  // a seek's snapshot
  int64_t rest = 0, rest_copy = 0;
  const uint64_t a = play_out(d, &rest);
  // The copy holds its own stream: the first one having played out changes nothing for it.
  CHECK(copy.state.frames == 77 && !copy.ended);
  const uint64_t b = play_out(copy, &rest_copy);
  CHECK(rest == 123 && rest_copy == 123 && a == b);
}

TEST(a_seek_back_onto_a_snapshot_shows_the_stream_it_plays_on_from) {
  // The view of a frame points into its reader. One copied back from a snapshot, with no frame
  // read after it, pointed into the reader the seek had just let go.
  cl::Timedemo t;
  std::string error;
  CHECK_MSG(cl::open_demo(cl::write_q3_demo({}), t.demo, error), error);
  t.start = t.demo;
  t.active = true;
  t.snap_every_s = 0.1;
  while (t.snaps.size() < 3 && cl::timedemo_step(t, error) != cl::TimedemoStep::end) {
  }
  CHECK(t.snaps.size() == 3);
  const auto* gone = cl::q3_demo_view(t.demo.state)->stream;
  CHECK(cl::demo_seek(t, t.snaps[1].timeline.t, error) != cl::TimedemoStep::error);
  const cl::Q3DemoView* view = cl::q3_demo_view(t.demo.state);
  CHECK(view != nullptr && view->stream != nullptr && view->stream != gone);
  CHECK(view->stream->newest.server_time == view->server_time);
}

TEST(lost_messages_and_a_cut_file_end_cleanly) {
  cl::Q3DemoScript script;
  script.lose_every = 7;
  cl::Demo d;
  std::string error;
  CHECK(cl::open_demo(cl::write_q3_demo(script), d, error));
  int64_t frames = 0;
  play_out(d, &frames);
  CHECK(frames > 100 && frames < 200 && !d.truncated);

  std::vector<uint8_t> cut = cl::write_q3_demo({});
  cut.resize(cut.size() / 2);
  cl::Demo half;
  CHECK(cl::open_demo(cut, half, error));
  frames = 0;
  play_out(half, &frames);
  CHECK(frames > 50 && frames < 150 && half.truncated && half.ended);
}

TEST(a_match_restarted_with_no_warm_up_is_fought_at_once) {
  cl::Demo d;
  std::string error;
  CHECK(cl::open_demo(commanded({{}, {"map_restart"}, {"cs 5 \"12000\"", "map_restart"}, {}}), d,
                      error));
  const cl::DemoState& s = d.state;
  CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
  CHECK(cl::q3_demo_view(s)->fights == 0 && heard_times(s, "feedback/fight.wav") == 0);
  CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
  CHECK(cl::q3_demo_view(s)->fights == 1 && heard_times(s, "feedback/fight.wav") == 1);
  CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);  // a warm-up to come: no fight yet
  CHECK(cl::q3_demo_view(s)->fights == 1 && heard_times(s, "feedback/fight.wav") == 0);
}

TEST(the_servers_word_for_the_levels_picture_takes_the_hud_off_until_another_level) {
  cl::Demo d;
  std::string error;
  CHECK(cl::open_demo(commanded({{}, {"clientLevelShot"}, {}}), d, error));
  CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
  CHECK(!cl::q3_demo_view(d.state)->level_shot);
  CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
  CHECK(cl::q3_demo_view(d.state)->level_shot);
  CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
  CHECK(cl::q3_demo_view(d.state)->level_shot);
}

TEST(a_levels_sound_named_with_a_star_is_said_in_the_players_own_voice) {
  // The level's sound 5 is "*gasp.wav"; the player (wearing keel) is put the event in snapshot 1.
  cl::Demo d;
  std::string error;
  CHECK(cl::open_demo(
      commanded({{"cs " + std::to_string(cl::kQ3CsSounds + 5) + " \"*gasp.wav\""}, {}, {}},
                [](cn::Q3PlayerState& me, size_t k) {
                  if (k != 1) return;
                  me.external_event = int32_t(gc::kQ3EvGeneralSound) | 256;
                  me.external_event_parm = 5;
                }),
      d, error));
  bool heard = false;
  for (int k = 0; k < 3; k++) {
    CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
    heard = heard || heard_times(d.state, "player/keel/gasp.wav") == 1;
  }
  CHECK(heard);
}

TEST(the_ammunition_running_low_clicks_and_a_power_running_out_beeps_each_second) {
  // Snapshots 100 ms apart from 9000: a machine gun with 30, 20 (low: four seconds of fire), 0
  // (out), then 50 again (no click); a quad ending at 11150 counts its last seconds down.
  const int32_t rounds[] = {30, 20, 0,  50, 50, 50, 50, 50, 50, 50, 50, 50,
                            50, 50, 50, 50, 50, 50, 50, 50, 50, 50, 50};
  std::vector<std::vector<std::string>> said(std::size(rounds));
  cl::Demo d;
  std::string error;
  CHECK(cl::open_demo(commanded(said,
                                [&](cn::Q3PlayerState& me, size_t k) {
                                  me.stats[gc::kQ3StatWeapons] = 1 << gc::kQ3Machinegun;
                                  me.ammo[gc::kQ3Machinegun] = rounds[k];
                                  me.powerups[gc::kQ3PowerQuad] = 11150;
                                }),
                      d, error));
  const cl::DemoState& s = d.state;
  std::vector<int> clicks, beeps;
  for (size_t k = 0; k < std::size(rounds); k++) {
    CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
    clicks.push_back(heard_times(s, "weapons/noammo.wav"));
    beeps.push_back(heard_times(s, "items/wearoff.wav"));
  }
  // 30 rounds is six seconds of fire: no warning; then low, out, and back.
  CHECK(clicks ==
        std::vector<int>({0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}));
  // 2.15 s left at 9000 (the first frame only notes the time): a beep as the time left passes
  // 2 s (at 9200) and 1 s (at 10200), none once the power has run out at 11150.
  int beeped = 0;
  for (int b : beeps) beeped += b;
  CHECK(beeps[2] == 1 && beeps[12] == 1 && beeped == 2);
}

TEST(a_far_falls_cry_holds_back_a_cry_of_pain_right_after) {
  // 100 ms apart from 9000: a far fall at 9100, a blow at 9200 (no cry), another at 9700.
  cl::Demo d;
  std::string error;
  CHECK(cl::open_demo(commanded(std::vector<std::vector<std::string>>(8),
                                [](cn::Q3PlayerState& me, size_t k) {
                                  if (k == 1)
                                    me.events[0] = gc::kQ3EvFallFar, me.event_sequence = 1;
                                  if (k == 2) me.events[1] = gc::kQ3EvPain, me.event_sequence = 2;
                                  if (k == 7) me.events[0] = gc::kQ3EvPain, me.event_sequence = 3;
                                  me.event_parms[0] = me.event_parms[1] = 60;
                                }),
                      d, error));
  std::vector<int> falls, pains;
  for (size_t k = 0; k < 8; k++) {
    CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
    int fall = 0, pain = 0;
    for (const cl::DemoSound& x : d.state.started) {
      const std::string_view name = x.name != nullptr ? x.name : "";
      fall += name.find("fall1") != std::string_view::npos ? 1 : 0;
      pain += name.find("pain") != std::string_view::npos ? 1 : 0;
    }
    falls.push_back(fall), pains.push_back(pain);
  }
  CHECK(falls == std::vector<int>({0, 1, 0, 0, 0, 0, 0, 0}));
  CHECK(pains == std::vector<int>({0, 0, 0, 0, 0, 0, 0, 1}));
}

TEST(a_blow_and_a_far_fall_are_told_to_the_view_and_v_jolt_takes_their_kicks_place) {
  // 100 ms apart from 9000: falling at 9000, down at 9100, struck from his right at 9200, slime
  // (both bytes 255: no way) at 9400.
  const auto play = [](double strength, std::vector<float>& eyes, std::vector<float>& rolls) {
    cl::set_view_jolt_strength(strength);
    cl::Demo d;
    std::string error;
    CHECK(cl::open_demo(commanded(std::vector<std::vector<std::string>>(5),
                                  [](cn::Q3PlayerState& me, size_t k) {
                                    me.ground_entity = k == 0 ? gc::kQ3EntityNone : 1022;
                                    me.velocity[2] = k == 0 ? -700.0f : 0.0f;
                                    if (k == 1)
                                      me.events[0] = gc::kQ3EvFallFar, me.event_sequence = 1;
                                    if (k < 2) return;
                                    me.damage_event = k < 4 ? 1 : 2;
                                    me.damage_count = 40;
                                    // The way to the source: his right, -y as he looks along +x.
                                    if (k == 2)
                                      gc::q3_blow_bytes({0, 100, 0}, me.damage_yaw,
                                                        me.damage_pitch);
                                    if (k == 4) me.damage_yaw = me.damage_pitch = 255;
                                  }),
                        d, error));
    for (int k = 0; k < 5; k++) {
      CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
      eyes.push_back(d.state.eye.z);
      rolls.push_back(d.state.kick.z);
    }
    cl::set_view_jolt_strength(0);
    return d.state.knocks;
  };
  std::vector<float> eyes, rolls, held_eyes, held_rolls;
  const cl::HeadKnocks off = play(0, eyes, rolls), on = play(1, held_eyes, held_rolls);
  for (const cl::HeadKnocks* k : {&off, &on}) {
    CHECK_MSG(k->taken == 2, std::to_string(k->taken));
    if (k->last.size() != 2) return;
    CHECK(k->last[0].kind == cl::HeadKnock::Kind::landing && k->last[0].amount == 700);
    CHECK(k->last[1].kind == cl::HeadKnock::Kind::blow && k->last[1].amount == 40);
    CHECK(k->last[1].way.y > 0.99f);  // it went to his left
  }
  CHECK(eyes[2] < held_eyes[2] && held_eyes[2] == held_eyes[0]);  // its own dip, and none
  CHECK(std::fabs(rolls[3]) > 1);                                 // its own kick...
  CHECK(std::fabs(held_rolls[3]) < 0.5f);                         // ...and none
}

TEST(a_crouch_glides_the_eye_and_a_step_run_ahead_glides_it_up) {
  // Snapshots 100 ms apart from 9000, the player standing at 0, then crouched from 9200.
  const int32_t heights[] = {26, 26, 12, 12};
  cl::Demo d;
  std::string error;
  CHECK(cl::open_demo(
      commanded(std::vector<std::vector<std::string>>(std::size(heights)),
                [&](cn::Q3PlayerState& me, size_t k) { me.view_height = heights[k]; }),
      d, error));
  std::vector<float> eyes;
  for (size_t k = 0; k < std::size(heights); k++) {
    CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
    eyes.push_back(d.state.eye.z);
  }
  // The crouch's snapshot still has the eye standing; it is down 100 ms on.
  CHECK(eyes == std::vector<float>({26, 26, 26, 12}));

  // Run ahead: a step of 16 at 9350 starts the eye 16 under and gives it back over 200 ms.
  gc::Q3PlayerState ahead{};
  ahead.client = 2;
  ahead.view_height = 12;
  ahead.command_time = 9350;
  ahead.event_sequence = 1;
  ahead.events[0] = gc::kQ3EvStep16;
  CHECK(cl::q3_hear_ahead(d, ahead) == 1);
  CHECK(std::fabs(cl::q3_eye_glide(d, 9350) + 16) < 1e-5f);
  CHECK(std::fabs(cl::q3_eye_glide(d, 9450) + 8) < 1e-5f);
  CHECK(cl::q3_eye_glide(d, 9550) == 0);
  // A step of 12 halfway through rises from the 8 left; heard again, it is not counted twice.
  ahead.command_time = 9450;
  ahead.event_sequence = 2;
  ahead.events[1] = gc::kQ3EvStep12;
  CHECK(cl::q3_hear_ahead(d, ahead) == 1 && cl::q3_hear_ahead(d, ahead) == 0);
  CHECK(std::fabs(cl::q3_eye_glide(d, 9450) + 20) < 1e-5f);
  // Standing up run ahead (12 to 26) starts the eye 14 under its new height for 100 ms.
  ahead.command_time = 9700;
  ahead.view_height = 26;
  CHECK(cl::q3_hear_ahead(d, ahead) == 0);
  CHECK(std::fabs(cl::q3_eye_glide(d, 9700) + 14) < 1e-5f);
  CHECK(std::fabs(cl::q3_eye_glide(d, 9750) + 7) < 1e-5f);
  CHECK(cl::q3_eye_glide(d, 9800) == 0);
}

TEST(a_word_the_client_game_does_not_know_is_told_and_its_own_quiet_ones_are_not) {
  cl::Demo d;
  std::string error;
  CHECK(cl::open_demo(commanded({{}, {"loaddefered", "clientLevelShot"}, {"frobnicate 3"}}), d,
                      error));
  const cl::DemoState& s = d.state;
  CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
  CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
  CHECK(s.prints.empty());
  CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
  CHECK(s.prints.size() == 1 && s.prints[0].level == 2 &&
        s.prints[0].text == "Unknown client game command: frobnicate\n");
}

TEST(a_vote_beeps_as_it_moves_and_the_players_own_teams_vote_is_shown) {
  cl::Demo d;
  std::string error;
  CHECK(cl::open_demo(commanded({{},
                                 {"cs 8 \"8900\"", "cs 9 \"g_gametype 0\""},
                                 {"cs 10 \"1\"", "cs 17 \"4\""},
                                 {"cs 12 \"9150\"", "cs 14 \"leader Cy\"", "cs 16 \"2\""},
                                 {"cs 8 \"\"", "cs 13 \"9200\""}}),
                      d, error));
  const cl::DemoState& s = d.state;
  const auto beeps = [&] {
    int n = 0;
    for (const cl::DemoSound& x : s.started)
      if (x.name != nullptr && std::string_view(x.name) == "player/talk.wav") ++n;
    return n;
  };
  CHECK(cl::next_frame(d, error) == cl::DemoRead::frame && beeps() == 0);
  CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
  CHECK_MSG(beeps() == 1, std::to_string(beeps()));  // called: the time; its words do not beep
  CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
  CHECK(beeps() == 1);  // a yes; blue's count is not this red player's
  CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
  CHECK(beeps() == 2);  // red's vote called, then its first yes
  const cl::Q3DemoView* view = cl::q3_demo_view(s);
  CHECK(view != nullptr && view->vote_since == 8900 && view->vote_yes == 1);
  CHECK(view->team_vote_since == 9150 && view->team_vote_text == "leader Cy");
  CHECK(view->team_vote_yes == 2 && view->team_vote_no == 0);
  CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
  CHECK(beeps() == 0);  // the vote over, and blue's called
  view = cl::q3_demo_view(s);
  CHECK(view != nullptr && view->vote_since == 0 && view->team_vote_since == 9150);
}

TEST(forced_figures_wear_the_team_figure_in_their_own_skins_and_come_off_again) {
  cl::Demo d;
  std::string error;
  CHECK(cl::open_demo(commanded({{"cs 548 \"n\\Bo\\t\\2\\model\\doom/blue\""}, {}, {}}), d, error));
  const cl::DemoState& s = d.state;
  CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
  CHECK(s.figures[4] == "doom" && s.skins[4] == "blue" && s.figures[2] == "keel");
  cl::q3_force_figures() = true;  // a team game: the team figure, each in his own skin
  CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
  CHECK(s.figures[4] == "sarge" && s.skins[4] == "blue");
  CHECK(s.figures[2] == "sarge" && s.skins[2].empty());
  CHECK(s.figure_keys[4].starts_with("sarge/blue|sarge/default|"));
  cl::q3_force_figures() = false;
  CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
  CHECK(s.figures[4] == "doom" && s.skins[4] == "blue" && s.figures[2] == "keel");
}

TEST(the_team_s_lines_are_counted_and_the_last_few_kept_for_the_box) {
  cl::Demo d;
  std::string error;
  std::vector<std::string> many;
  many.reserve(10);
  for (int i = 0; i < 10; ++i) many.push_back("tchat \"(Bo): " + std::to_string(i) + "\"");
  CHECK(cl::open_demo(commanded({{"tchat \"(Ann): left\"", "chat \"Cy: hi\""}, many}), d, error));
  CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
  const cl::Q3DemoView* view = cl::q3_demo_view(d.state);
  CHECK(view != nullptr && view->team_said == 1 && view->team_lines[0] == "(Ann): left");
  CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
  view = cl::q3_demo_view(d.state);
  CHECK(view != nullptr && view->team_said == 11);
  CHECK(view->team_lines[size_t(10 % cl::kQ3TeamSaidKept)] == "(Bo): 9");
  CHECK(view->team_lines[size_t(3 % cl::kQ3TeamSaidKept)] == "(Bo): 2");
}

TEST(the_mark_that_sets_a_speakers_name_off_is_never_shown) {
  cl::Demo d;
  std::string error;
  CHECK(cl::open_demo(commanded({{"chat \"\x19[Cy\x19]\x19: hi\"", "tchat \"(Ann\x19): left\""}}),
                      d, error));
  CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
  std::string said;
  for (const auto& p : d.state.prints) said += p.text;
  CHECK_MSG(said.find("[Cy]: hi\n(Ann): left\n") != std::string::npos, said);
}

TEST(the_team_mates_told_of_and_the_levels_places_are_read) {
  cl::Demo d;
  std::string error;
  CHECK(cl::open_demo(commanded({{"cs 609 \"Red Base\"", "tinfo 2  3 1 85 30 2 2  7 0 -5 0 9 0"},
                                 {"tinfo 3  4 1 50 50 3 0"}}),
                      d, error));
  CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
  const cl::Q3DemoView* view = cl::q3_demo_view(d.state);
  CHECK(view != nullptr && view->mates.size() == 2 && view->places.size() == 64);
  if (view == nullptr || view->mates.size() != 2 || view->places.size() != 64) return;
  CHECK(view->places[1] == "Red Base" && view->places[2].empty());
  CHECK(view->mates[0].client == 3 && view->mates[0].place == 1 && view->mates[0].health == 85);
  CHECK(view->mates[0].armour == 30 && view->mates[0].weapon == 2 && view->mates[0].powers == 2);
  CHECK(view->mates[1].client == 7 && view->mates[1].health == -5 && view->mates[1].weapon == 9);
  CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
  view = cl::q3_demo_view(d.state);
  // A line telling of three that holds one: the one it holds.
  CHECK(view != nullptr && view->mates.size() == 1 && view->mates[0].client == 4);
}
