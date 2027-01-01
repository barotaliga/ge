// Tests: recording a multiplayer game with its voices
// (games/shooters_edge/games/q1/net/qw_record.hpp) over engine/net's simulated network: the voice
// messages round trip; four scripted clients on two teams talk in turn on a server that relays
// voice by team; one client records in the voice format
// (`.qwdv`) and another plainly, the server records the multiview voice format (`.mvdv`); then
// each recording is read back by the demo reader (client/demos/demo.hpp) to its end: the client's
// holds its own voice and its team-mate's and nobody else's, the plain one holds none, the server's
// holds every talker's, and a second session records the same bytes. Packed as they go, the three
// recordings unpack to the plain ones' bytes and play the same; a recording plays out of every
// archive (gzip, zstd, xz, tar.gz, zip, 7z), a readme beside it in the archive ignored.
//
// ge:summary Tests: client and multiview recordings with voice, by team, read back to the end
// ge:keywords test record recorder voice qwdv mvdv team-voice client-recording multiview
// ge:keywords voice-relay demo-reader packed zstd archive 7z zip tar-gz qwdz mvdz
// ge:skill net shooter testing
#include <bit>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "audio/synth.hpp"
#include "check.hpp"
#include "console/console.hpp"
#include "net/conditions.hpp"
#include "net/sim_network.hpp"
#include "quakec/file.hpp"
#include "quakec/layout.hpp"
#include "quakec/vm.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/demo_voice.hpp"
#include "shooters_edge/client/demos/record_cvars.hpp"
#include "shooters_edge/games/q1/net/qw_client.hpp"
#include "shooters_edge/games/q1/net/qw_mv_state.hpp"
#include "shooters_edge/games/q1/net/qw_record.hpp"
#include "shooters_edge/games/q1/net/qw_server.hpp"
#include "shooters_edge/games/q1/server/mod_match.hpp"
#include "shooters_edge/games/q1/server/test_mod.hpp"
#include "vfs/lzma.hpp"
#include "vfs/tar.hpp"
#include "vfs/unpack.hpp"
#include "vfs/zip.hpp"
#include "vfs/zstd.hpp"

namespace cn = shooters_edge::net;
namespace cl = shooters_edge::client;
namespace gn = ge::net;
namespace sv = shooters_edge::server;

namespace {

constexpr int kClients = 4;
constexpr int kTicks = 1300;  // 13 ms each: about 17 s

// Client i (seed i + 1) talks for 150 ticks from tick 300 * (i + 1); the last one never.
bool talk(int tick, int seed) {
  return seed < kClients && tick >= 300 * seed && tick < 300 * seed + 150;
}

struct Session {
  ge::quakec::Progs progs;
  std::unique_ptr<sv::QcServer> qc;
  sv::RulesRunner rules;  // over `qc`
  gn::SimNetwork net;
  gn::Transport st, ct[kClients];
  cn::QwServer server;
  cn::QwClientEnd c[kClients];
  cn::ClientRecorder voiced, plain;  // client 0's (voice format) and client 1's (plain)
  cn::ClientRecorder oldest;         // client 2's in a wide level, where it asks no extensions
  cn::MultiviewRecorder mvd;
  int64_t now = 0;
  bool packed = false;    // every recorder packs as it goes
  bool teamplay = false;  // a team game: the server's recording keeps the team's lines
  bool wide = false;      // a level of 600 models, player 1 drawn as 300, thing 700 as 599

  void widen() {
    while (qc->models.size() < 600)
      qc->models.push_back("progs/thing" + std::to_string(qc->models.size()) + ".mdl");
    for (int e = qc->sv.num_edicts; e < 700; e++) qc->sv.edicts[static_cast<size_t>(e)].free = true;
    qc->sv.num_edicts = 701;
    ge::shooter::Edict& thing = qc->sv.edicts[700];
    thing.free = false;
    // Its fields set as a program sets them, inside a call.
    ge::quakec::Vm& vm = qc->q.vm;
    shooters_edge::sim::enter_qc(qc->q, qc->sv);
    *ge::quakec::entity_field(vm, 700, ge::quakec::kFModelindex) = std::bit_cast<uint32_t>(599.0f);
    *ge::quakec::entity_field(vm, 700, ge::quakec::kFModel) =
        static_cast<uint32_t>(ge::quakec::engine_string(vm, "progs/thing599.mdl"));
    shooters_edge::sim::leave_qc(qc->q);
    sv::StaticEntity torch;
    torch.modelindex = 400;
    torch.origin = {8, 16, 24};
    qc->statics.push_back(torch);
  }

  bool run() {
    std::string error;
    if (!sv::build_test_mod(progs, error)) return false;
    sv::QcServerOptions so;
    so.loop.max_edicts = 1024;
    qc = sv::make_qc_server(progs, so, error);
    if (!qc) return false;
    if (teamplay) qc->cvars.set("teamplay", "1", ge::console::Source::code);
    sv::MapSpec map;
    map.name = "arena";
    map.models = sv::arena_models();
    map.entities = sv::kArenaEntities;
    if (!sv::load_map(*qc, map, error)) return false;
    if (wide) widen();
    gn::LinkConditions lan;
    gn::conditions_preset("lan", lan);
    net = gn::make_sim_network(1, lan);
    gn::open_sim_transport(st, net, gn::sim_address(0, cn::kPortServer));
    cn::ServerConfig cfg;
    cfg.voice = true;
    rules = sv::qc_runner_over(*qc);
    if (!cn::qw_start(server, rules, st, cfg, error)) return false;
    cn::mvd_start(mvd, !wide, packed ? cl::kDefaultPackLevel : 0);
    mvd.stream = wide;  // its signon cut into records a relay takes
    server.mvd = &mvd;
    for (int i = 0; i < kClients; i++) {
      gn::open_sim_transport(ct[i], net,
                             gn::sim_address(static_cast<uint32_t>(i + 1), cn::kPortClient));
      cn::ClientConfig cc;
      cc.name = "p" + std::to_string(i);
      cc.team = i < 2 ? "red" : "blue";
      cc.qport = static_cast<uint16_t>(100 + i);
      cc.seed = i + 1;
      cc.voice = true;
      cc.talk = &talk;
      if (wide && i == 2) cc.mode = cn::ClientExtMode::none;
      cn::client_start(c[i], ct[i], gn::sim_address(0, cn::kPortServer), cc, 0);
    }
    cn::record_start(voiced, true, packed ? cl::kDefaultPackLevel : 0);
    cn::record_start(plain, false, packed ? cl::kDefaultPackLevel : 0);
    c[0].record = &voiced;
    c[1].record = &plain;
    if (wide) {
      cn::record_start(oldest, false, 0);
      c[2].record = &oldest;
    }
    for (int f = 0; f < kTicks; f++) {
      now += 13000;
      gn::sim_advance(net, now);
      if (wide) qc->sv.edicts[1].modelindex = 300;
      cn::qw_frame(server, now);
      for (cn::QwClientEnd& k : c) cn::client_tick(k, now);
    }
    cn::mvd_stop(mvd);
    cn::record_stop(voiced);
    cn::record_stop(plain);
    if (wide) cn::record_stop(oldest);
    return true;
  }
};

struct Read {
  cl::DemoFormat format = cl::DemoFormat::single;
  bool voice_format = false;
  int64_t frames = 0, voice_messages = 0;
  std::set<int> talkers;
  int most_players = 0;
  std::string error;
  bool ended = false;
};

Read read_back(std::vector<uint8_t> bytes) {
  Read r;
  cl::Demo d;
  if (!cl::open_demo(std::move(bytes), d, r.error)) return r;
  r.format = d.state.format;
  r.voice_format = d.state.voice_format;
  for (;;) {
    const cl::DemoRead st = cl::next_frame(d, r.error);
    if (st == cl::DemoRead::error) return r;
    if (st == cl::DemoRead::end) break;
    r.frames++;
    for (const cl::DemoVoice& v : d.state.voice) {
      r.voice_messages++;
      r.talkers.insert(v.sender);
    }
    int players = 0;
    for (const cl::DemoEntity& p : d.state.players) players += p.present ? 1 : 0;
    r.most_players = std::max(r.most_players, players);
  }
  r.ended = true;
  return r;
}

}  // namespace

TEST(voice_messages_round_trip) {
  cn::SvcMsg v;
  v.id = cn::svc::voice;
  v.ints = {5, cl::kVoiceOpus << 4 | 3, 200};
  v.data = {3, 0, 'a', 'b', 'c'};
  uint8_t buf[64];
  gn::Writer w = gn::make_writer(buf, sizeof buf);
  CHECK(cn::write_svc(w, v, cn::WireCtx{}));
  gn::Reader r = gn::make_reader(buf, w.size);
  cn::SvcMsg back;
  std::string error;
  CHECK_MSG(cn::read_svc(r, back, cn::WireCtx{}, error), error);
  CHECK(back.ints == v.ints && back.data == v.data);
  cn::ClcMsg u;
  u.id = cn::clc::voice;
  u.gen = 0x21;
  u.seq = 7;
  u.data = {1, 0, 9};
  w = gn::make_writer(buf, sizeof buf);
  CHECK(cn::write_clc(w, u));
  r = gn::make_reader(buf, w.size);
  cn::ClcMsg uback;
  CHECK_MSG(cn::read_clc(r, uback, error), error);
  CHECK(uback.gen == 0x21 && uback.seq == 7 && uback.data == u.data);
  // The demo reader's view of the same message, its frames split.
  gn::Writer w2 = gn::make_writer(buf, sizeof buf);
  cn::write_svc(w2, v, cn::WireCtx{});
  cl::DemoMsg dm{std::span<const uint8_t>(buf + 1, w2.size - 1)};
  cl::DemoVoice dv;
  CHECK(cl::read_voice(dm, dv));
  std::vector<std::span<const uint8_t>> frames;
  CHECK(cl::voice_frames(dv, frames));
  CHECK(dv.sender == 5 && dv.seq == 200 && frames.size() == 1 && frames[0].size() == 3);
}

TEST(a_team_session_records_its_voices_in_the_voice_formats) {
  auto owned = std::make_unique<Session>();
  Session& s = *owned;
  CHECK(s.run());
  int slot[kClients];
  for (int i = 0; i < kClients; i++) {
    CHECK_MSG(s.c[i].stage == cn::ClientStage::active,
              "client " + std::to_string(i) + " " + cn::client_stage_name(s.c[i].stage));
    slot[i] = s.c[i].playernum;
  }
  // The relay: each team hears its own, never the other.
  CHECK(s.server.counts.voice_in > 0 && s.server.counts.voice_refused == 0);
  CHECK(s.c[0].voice_sent > 0 && s.c[2].voice_sent > 0 && s.c[3].voice_sent == 0);
  CHECK(s.c[0].voice_heard[slot[1]] > 0 && s.c[1].voice_heard[slot[0]] > 0);
  CHECK(s.c[0].voice_heard[slot[2]] == 0 && s.c[2].voice_heard[slot[0]] == 0);
  CHECK(s.c[3].voice_heard[slot[2]] > 0);
  CHECK(s.c[0].voice_heard[slot[0]] == 0);  // nobody gets his own back

  // Client 0's `.qwdv`: its own voice and its team-mate's.
  const Read q = read_back(s.voiced.bytes);
  CHECK_MSG(q.ended, q.error);
  CHECK(q.format == cl::DemoFormat::client && q.voice_format);
  CHECK(q.frames > 500);
  CHECK(q.talkers == (std::set<int>{slot[0], slot[1]}));
  CHECK(s.voiced.own_messages > 0 && s.voiced.voice_messages > 0);
  // Client 1's plain recording: no voice, no header, every frame still read.
  const Read p = read_back(s.plain.bytes);
  CHECK_MSG(p.ended, p.error);
  CHECK(p.format == cl::DemoFormat::client && !p.voice_format);
  CHECK(p.voice_messages == 0 && s.plain.stripped > 0);
  // The server's `.mvdv`: every talker, every player seen.
  const Read m = read_back(s.mvd.bytes);
  CHECK_MSG(m.ended, m.error);
  CHECK(m.format == cl::DemoFormat::multiview && m.voice_format);
  CHECK(m.talkers == (std::set<int>{slot[0], slot[1], slot[2]}));
  CHECK(m.most_players == kClients);
  CHECK(m.voice_messages == s.mvd.voice_messages);
  CHECK(m.frames > 1000);

  // The recording's voice decodes: every frame fed to its talker's stream.
  cl::Demo d;
  std::string error;
  CHECK(cl::open_demo(s.mvd.bytes, d, error));
  ge::audio::Synth synth(1);
  cl::DemoVoices voices(synth);
  while (cl::next_frame(d, error) == cl::DemoRead::frame)
    for (const cl::DemoVoice& v : d.state.voice) voices.play(v);
  CHECK(voices.stats().bad == 0);
  CHECK(voices.stats().frames == s.c[0].voice_sent + s.c[1].voice_sent + s.c[2].voice_sent);
}

TEST(a_session_records_the_same_bytes_twice) {
  auto a = std::make_unique<Session>();
  auto b = std::make_unique<Session>();
  CHECK(a->run() && b->run());
  CHECK(a->voiced.bytes == b->voiced.bytes);
  CHECK(a->mvd.bytes == b->mvd.bytes);
}

// The level's wide numbers as a viewer of `bytes` holds them at the end.
void check_wide(const std::vector<uint8_t>& bytes, const char* what) {
  cl::Demo d;
  std::string error;
  CHECK_MSG(cl::open_demo(bytes, d, error), std::string(what) + ": " + error);
  cl::DemoRead read = cl::DemoRead::frame;
  bool drawn = false, thing = false;
  while ((read = cl::next_frame(d, error)) == cl::DemoRead::frame) {
    for (const cl::DemoEntity& p : d.state.players) drawn |= p.present && p.model == 300;
    const std::vector<cl::DemoEntity>& ents = d.state.entities;
    thing |= ents.size() > 700 && ents[700].present && ents[700].model == 599;
  }
  CHECK_MSG(read == cl::DemoRead::end, std::string(what) + ": " + error);
  CHECK_MSG(d.state.models.size() == 600 && d.state.models[599] == "progs/thing599.mdl", what);
  CHECK_MSG(!d.state.statics.empty() && d.state.statics.back().model == 400, what);
  CHECK_MSG(drawn, what);
  CHECK_MSG(thing, what);
}

TEST(a_level_of_more_than_256_models_is_recorded_and_relayed_whole) {
  auto s = std::make_unique<Session>();
  s->wide = true;
  CHECK(s->run());
  check_wide(s->mvd.bytes, "the server's recording");
  check_wide(s->plain.bytes, "a client's recording");
  // A client who asks no extensions plays the same level: the first 255 names, and nothing sent
  // to it by a number it has no name for.
  CHECK(s->c[2].stage == cn::ClientStage::active);
  cl::Demo d;
  std::string error;
  CHECK_MSG(cl::open_demo(s->oldest.bytes, d, error), error);
  cl::DemoRead read;
  int64_t frames = 0;
  int most = 0;
  while ((read = cl::next_frame(d, error)) == cl::DemoRead::frame) {
    frames++;
    for (const std::vector<cl::DemoEntity>* list :
         {&d.state.players, &d.state.entities, &d.state.statics})
      for (const cl::DemoEntity& e : *list) most = std::max(most, e.model);
  }
  CHECK_MSG(read == cl::DemoRead::end && frames > 500, error);
  CHECK_MSG(d.state.models.size() == 256 && most < 256, std::to_string(most));
  // A viewer who joins the broadcast late: the kept match written out as his catch-up.
  cn::MvState kept;
  std::span<const uint8_t> rest(s->mvd.bytes);
  cn::MvRecord rec;
  while (cn::mv_record(rest, rec) == cn::MvSplit::ok) {
    if (rec.size > 0 && rest[rec.body] == cn::svc::disconnect) break;  // the match's end
    CHECK_MSG(cn::mv_apply(kept, rest.first(rec.whole)), kept.why);
    rest = rest.subspan(rec.whole);
  }
  CHECK_MSG(!kept.broken, kept.why);
  CHECK(kept.players[0].model == 300 && kept.players[0].skin < 128);
  check_wide(cn::mv_catch_up(kept), "a late viewer's catch-up");
}

TEST(a_packed_session_unpacks_to_the_plain_bytes_and_plays) {
  auto a = std::make_unique<Session>();
  auto b = std::make_unique<Session>();
  b->packed = true;
  CHECK(a->run() && b->run());
  const std::pair<const std::vector<uint8_t>*, const std::vector<uint8_t>*> pairs[] = {
      {&a->voiced.bytes, &b->voiced.bytes},
      {&a->plain.bytes, &b->plain.bytes},
      {&a->mvd.bytes, &b->mvd.bytes}};
  for (const auto& [plain, packed] : pairs) {
    CHECK(ge::vfs::is_zstd(*packed));
    CHECK_MSG(packed->size() * 2 < plain->size(),
              std::to_string(packed->size()) + " of " + std::to_string(plain->size()));
    std::vector<uint8_t> back;
    bool cut = true;
    std::string error;
    CHECK_MSG(ge::vfs::zstd_unpack(*packed, back, cut, error), error);
    CHECK(!cut);
    CHECK(back == *plain);
    const Read r = read_back(*packed), want = read_back(*plain);
    CHECK_MSG(r.ended, r.error);
    CHECK(r.format == want.format && r.voice_format == want.voice_format);
    CHECK(r.frames == want.frames && r.voice_messages == want.voice_messages);
  }
  CHECK(b->mvd.plain == static_cast<int64_t>(a->mvd.bytes.size()));
}

TEST(a_recording_plays_out_of_every_archive) {
  auto a = std::make_unique<Session>();
  CHECK(a->run());
  const std::vector<uint8_t>& mvdv = a->mvd.bytes;
  const Read want = read_back(mvdv);
  const auto tar =
      ge::vfs::write_tar({{"notes.txt", {'h', 'i'}}, {"shot.png", {1}}, {"match.mvdv", mvdv}});
  const std::vector<std::vector<uint8_t>> files = {
      ge::vfs::write_gzip(mvdv, "match.mvdv"),
      ge::vfs::zstd_pack(mvdv),
      ge::vfs::xz_pack(mvdv, 6),
      ge::vfs::write_gzip(tar),
      ge::vfs::write_stored_zip({{"readme.txt", {'x'}}, {"demos/MATCH.MVDV", mvdv}}),
      ge::vfs::write_7z("match.mvdv", mvdv),
  };
  for (const auto& f : files) {
    const Read r = read_back(f);
    CHECK_MSG(r.ended, r.error);
    CHECK(r.frames == want.frames && r.voice_messages == want.voice_messages);
  }
  cl::Demo d;
  std::string error;
  CHECK(cl::open_demo(ge::vfs::write_gzip(tar), d, error));
  CHECK(d.inner_name == "match.mvdv");
  CHECK((d.layers == std::vector{ge::vfs::Wrapping::gzip, ge::vfs::Wrapping::tar}));
  // Two recordings in one archive: refused, naming them.
  const auto two = ge::vfs::write_7z("a.mvd", mvdv);
  const auto both = ge::vfs::write_tar({{"a.mvdv", mvdv}, {"b.qwdvz", mvdv}});
  CHECK(cl::open_demo(two, d, error));
  CHECK(!cl::open_demo(both, d, error));
  CHECK_MSG(error.find("a.mvdv, b.qwdvz") != std::string::npos, error);
}

TEST(the_demo_pack_cvars_default_to_packed) {
  ge::console::Console con;
  cl::RecordSettings rs;
  cl::bind_record_cvars(con, rs);
  CHECK(cl::record_pack_level(rs) == cl::kDefaultPackLevel);
  CHECK(rs.pictures == 1);  // and given its pictures when it ends
  con.execute("demo_pack 0");
  CHECK(cl::record_pack_level(rs) == 0);
  con.execute("demo_pack 1; demo_pack_level 3");
  CHECK(cl::record_pack_level(rs) == 3);
}

TEST(a_recording_file_never_keeps_the_game_s_own_named_effects) {
  // A packet of three messages: a nop, a named point effect (svc 120), a nop.
  const std::vector<uint8_t> header = {1, 0, 0, 0, 1, 0, 0, 0};
  const std::vector<uint8_t> payload = {
      cn::svc::nop, cn::svc::ge_point, 'x', 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, cn::svc::nop};
  const std::pair<size_t, size_t> messages[] = {{0, 1}, {1, 13}, {13, 14}};
  cn::ClientRecorder file;
  cn::record_start(file, false);
  cn::record_packet(file, 1.0, header, payload, messages);
  CHECK(file.stripped == 1);
  cn::ClientRecorder live;  // the remote view's own: kept for its reader
  cn::record_start(live, false);
  live.live = true;
  cn::record_packet(live, 1.0, header, payload, messages);
  CHECK(live.stripped == 0 && live.bytes.size() == file.bytes.size() + 12);
}

// A team game's multiview recording keeps every player's team line, whatever the server tells the
// players (`sv_teaminfo` is off), with our fields: a watcher of it sees every team's rows. A game
// without teams keeps none.
TEST(a_team_game_s_recording_keeps_every_player_s_team_line) {
  for (const bool teams : {false, true}) {
    auto owned = std::make_unique<Session>();
    Session& s = *owned;
    s.teamplay = teams;
    CHECK(s.run());
    cl::Demo d;
    std::string error;
    CHECK_MSG(cl::open_demo(s.mvd.bytes, d, error), error);
    while (cl::next_frame(d, error) == cl::DemoRead::frame) {
    }
    for (int i = 0; i < kClients; i++) {
      const int slot = s.c[i].playernum;
      const ge::shooter::TeamInfo& t = d.state.team.info[static_cast<size_t>(slot)];
      const bool told = d.state.team.at[static_cast<size_t>(slot)] > 0;
      CHECK_MSG(told == teams, "slot " + std::to_string(slot));
      if (!teams) continue;
      CHECK(t.slot == slot && t.geared && t.health > 0);
    }
  }
}
