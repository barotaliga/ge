// Tests: what the network builtins write (games/shooters_edge/server/messages.hpp and
// bi_message.cpp): each Write builtin's encoding in its destination's buffer, the signon only
// while loading and msg_entity's client, multicast carrying and clearing its buffer to the
// right recipients, sound's checks and recipients, stuffcmd's line buffering and the drop, the
// prints and their spectator copies, light styles, particles and ambient sounds, and a mod's named
// effects (particleeffectnum, pointparticles, trailparticles) and the classic kind each stands for.
//
// ge:summary Tests: the Write encodings, multicast, sound, stuffcmd, the prints and their copies
// ge:keywords test qc messages writebyte writecoord writeangle writestring multicast sound
// ge:keywords stuffcmd bprint sprint centerprint sv_specprint lightstyle particle ambientsound
// ge:keywords particleeffectnum pointparticles trailparticles qw_temp_entity
// ge:skill quakec shooter testing
#include <memory>
#include <string>
#include <vector>

#include "check.hpp"
#include "quakec/assembler.hpp"
#include "quakec/localized.hpp"
#include "shooters_edge/games/q1/server/catalogue.hpp"
#include "shooters_edge/server/messages.hpp"
#include "shooters_edge_qc_fixture.hpp"

using qcfix::ent;
using qcfix::Fixture;
namespace sv = shooters_edge::server;
namespace pg = ge::quakec;
namespace sh = ge::shooter;

namespace {

using Bytes = std::vector<uint8_t>;

Bytes encoded(sv::WriteKind k, float v, const char* text = "") {
  Bytes b;
  sv::encode(b, k, v, text);
  return b;
}

}  // namespace

TEST(each_value_is_encoded_little_endian) {
  CHECK(encoded(sv::WriteKind::byte_, 200) == Bytes{200});
  CHECK(encoded(sv::WriteKind::byte_, 300.7f) == Bytes{44});
  CHECK(encoded(sv::WriteKind::char_, -1) == Bytes{0xff});
  CHECK(encoded(sv::WriteKind::short_, -2) == (Bytes{0xfe, 0xff}));
  CHECK(encoded(sv::WriteKind::long_, 65536 + 2) == (Bytes{2, 0, 1, 0}));
  CHECK(encoded(sv::WriteKind::coord, 1.5f) == (Bytes{12, 0}));
  CHECK(encoded(sv::WriteKind::coord, -0.1f) == (Bytes{0, 0}));  // truncated toward zero
  CHECK(encoded(sv::WriteKind::angle, 90) == Bytes{64});
  CHECK(encoded(sv::WriteKind::angle, 359) == Bytes{255});
  CHECK(encoded(sv::WriteKind::string, 0, "hi") == (Bytes{'h', 'i', 0}));
  CHECK(encoded(sv::WriteKind::entity, 300) == (Bytes{44, 1}));
}

TEST(the_write_builtins_fill_their_destinations) {
  Fixture fx;
  const int p = fx.join(0, "one");
  fx.call(52, {0, 7});
  fx.call(53, {2, -3});
  fx.call(54, {2, 513});
  fx.call(55, {2, 1});
  fx.call(56, {2, 2});
  fx.call(57, {2, 180});
  fx.call(58, {2, "ok"});
  fx.call(59, {2, ent(p)});
  CHECK(fx.s->out.unreliable == Bytes{7});
  CHECK(fx.s->out.all == (Bytes{0xfd, 1, 2, 1, 0, 0, 0, 16, 0, 128, 'o', 'k', 0, 1, 0}));
  // One client: the one in msg_entity.
  pg::set_global_int(fx.vm(), pg::kGMsgEntity, pg::entity_value(fx.vm(), p));
  fx.s->sv.g.self = 0;
  fx.call(52, {1, 9});
  CHECK(fx.s->out.one[0] == Bytes{9});
  // The signon only while the map loads; a bad destination faults.
  fx.call(52, {3, 1});
  CHECK(fx.fault);
  fx.s->loading = true;
  fx.call(52, {3, 1});
  CHECK(!fx.fault && fx.s->out.init.size() == 1);
  fx.call(52, {9, 1});
  CHECK(fx.fault);
}

TEST(multicast_sends_its_buffer_and_clears_it) {
  Fixture fx;
  fx.join(0, "one");
  fx.join(1, "two");
  fx.call(52, {4, 3});
  fx.call(56, {4, 10});
  fx.call(82, {sh::Vec3f{0, 0, 24}, 1});
  const auto ev = fx.events(sv::EventKind::multicast);
  CHECK(ev.size() == 1);
  CHECK(ev.size() == 1 && ev[0]->bytes == (Bytes{3, 80, 0}));
  CHECK(ev.size() == 1 && ev[0]->to == 3u && !ev[0]->reliable);
  CHECK(fx.s->out.multicast.empty());
  fx.call(82, {sh::Vec3f{0, 0, 0}, 4});  // reliable PHS
  CHECK(fx.events(sv::EventKind::multicast).back()->reliable);
  fx.call(82, {sh::Vec3f{0, 0, 0}, 6});
  CHECK(fx.fault);
}

TEST(sound_checks_its_arguments_and_reaches_who_hears) {
  Fixture fx;
  const int p = fx.join(0, "one");
  fx.join(1, "two");
  fx.call(8, {ent(p), 1, "weapons/rocket.wav", 1, 1});
  auto ev = fx.events(sv::EventKind::sound);
  CHECK(ev.size() == 1);
  CHECK(ev.size() == 1 && ev[0]->values[0] == 255.0f && ev[0]->level == 1 && ev[0]->ent == p);
  CHECK(ev.size() == 1 && ev[0]->to == 3u);  // no sets yet: everyone in every set
  fx.call(8, {ent(p), 9, "weapons/rocket.wav", 1, 1});
  ev = fx.events(sv::EventKind::sound);
  CHECK(ev.back()->reliable && ev.back()->level == 1);
  fx.call(8, {ent(p), 1, "weapons/rocket.wav", 2, 1});
  CHECK(fx.fault);
  fx.call(8, {ent(p), 1, "weapons/rocket.wav", 1, 5});
  CHECK(fx.fault);
  fx.call(8, {ent(p), 16, "weapons/rocket.wav", 1, 1});
  CHECK(fx.fault);
  const size_t before = fx.events(sv::EventKind::sound).size();
  fx.call(8, {ent(p), 1, "never/precached.wav", 1, 1});
  CHECK(!fx.fault && fx.events(sv::EventKind::sound).size() == before);
  CHECK(fx.s->console.back() == "no precache: never/precached.wav");
}

TEST(the_hearing_set_limits_a_sound_when_the_map_has_one) {
  Fixture fx;
  fx.join(0, "near");
  fx.join(1, "far");
  // A map whose hearing set holds nothing: only clients within 1024 of the sound hear it.
  fx.s->vis = [](void*, sh::Vec3f, sh::Vec3f, bool) { return false; };
  fx.call(8, {ent(1), 1, "weapons/rocket.wav", 1, 1});
  const auto ev = fx.events(sv::EventKind::sound);
  CHECK(ev.size() == 1 && (ev[0]->to & 1u) != 0);
}

TEST(stuffcmd_buffers_to_a_newline_and_disconnect_drops) {
  Fixture fx;
  const int p = fx.join(0, "one");
  fx.call(21, {ent(p), "bind x "});
  CHECK(fx.events(sv::EventKind::stuffcmd).empty());
  fx.call(21, {ent(p), "\"say hi\"\n"});
  const auto ev = fx.events(sv::EventKind::stuffcmd);
  CHECK(ev.size() == 1 && ev[0]->text == "bind x \"say hi\"\n" && ev[0]->to == 1u);
  fx.call(21, {ent(40), "x\n"});
  CHECK(fx.fault);
  fx.call(21, {ent(p), std::string(300, 'a')});
  CHECK(fx.fault);
  fx.s->clients[0].stuff.clear();
  fx.call(21, {ent(p), "disconnect\n"});
  CHECK(fx.events(sv::EventKind::drop).size() == 1);
  sv::qc_frame(*fx.s, nullptr, 0);
  CHECK(!fx.s->clients[0].active);
}

TEST(the_prints_and_their_spectator_copies) {
  Fixture fx;
  const int p = fx.join(0, "player");
  const int spec = fx.join(1, "watcher", true);
  fx.call(23, {2, "all ", "of ", "you\n"});
  auto ev = fx.events(sv::EventKind::print);
  CHECK(ev.back()->text == "all of you\n" && ev.back()->level == 2 && ev.back()->to == 3u);
  CHECK(ev.back()->everyone);
  fx.call(24, {ent(p), 1, "just ", "you\n"});
  ev = fx.events(sv::EventKind::print);
  CHECK(ev.back()->text == "just you\n" && ev.back()->to == 1u && !ev.back()->everyone);
  fx.call(24, {ent(0), 1, "nobody\n"});
  CHECK(fx.s->console.back() == "tried to sprint to a non-client");
  fx.call(25, {"to the ", "console"});
  CHECK(fx.s->console.back() == "to the console");
  fx.call(73, {ent(p), "centre"});
  CHECK(fx.events(sv::EventKind::centerprint).back()->to == 1u);
  // The test mod has no trackent field: no copies whatever is set.
  CHECK(fx.field("trackent") < 0);
  sv::server_command(*fx.s, "sv_specprint 3");
  sv::set_user_info(*fx.s, spec - 1, "sp", "3");
  fx.call(73, {ent(p), "centre"});
  CHECK(fx.events(sv::EventKind::centerprint).back()->to == 1u);
}

// A line told to everyone in pieces is one line on the server's console; one player's own print
// and what players say are not the console's.
TEST(what_everyone_is_told_is_whole_lines_on_the_servers_console) {
  std::string part;
  std::vector<std::string> out;
  sv::NetEvent ev;
  ev.everyone = true;
  ev.level = 1;
  for (const char* piece : {"ann", " was gibbed by ", "bob's rocket\nbob"}) {
    ev.text = piece;
    sv::console_told(part, ev, out);
  }
  CHECK(out.size() == 1 && part == "bob");
  CHECK(out[0] == std::string("ann was gibbed by bob's rocket") + sv::kToldMark);
  ev.text = " left the game\n\n";
  sv::console_told(part, ev, out);
  CHECK(out.size() == 2 && part.empty() && out[1].starts_with("bob left the game"));
  ev.level = 3;  // chat
  sv::console_told(part, ev, out);
  ev.level = 1;
  ev.everyone = false;
  ev.to = 1;
  sv::console_told(part, ev, out);
  CHECK(out.size() == 2);
}

// A release that prints keys: the server puts in the words (and each argument's) before a print,
// a centre print or a written string leaves it; a key it lacks goes out as written.
TEST(a_programs_keys_leave_the_server_as_their_words) {
  Fixture fx;
  const int p = fx.join(0, "player");
  auto words = std::make_shared<pg::LocalizedText>();
  pg::read_localized(
      "qc_got_item = \"You got the {}\\n\"\nqc_nailgun = \"Nailgun\"\n"
      "map_skill_normal = \"This hall selects NORMAL skill\"\nqc_finale_e1 = \"The end\"\n",
      *words);
  fx.s->opt.localized = words;
  fx.call(24, {ent(p), 1, "$qc_got_item", "$qc_nailgun"});
  CHECK(fx.events(sv::EventKind::print).back()->text == "You got the Nailgun\n");
  fx.call(23, {2, "$qc_missing"});
  CHECK(fx.events(sv::EventKind::print).back()->text == "$qc_missing");
  fx.call(73, {ent(p), "$map_skill_normal"});
  CHECK(fx.events(sv::EventKind::centerprint).back()->text == "This hall selects NORMAL skill");
  fx.call(58, {2, "$qc_finale_e1"});
  CHECK(fx.s->out.all == (Bytes{'T', 'h', 'e', ' ', 'e', 'n', 'd', 0}));
}

// The re-release's program (a `$qc_` key among its strings) gets its own builtins: its numbers
// 79..92 over the multiplayer and extension ones, and the slots its names bind to.
TEST(the_rereleases_program_gets_its_own_builtins) {
  pg::Progs mod;
  std::string error;
  CHECK_MSG(sv::build_test_mod(mod, error), error);
  CHECK(!sv::rerelease_program(mod));
  const Fixture plain(sv::kArenaEntities, {}, &mod);
  CHECK(std::string(plain.s->q.vm.builtins[90].name) == "tracebox");
  const std::string key = "$qc_got_item";
  mod.strings.insert(mod.strings.end(), key.begin(), key.end());
  mod.strings.push_back(0);
  CHECK(sv::rerelease_program(mod));
  Fixture fx(sv::kArenaEntities, {}, &mod);
  CHECK(std::string(fx.s->q.vm.builtins[90].name) == "centerprint");
  CHECK(std::string(fx.s->q.vm.builtins[92].name) == "sprint");
  CHECK(std::string(fx.s->q.vm.builtins[sv::kRereleaseOnly].name) == "CheckPlayerEXFlags");
  const int p = fx.join(0, "player");
  fx.call(92, {ent(p), 1, "$qc_got_item", " and more"});
  CHECK(fx.events(sv::EventKind::print).back()->text == "$qc_got_item and more");
  fx.call(79, {});
  CHECK(!fx.fault && fx.rf == 0);
  // The debug drawing (81..89) draws nothing and returns 0, whatever it is handed.
  const size_t events = fx.s->out.events.size();
  for (int n = 81; n <= 89; n++) {
    CHECK_MSG(std::string(fx.s->q.vm.builtins[static_cast<size_t>(n)].name).rfind("draw_", 0) == 0,
              "builtin #" + std::to_string(n) + " is " +
                  fx.s->q.vm.builtins[static_cast<size_t>(n)].name);
    fx.call(n, {});
    CHECK_MSG(!fx.fault && fx.rf == 0, "builtin #" + std::to_string(n));
  }
  CHECK(fx.s->out.events.size() == events);
}

TEST(a_spectator_tracking_a_player_gets_the_copies_both_ask_for) {
  pg::Progs mod;
  {
    pg::Assembler a;
    a.field("trackent", pg::kTypeEntity);
    std::string error;
    CHECK_MSG(a.build(mod, error), error);
  }
  Fixture fx("{ \"classname\" \"worldspawn\" }", {}, &mod);
  CHECK_MSG(fx.loaded, fx.error);
  const int p = fx.join(0, "player");
  const int spec = fx.join(1, "watcher", true);
  *pg::entity_field(fx.vm(), spec, fx.field("trackent")) =
      static_cast<uint32_t>(pg::entity_value(fx.vm(), p));
  fx.call(73, {ent(p), "centre"});
  CHECK(fx.events(sv::EventKind::centerprint).back()->to == 1u);  // the server does not ask
  sv::server_command(*fx.s, "sv_specprint 1");
  fx.call(73, {ent(p), "centre"});
  CHECK(fx.events(sv::EventKind::centerprint).back()->to == 1u);  // nor does he
  sv::set_user_info(*fx.s, spec - 1, "sp", "1");
  fx.call(73, {ent(p), "centre"});
  CHECK(fx.events(sv::EventKind::centerprint).back()->to == 3u);
  fx.call(24, {ent(p), 1, "sprint\n"});
  CHECK(fx.events(sv::EventKind::print).back()->to == 1u);  // bit 2 is off on the server
  sv::server_command(*fx.s, "sv_specprint 3");
  sv::set_user_info(*fx.s, spec - 1, "sp", "3");
  fx.call(24, {ent(p), 1, "sprint\n"});
  CHECK(fx.events(sv::EventKind::print).back()->to == 3u);
}

TEST(light_styles_particles_and_ambient_sounds) {
  Fixture fx;
  fx.join(0, "one");
  CHECK(fx.s->lightstyles[0] == "m");  // the test mod's worldspawn
  fx.call(35, {5, "abcz"});
  CHECK(fx.s->lightstyles[5] == "abcz");
  CHECK(fx.events(sv::EventKind::lightstyle).size() == 1);
  fx.call(35, {64, "a"});
  CHECK(fx.fault);
  fx.call(48, {sh::Vec3f{1, 2, 3}, sh::Vec3f{0, 0, 1}, 0, 255});
  CHECK(fx.events(sv::EventKind::particle).back()->text == "explosion");
  fx.call(48, {sh::Vec3f{1, 2, 3}, sh::Vec3f{0, 0, 1}, 73, 20});
  CHECK(fx.events(sv::EventKind::particle).back()->text == "blood");
  fx.call(48, {sh::Vec3f{1, 2, 3}, sh::Vec3f{0, 0, 1}, 12, 20});
  const auto burst = fx.events(sv::EventKind::particle).back();  // any other colour: a burst
  CHECK(burst->text == "particle" && burst->values[0] == 12.0f && burst->values[1] == 20.0f);
  fx.call(74, {sh::Vec3f{0, 0, 0}, "weapons/explode.wav", 0.5f, 1});
  const auto amb = fx.events(sv::EventKind::ambient);
  CHECK(amb.size() == 1 && amb[0]->values[0] == 127.0f && amb[0]->values[1] == 64.0f);
}

TEST(a_mods_named_effects_go_out_by_their_names) {
  Fixture fx;
  fx.join(0, "one");
  fx.call(335, {"spark_fountain"});
  CHECK(fx.rf == 1.0f);
  fx.call(335, {"TE_GUNSHOT"});
  CHECK(fx.rf == 2.0f);
  fx.call(335, {"spark_fountain"});
  CHECK(fx.rf == 1.0f);  // the same name, the same number
  fx.call(335, {""});
  CHECK(fx.rf == 0.0f);
  fx.call(337, {1, sh::Vec3f{1, 2, 3}, sh::Vec3f{0, 0, 1}, 5});
  const auto point = fx.events(sv::EventKind::point_effect);
  CHECK(point.size() == 1);
  CHECK(!point.empty() && point[0]->text == "spark_fountain" && point[0]->values[2] == 1.0f &&
        point[0]->values[3] == 5.0f && point[0]->origin.z == 3.0f && (point[0]->to & 1u) != 0);
  fx.call(336, {ent(1), 2, sh::Vec3f{0, 0, 0}, sh::Vec3f{64, 0, 0}});
  const auto trail = fx.events(sv::EventKind::trail_effect);
  CHECK(trail.size() == 1);
  CHECK(!trail.empty() && trail[0]->text == "TE_GUNSHOT" && trail[0]->ent == 1 &&
        trail[0]->values[0] == 64.0f);
  fx.call(337, {0, sh::Vec3f{1, 2, 3}, sh::Vec3f{0, 0, 1}, 1});  // no effect: nothing sent
  fx.call(337, {9, sh::Vec3f{1, 2, 3}, sh::Vec3f{0, 0, 1}, 1});  // never given out
  CHECK(fx.events(sv::EventKind::point_effect).size() == 1 && !fx.fault);
}

TEST(a_named_effect_of_a_classic_name_is_its_classic_temporary_entity) {
  uint8_t kind = 99;
  CHECK(sv::qw_temp_entity("TE_GUNSHOT", kind) && kind == 2);
  CHECK(sv::qw_temp_entity("explosion", kind) && kind == 3);
  CHECK(sv::qw_temp_entity("Lava", kind) && kind == 10);
  CHECK(sv::qw_temp_entity("te_blood", kind) && kind == 12);
  CHECK(!sv::qw_temp_entity("spark_fountain", kind));
  CHECK(!sv::qw_temp_entity("te_", kind));
}

TEST(clear_frame_keeps_the_reliable_streams) {
  Fixture fx;
  fx.call(52, {0, 1});
  fx.call(52, {2, 1});
  fx.call(23, {1, "x"});
  sv::clear_frame(fx.s->out);
  CHECK(fx.s->out.unreliable.empty() && fx.s->out.events.empty());
  CHECK(fx.s->out.all.size() == 1);
  CHECK(fx.s->out.events_total == 1);
}
