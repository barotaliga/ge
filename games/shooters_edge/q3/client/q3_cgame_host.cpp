// A mod's own Quake III Arena client game hosted (q3_cgame_host.hpp): the module's records in its
// memory, its calls answered by subject, and what a frame collects.
//
// ge:summary A mod's own Quake III Arena client game hosted: records, calls, the frame collected
// ge:keywords q3 cgame cgame-host system-call snapshot-record game-state-record refdef refentity
// ge:skill progs shooter
// ge:test tests/shooters_edge_q3_cgame_host_test.cpp

#include "shooters_edge/q3/client/q3_cgame_host.hpp"

#include <algorithm>
#include <cstring>
#include <utility>

#include "progs/qvm.hpp"
#include "shooters_edge/q3/defs/q3_move.hpp"
#include "shooters_edge/q3/server/q3_oob.hpp"
#include "shooters_edge/q3/server/q3_text.hpp"

namespace shooters_edge::client {

namespace gp = ge::progs;
namespace vm3 = server::q3vm;
using Vec3 = ge::shooter::Vec3f;

static_assert(sizeof(net::Q3EntityState) == 208, "an entity's wire state is the module's record");
static_assert(sizeof(net::Q3PlayerState) == 468, "a player state is the module's record");

namespace {

// THE MODULE'S RECORDS, byte by byte.
// A snapshot: flags, ping, server time, the areas seen, the player, the entities' count and up to
// 256 of them, then how many commands came with it and the newest one's number.
struct SnapRecord {
  static constexpr int32_t kFlags = 0, kPing = 4, kTime = 8, kAreas = 12, kPlayer = 44,
                           kCount = 512, kEntities = 516, kMost = 256,
                           kCommands = kEntities + kMost * 208, kSequence = kCommands + 4,
                           kSize = kSequence + 4;
};
// The game state: where each of the 1024 texts starts, the texts, how many bytes they take.
struct StateRecord {
  static constexpr int32_t kStarts = 0, kTexts = 4096, kRoom = 16000, kUsed = kTexts + kRoom,
                           kSize = kUsed + 4;
};
// The screen: four texts the module reads for the renderer's name and powers, then numbers; the
// size, its shape and whether it fills the display are the ones it uses.
struct ScreenRecord {
  static constexpr int32_t kTextures = 11264, kWidth = 11304, kHeight = 11308, kAspect = 11312,
                           kRate = 11316, kFull = 11320, kSize = 11332;
};
// A view asked for: its rectangle, its fields of view, the eye and its axes, the time, flags.
struct ViewRecord {
  static constexpr int32_t kRect = 0, kFov = 16, kEye = 24, kAxis = 36, kTime = 72, kFlags = 76,
                           kSize = 368;
};
// A thing laid down: kind, flags, model, lighting origin, (shadow), axes, (scaled), origin, frame,
// old origin, old frame, back lerp, skin number, skin, material, colour, (texture offset),
// material time, radius, rotation.
struct ThingRecord {
  static constexpr int32_t kKind = 0, kFlags = 4, kModel = 8, kLight = 12, kAxis = 28, kOrigin = 68,
                           kFrame = 80, kOldOrigin = 84, kOldFrame = 96, kBackLerp = 100,
                           kSkin = 108, kMaterial = 112, kRgba = 116, kMaterialTime = 128,
                           kRadius = 132, kRotation = 136, kSize = 140;
};
struct TraceRecord {
  static constexpr int32_t kAllSolid = 0, kStartSolid = 4, kFraction = 8, kEnd = 12, kNormal = 24,
                           kSurface = 44, kContents = 48, kEntity = 52, kSize = 56;
};
// A tag's place: its origin and three axes.
constexpr int32_t kTagSize = 48;

// What the host answers for a handle the module made with a box.
constexpr int32_t kBoxModel = 0x7ff0;

// The module's entry commands, in its own order.
enum Entry : uint8_t {
  kStart,
  kStop,
  kConsoleLine,
  kDraw,
  kAimedAt,
  kHurtBy,
  kKey,
  kMouse,
  kEvent
};

}  // namespace

struct Q3CgameVm : server::Q3ModuleCore {
  Q3CgameHost lent;
  net::Q3GameState game;  // the module's copy of the game state
  std::string long_text;  // a long server command, piece by piece
  const net::Q3ServerStream* stream = nullptr;
  Q3CgameFrame* out = nullptr;  // the frame being collected
  Q3Cgame* cg = nullptr;
  int32_t real_ms = 0;
  // Names by handle (0 none), one list each kind.
  std::array<std::vector<std::string>, 4> names;
  hud::Q3Tint colour;
  Q3CgameScene pending;  // the scene being laid down
  Vec3 box_mins, box_maxs;
};

void Q3CgameFrame::clear() {
  pictures.clear();
  scenes.clear();
  sounds.clear();
  looping.clear();
  printed.clear();
  console.clear();
  to_server.clear();
}

namespace {

using vm3::put;
using vm3::put_vec;
using vm3::take;
using vm3::text_at;
using vm3::vec_at;

float f_at(const int32_t* a, int i) { return vm3::as_float(a[i]); }
std::string text_of(Q3CgameVm& m, const int32_t* a, int i) { return text_at(m.vm, a[i]); }

// NAMES: a handle is a name's place in its kind's list, from 1.
int32_t name_handle(Q3CgameVm& m, Q3CgameName kind, std::string name) {
  if (name.empty()) return 0;
  std::vector<std::string>& list = m.names[static_cast<size_t>(kind)];
  if (kind == Q3CgameName::model || kind == Q3CgameName::skin)
    if (m.lent.has && !m.lent.has(name)) return 0;
  for (size_t i = 0; i < list.size(); ++i)
    if (server::q3_same_text(list[i], name)) return static_cast<int32_t>(i) + 1;
  list.push_back(std::move(name));
  return static_cast<int32_t>(list.size());
}

// THE GAME STATE, packed as the module reads it: an empty text first, every other after it.
int32_t give_game_state(Q3CgameVm& m, int32_t to) {
  uint8_t* p = gp::qvm_ptr(m.vm, to, StateRecord::kSize, "the game state");
  if (p == nullptr) return 0;
  std::memset(p, 0, StateRecord::kSize);
  int32_t used = 1;
  for (int32_t i = 0; i < net::kQ3ConfigStrings; ++i) {
    const std::string& s = m.game.strings[static_cast<size_t>(i)];
    if (s.empty()) continue;
    const auto n = static_cast<int32_t>(s.size());
    if (used + n + 1 > StateRecord::kRoom) {
      gp::qvm_raise(m.vm, "the game state does not fit the client game's record");
      return 0;
    }
    put<int32_t>(p + StateRecord::kStarts + 4 * static_cast<ptrdiff_t>(i), used);
    std::copy(s.begin(), s.end(), p + StateRecord::kTexts + used);
    p[StateRecord::kTexts + used + n] = 0;
    used += n + 1;
  }
  put<int32_t>(p + StateRecord::kUsed, used);
  return 0;
}

int32_t give_screen(Q3CgameVm& m, int32_t to) {
  uint8_t* p = gp::qvm_ptr(m.vm, to, ScreenRecord::kSize, "the screen's record");
  if (p == nullptr) return 0;
  std::memset(p, 0, ScreenRecord::kSize);
  static constexpr std::string_view kName = "Shooter's Edge";
  std::memcpy(p, kName.data(), kName.size());
  put<int32_t>(p + ScreenRecord::kTextures, 2048);
  put<int32_t>(p + ScreenRecord::kWidth, m.lent.width);
  put<int32_t>(p + ScreenRecord::kHeight, m.lent.height);
  put<float>(p + ScreenRecord::kAspect,
             static_cast<float>(m.lent.width) / static_cast<float>(std::max(m.lent.height, 1)));
  put<int32_t>(p + ScreenRecord::kRate, 60);
  put<int32_t>(p + ScreenRecord::kFull, 1);
  return 0;
}

// THE SNAPSHOTS: one the stream still holds whole, by its message's number.
int32_t give_snapshot(Q3CgameVm& m, int32_t number, int32_t to) {
  const net::Q3ServerStream& st = *m.stream;
  if (number > st.newest.message) {
    gp::qvm_raise(m.vm, "the client game asked for a snapshot not yet received");
    return 0;
  }
  if (st.newest.message - number >= net::kQ3SnapshotBackup) return 0;
  const net::Q3Snapshot& s =
      st.snapshots[static_cast<size_t>(number & (net::kQ3SnapshotBackup - 1))];
  if (!s.valid || s.message != number) return 0;
  if (st.entities_read - s.first_entity >= net::kQ3StreamEntities) return 0;
  uint8_t* p = gp::qvm_ptr(m.vm, to, SnapRecord::kSize, "a snapshot");
  if (p == nullptr) return 0;
  put<int32_t>(p + SnapRecord::kFlags, s.flags);
  put<int32_t>(p + SnapRecord::kPing, 0);
  put<int32_t>(p + SnapRecord::kTime, s.server_time);
  std::memcpy(p + SnapRecord::kAreas, s.areas, net::kQ3AreaBytes);
  std::memcpy(p + SnapRecord::kPlayer, &s.player, sizeof s.player);
  const int32_t count = std::min(s.entity_count, SnapRecord::kMost);
  put<int32_t>(p + SnapRecord::kCount, count);
  for (int32_t i = 0; i < count; ++i)
    std::memcpy(p + SnapRecord::kEntities + 208 * static_cast<ptrdiff_t>(i), &st.entity(s, i), 208);
  put<int32_t>(p + SnapRecord::kCommands, 0);
  put<int32_t>(p + SnapRecord::kSequence, s.command_sequence);
  return 1;
}

// A SERVER COMMAND handed over as words: a long text's pieces wait for its end, a changed text of
// the game state is written into the module's copy, a disconnect is kept for the host.
int32_t take_command(Q3CgameVm& m, int32_t number) {
  const net::Q3ServerStream& st = *m.stream;
  if (number > st.command_sequence) {
    gp::qvm_raise(m.vm, "the client game asked for a server command not yet received");
    return 0;
  }
  if (number <= st.command_sequence - net::kQ3ReliableCommands) return 0;  // gone by
  std::string text = st.command(number);
  std::vector<std::string> words;
  net::q3_words(text, words);
  const std::string first = words.empty() ? std::string() : words[0];
  if (first == "disconnect") {
    m.cg->disconnect = words.size() > 1 ? words[1] : std::string("Server disconnected");
    return 0;
  }
  const bool piece = first == "bcs0" || first == "bcs1" || first == "bcs2";
  if (piece || first == "cs") {
    const int index = net::q3_take_string_command(m.game, m.long_text, text);
    if (index < 0) return 0;  // a piece before the last
    words.clear();
    net::q3_words(text, words);
  }
  m.words = std::move(words);
  return 1;
}

// THE WORLD it traces through.
ge::classic::Q3Trace sweep(Q3CgameVm& m, Vec3 start, Vec3 end, Vec3 mins, Vec3 maxs, int32_t model,
                           int32_t mask, Vec3 origin, Vec3 angles) {
  ge::classic::Q3Trace t;
  t.end = end;
  const server::Q3Collide* map = m.lent.map;
  if (map == nullptr) return t;
  if (model == kBoxModel) {
    if (map->sweep_box != nullptr)
      t = map->sweep_box(map->ctx, start, end, mins, maxs, m.box_mins, m.box_maxs, origin, mask);
  } else if (map->sweep != nullptr) {
    t = map->sweep(map->ctx, start, end, mins, maxs, model, origin, angles, mask);
  }
  return t;
}

int32_t trace_into(Q3CgameVm& m, const int32_t* a, bool moved) {
  const Vec3 origin = moved ? vec_at(m.vm, a[8]) : Vec3{};
  const Vec3 angles = moved ? vec_at(m.vm, a[9]) : Vec3{};
  const ge::classic::Q3Trace t =
      sweep(m, vec_at(m.vm, a[2]), vec_at(m.vm, a[3]), vec_at(m.vm, a[4]), vec_at(m.vm, a[5]), a[6],
            a[7], origin, angles);
  uint8_t* p = gp::qvm_ptr(m.vm, a[1], TraceRecord::kSize, "a trace");
  if (p == nullptr) return 0;
  std::memset(p, 0, TraceRecord::kSize);
  put<int32_t>(p + TraceRecord::kAllSolid, t.all_solid ? 1 : 0);
  put<int32_t>(p + TraceRecord::kStartSolid, t.start_solid ? 1 : 0);
  put<float>(p + TraceRecord::kFraction, t.fraction);
  put_vec(p + TraceRecord::kEnd, t.end);
  put_vec(p + TraceRecord::kNormal, t.normal);
  put<int32_t>(p + TraceRecord::kSurface, t.surface_flags);
  put<int32_t>(p + TraceRecord::kContents, t.contents);
  put<int32_t>(p + TraceRecord::kEntity, ge::classic::kQ3EntityNone);
  return 0;
}

int32_t contents_at(Q3CgameVm& m, Vec3 point, int32_t model, Vec3 origin, Vec3 angles) {
  const server::Q3Collide* map = m.lent.map;
  if (map == nullptr) return 0;
  if (model == kBoxModel)
    return map->box_contents != nullptr
               ? map->box_contents(map->ctx, point, m.box_mins, m.box_maxs, origin)
               : 0;
  return map->contents != nullptr ? map->contents(map->ctx, point, model, origin, angles) : 0;
}

// THE SCENE being laid down, and the view that draws it.
int32_t lay_thing(Q3CgameVm& m, int32_t from) {
  const uint8_t* p = gp::qvm_ptr(m.vm, from, ThingRecord::kSize, "a thing for the scene");
  if (p == nullptr) return 0;
  Q3CgameThing t;
  t.kind = take<int32_t>(p + ThingRecord::kKind);
  t.flags = take<int32_t>(p + ThingRecord::kFlags);
  t.model = take<int32_t>(p + ThingRecord::kModel);
  t.lighting_origin = vec_at(m.vm, from + ThingRecord::kLight);
  for (int i = 0; i < 3; ++i)
    t.axis[static_cast<size_t>(i)] = vec_at(m.vm, from + ThingRecord::kAxis + 12 * i);
  t.origin = vec_at(m.vm, from + ThingRecord::kOrigin);
  t.frame = take<int32_t>(p + ThingRecord::kFrame);
  t.old_origin = vec_at(m.vm, from + ThingRecord::kOldOrigin);
  t.old_frame = take<int32_t>(p + ThingRecord::kOldFrame);
  t.back_lerp = take<float>(p + ThingRecord::kBackLerp);
  t.skin = take<int32_t>(p + ThingRecord::kSkin);
  t.material = take<int32_t>(p + ThingRecord::kMaterial);
  std::memcpy(t.rgba.data(), p + ThingRecord::kRgba, 4);
  t.material_time = take<float>(p + ThingRecord::kMaterialTime);
  t.radius = take<float>(p + ThingRecord::kRadius);
  t.rotation = take<float>(p + ThingRecord::kRotation);
  m.pending.things.push_back(t);
  return 0;
}

int32_t draw_view(Q3CgameVm& m, int32_t from) {
  const uint8_t* p = gp::qvm_ptr(m.vm, from, ViewRecord::kSize, "a view");
  if (p == nullptr) return 0;
  Q3CgameScene s = std::move(m.pending);
  m.pending = Q3CgameScene{};
  s.x = take<int32_t>(p + ViewRecord::kRect);
  s.y = take<int32_t>(p + ViewRecord::kRect + 4);
  s.w = take<int32_t>(p + ViewRecord::kRect + 8);
  s.h = take<int32_t>(p + ViewRecord::kRect + 12);
  s.fov_x = take<float>(p + ViewRecord::kFov);
  s.fov_y = take<float>(p + ViewRecord::kFov + 4);
  s.origin = vec_at(m.vm, from + ViewRecord::kEye);
  for (int i = 0; i < 3; ++i)
    s.axis[static_cast<size_t>(i)] = vec_at(m.vm, from + ViewRecord::kAxis + 12 * i);
  s.time = take<int32_t>(p + ViewRecord::kTime);
  s.flags = take<int32_t>(p + ViewRecord::kFlags);
  s.pictures_before = m.out->pictures.size();
  m.out->scenes.push_back(std::move(s));
  return 0;
}

int32_t draw_picture(Q3CgameVm& m, const int32_t* a) {
  Q3CgamePicture pic;
  pic.x = f_at(a, 1);
  pic.y = f_at(a, 2);
  pic.w = f_at(a, 3);
  pic.h = f_at(a, 4);
  pic.s1 = f_at(a, 5);
  pic.t1 = f_at(a, 6);
  pic.s2 = f_at(a, 7);
  pic.t2 = f_at(a, 8);
  pic.material = a[9];
  pic.tint = m.colour;
  m.out->pictures.push_back(pic);
  return 0;
}

int32_t set_colour(Q3CgameVm& m, int32_t from) {
  m.colour = hud::Q3Tint{};
  if (from == 0) return 0;
  if (const uint8_t* p = gp::qvm_ptr(m.vm, from, 16, "a colour")) {
    m.colour.r = take<float>(p);
    m.colour.g = take<float>(p + 4);
    m.colour.b = take<float>(p + 8);
    m.colour.a = take<float>(p + 12);
  }
  return 0;
}

int32_t place_tag(Q3CgameVm& m, int32_t to) {
  uint8_t* p = gp::qvm_ptr(m.vm, to, kTagSize, "a tag's place");
  if (p == nullptr) return 0;
  std::memset(p, 0, kTagSize);
  for (int i = 0; i < 3; ++i)
    put<float>(p + 12 + 16 * static_cast<ptrdiff_t>(i), 1.0f);  // the axes unturned
  return 0;
}

int32_t start_sound(Q3CgameVm& m, const int32_t* a, bool local) {
  Q3CgameSound s;
  s.local = local;
  if (local) {
    s.sound = a[1];
    s.channel = a[2];
  } else {
    s.placed = a[1] != 0;
    s.origin = vec_at(m.vm, a[1]);
    s.entity = a[2];
    s.channel = a[3];
    s.sound = a[4];
  }
  m.out->sounds.push_back(s);
  return 0;
}

// THE CALLS, by number: each answers one call from its arguments (`a[0]` its number).
using Answer = int32_t (*)(Q3CgameVm& m, const int32_t* a);
template <int32_t (*F)(server::Q3ModuleCore&, const int32_t*)>
int32_t core_row(Q3CgameVm& m, const int32_t* a) {
  return F(m, a);
}
int32_t nothing(Q3CgameVm&, const int32_t*) { return 0; }

constexpr int32_t kOwnCount = 90, kSharedFirst = 100;
const std::array<Answer, 12> kShared = {
    &core_row<vm3::fill_bytes>,
    &core_row<vm3::copy_bytes>,
    &core_row<vm3::copy_text>,
    &core_row<vm3::sine>,
    &core_row<vm3::cosine>,
    &core_row<vm3::arc_tangent2>,
    &core_row<vm3::square_root>,
    &core_row<vm3::round_down>,
    &core_row<vm3::round_up>,
    &nothing,
    &nothing,
    &core_row<vm3::arc_cosine>,
};

std::array<Answer, kOwnCount> own_calls() {
  std::array<Answer, kOwnCount> t{};
  // The console, the settings and the words handed over.
  t[0] = [](Q3CgameVm& m, const int32_t* a) {
    m.out->printed += text_of(m, a, 1);
    return 0;
  };
  t[1] = [](Q3CgameVm& m, const int32_t* a) {
    gp::qvm_raise(m.vm, "the mod's client game gave up: " + text_of(m, a, 1));
    return 0;
  };
  t[2] = [](Q3CgameVm& m, const int32_t*) { return m.real_ms; };
  t[3] = [](Q3CgameVm& m, const int32_t* a) {
    return vm3::register_setting(m, a[1], text_of(m, a, 2), text_of(m, a, 3));
  };
  t[4] = [](Q3CgameVm& m, const int32_t* a) { return vm3::refresh_setting(m, a[1]); };
  t[5] = [](Q3CgameVm& m, const int32_t* a) {
    vm3::set_setting(m, text_of(m, a, 1), text_of(m, a, 2));
    return 0;
  };
  t[6] = [](Q3CgameVm& m, const int32_t* a) {
    return vm3::hand_text(m, a[2], a[3], vm3::setting_value(m, text_of(m, a, 1)));
  };
  t[7] = [](Q3CgameVm& m, const int32_t*) { return static_cast<int32_t>(m.words.size()); };
  t[8] = [](Q3CgameVm& m, const int32_t* a) {
    return vm3::hand_text(m, a[2], a[3], vm3::word(m, a[1]));
  };
  t[9] = [](Q3CgameVm& m, const int32_t* a) {
    return vm3::hand_text(m, a[1], a[2], vm3::words_after_first(m));
  };
  t[14] = [](Q3CgameVm& m, const int32_t* a) {
    m.out->console.push_back(text_of(m, a, 1));
    return 0;
  };
  t[15] = [](Q3CgameVm& m, const int32_t* a) {
    m.cg->commands.push_back(text_of(m, a, 1));
    return 0;
  };
  t[72] = [](Q3CgameVm& m, const int32_t* a) {
    const std::string name = text_of(m, a, 1);
    std::erase_if(m.cg->commands,
                  [&](const std::string& c) { return server::q3_same_text(c, name); });
    return 0;
  };
  t[16] = [](Q3CgameVm& m, const int32_t* a) {
    m.out->to_server.push_back(text_of(m, a, 1));
    return 0;
  };
  t[17] = &nothing;  // a redraw while loading: the host draws its own
  // Files.
  t[10] = [](Q3CgameVm& m, const int32_t* a) {
    return vm3::open_file(m, text_of(m, a, 1), a[2], a[3]);
  };
  t[11] = [](Q3CgameVm& m, const int32_t* a) { return vm3::read_file(m, a[1], a[2], a[3]); };
  t[12] = [](Q3CgameVm& m, const int32_t* a) { return vm3::write_file(m, a[1], a[2], a[3]); };
  t[13] = [](Q3CgameVm& m, const int32_t* a) {
    vm3::close_file(m, a[1]);
    return 0;
  };
  t[89] = [](Q3CgameVm& m, const int32_t* a) { return vm3::seek_file(m, a[1], a[2], a[3]); };
  // The world.
  t[18] = &nothing;  // the map is the host's
  t[19] = [](Q3CgameVm& m, const int32_t*) { return m.lent.inline_models; };
  t[20] = [](Q3CgameVm& m, const int32_t* a) {
    if (a[1] < 0 || a[1] >= std::max(m.lent.inline_models, 1))
      gp::qvm_raise(m.vm, "the client game asked for a brush model the map does not have");
    return a[1];
  };
  t[21] = &nothing;
  t[22] = t[82] = [](Q3CgameVm& m, const int32_t* a) {
    m.box_mins = vec_at(m.vm, a[1]);
    m.box_maxs = vec_at(m.vm, a[2]);
    return kBoxModel;
  };
  t[23] = [](Q3CgameVm& m, const int32_t* a) {
    return contents_at(m, vec_at(m.vm, a[1]), a[2], {}, {});
  };
  t[24] = [](Q3CgameVm& m, const int32_t* a) {
    return contents_at(m, vec_at(m.vm, a[1]), a[2], vec_at(m.vm, a[3]), vec_at(m.vm, a[4]));
  };
  t[25] = t[83] = [](Q3CgameVm& m, const int32_t* a) { return trace_into(m, a, false); };
  t[26] = t[84] = [](Q3CgameVm& m, const int32_t* a) { return trace_into(m, a, true); };
  t[27] = &nothing;  // no marks are cut
  t[88] = [](Q3CgameVm&, const int32_t*) { return 1; };
  t[86] = [](Q3CgameVm& m, const int32_t* a) {
    std::string token;
    const bool more = vm3::next_token(m, token);
    vm3::hand_text(m, a[1], a[2], token);
    return more ? 1 : 0;
  };
  // Sounds.
  t[28] = [](Q3CgameVm& m, const int32_t* a) { return start_sound(m, a, false); };
  t[29] = [](Q3CgameVm& m, const int32_t* a) { return start_sound(m, a, true); };
  t[30] = [](Q3CgameVm& m, const int32_t*) {
    m.out->looping.clear();
    return 0;
  };
  t[31] = t[80] = [](Q3CgameVm& m, const int32_t* a) {
    m.out->looping.push_back(a[4]);
    return 0;
  };
  t[32] = t[33] = t[81] = &nothing;
  t[34] = [](Q3CgameVm& m, const int32_t* a) {
    return name_handle(m, Q3CgameName::sound, text_of(m, a, 1));
  };
  t[35] = [](Q3CgameVm& m, const int32_t* a) {
    m.cg->music = text_of(m, a, 1);
    return 0;
  };
  t[69] = [](Q3CgameVm& m, const int32_t*) {
    m.cg->music.clear();
    return 0;
  };
  // Pictures, models and the scene.
  t[36] = &nothing;  // the world drawn is the host's
  t[37] = [](Q3CgameVm& m, const int32_t* a) {
    return name_handle(m, Q3CgameName::model, text_of(m, a, 1));
  };
  t[38] = [](Q3CgameVm& m, const int32_t* a) {
    return name_handle(m, Q3CgameName::skin, text_of(m, a, 1));
  };
  t[39] = t[57] = [](Q3CgameVm& m, const int32_t* a) {
    return name_handle(m, Q3CgameName::picture, text_of(m, a, 1));
  };
  t[40] = [](Q3CgameVm& m, const int32_t*) {
    m.pending = Q3CgameScene{};
    return 0;
  };
  t[41] = [](Q3CgameVm& m, const int32_t* a) { return lay_thing(m, a[1]); };
  t[42] = [](Q3CgameVm& m, const int32_t*) {
    ++m.pending.polys;
    return 0;
  };
  t[87] = [](Q3CgameVm& m, const int32_t* a) {
    m.pending.polys += std::max(a[4], 0);
    return 0;
  };
  t[43] = t[85] = [](Q3CgameVm& m, const int32_t*) {
    ++m.pending.lights;
    return 0;
  };
  t[44] = [](Q3CgameVm& m, const int32_t* a) { return draw_view(m, a[1]); };
  t[45] = [](Q3CgameVm& m, const int32_t* a) { return set_colour(m, a[1]); };
  t[46] = &draw_picture;
  t[47] = [](Q3CgameVm& m, const int32_t* a) {
    for (int i = 2; i <= 3; ++i)
      if (uint8_t* p = gp::qvm_ptr(m.vm, a[i], 12, "a model's bounds")) std::memset(p, 0, 12);
    return 0;
  };
  t[48] = [](Q3CgameVm& m, const int32_t* a) { return place_tag(m, a[1]); };
  t[73] = &nothing;  // no light sampled
  t[79] = &nothing;  // a material swapped: the host draws its own
  t[59] = &nothing;  // fonts: none
  // The screen, the stream and the player's commands.
  t[49] = [](Q3CgameVm& m, const int32_t* a) { return give_screen(m, a[1]); };
  t[50] = [](Q3CgameVm& m, const int32_t* a) { return give_game_state(m, a[1]); };
  t[51] = [](Q3CgameVm& m, const int32_t* a) {
    gp::qvm_set_word(m.vm, a[1], m.stream->newest.message);
    gp::qvm_set_word(m.vm, a[2], m.stream->newest.server_time);
    return 0;
  };
  t[52] = [](Q3CgameVm& m, const int32_t* a) { return give_snapshot(m, a[1], a[2]); };
  t[53] = [](Q3CgameVm& m, const int32_t* a) { return take_command(m, a[1]); };
  t[54] = &nothing;  // no commands of the player kept: it watches
  t[55] = &nothing;
  t[56] = [](Q3CgameVm& m, const int32_t* a) {
    m.cg->weapon_choice = a[1];
    m.cg->sensitivity = f_at(a, 2);
    return 0;
  };
  t[58] = [](Q3CgameVm&, const int32_t*) { return 0x1000000; };
  // Keys: up, and caught by what the module says.
  t[60] = &nothing;
  t[61] = [](Q3CgameVm& m, const int32_t*) { return m.cg->catcher; };
  t[62] = [](Q3CgameVm& m, const int32_t* a) {
    m.cg->catcher = a[1];
    return 0;
  };
  t[63] = [](Q3CgameVm&, const int32_t*) { return -1; };
  // Script sources: none load.
  t[64] = t[65] = t[66] = t[67] = t[68] = &nothing;
  t[70] = [](Q3CgameVm& m, const int32_t* a) { return vm3::tell_date(m, a[1]); };
  t[71] = [](Q3CgameVm& m, const int32_t* a) {
    if (uint8_t* p = gp::qvm_ptr(m.vm, a[1], 12, "a vector")) {
      const Vec3 v = vec_at(m.vm, a[1]);
      put_vec(p, {ge::classic::q3_snap(v.x), ge::classic::q3_snap(v.y), ge::classic::q3_snap(v.z)});
    }
    return 0;
  };
  // Films: none play.
  t[74] = [](Q3CgameVm&, const int32_t*) { return -1; };
  t[75] = t[76] = t[77] = t[78] = &nothing;
  return t;
}
const std::array<Answer, kOwnCount> kOwn = own_calls();

int32_t answer(void* user, gp::Qvm& vm, const int32_t* a) {
  Q3CgameVm& m = *static_cast<Q3CgameVm*>(user);
  const int32_t n = a[0];
  Answer row = nullptr;
  if (n >= 0 && n < kOwnCount) row = kOwn[static_cast<size_t>(n)];
  if (n >= kSharedFirst && n < kSharedFirst + static_cast<int32_t>(kShared.size()))
    row = kShared[static_cast<size_t>(n - kSharedFirst)];
  if (row != nullptr) return row(m, a);
  gp::qvm_raise(vm, "the mod's client game asked for something this client does not have (call " +
                        std::to_string(n) + ")");
  return 0;
}

// A call into the module with the stream and the frame lent for it.
bool enter(Q3Cgame& cg, const net::Q3ServerStream& stream, Q3CgameFrame& out, Entry entry,
           int32_t a0 = 0, int32_t a1 = 0, int32_t a2 = 0, int32_t* result = nullptr) {
  if (!cg.vm || !cg.fault.empty()) return false;
  Q3CgameVm& m = *cg.vm;
  m.stream = &stream;
  m.out = &out;
  const int32_t r = gp::qvm_call(m.vm, entry, a0, a1, a2);
  m.stream = nullptr;
  m.out = nullptr;
  if (!m.vm.fault.empty()) {
    cg.fault = m.vm.fault;
    return false;
  }
  if (result != nullptr) *result = r;
  return true;
}

}  // namespace

bool q3_cgame_load(Q3Cgame& cg, std::span<const uint8_t> file, Q3CgameHost host,
                   std::string& error) {
  if (host.core.cvars == nullptr) {
    error = "a mod's client game needs the client's settings";
    return false;
  }
  auto m = std::make_shared<Q3CgameVm>();
  if (!gp::load_qvm(file, m->vm, error)) return false;
  m->image.assign(file.begin(), file.end());
  m->host = host.core;
  m->entities = host.entities;
  m->lent = std::move(host);
  m->vm.syscall = &answer;
  m->vm.user = m.get();
  m->cg = &cg;
  cg = Q3Cgame{};
  cg.vm = std::move(m);
  cg.vm->cg = &cg;
  return true;
}

bool q3_cgame_start(Q3Cgame& cg, const net::Q3ServerStream& stream, int32_t server_message,
                    int32_t command_sequence, int32_t client, Q3CgameFrame& out) {
  if (!cg.vm) return false;
  cg.vm->cg = &cg;
  cg.vm->game = stream.game;
  cg.vm->long_text.clear();
  return enter(cg, stream, out, kStart, server_message, command_sequence, client);
}

bool q3_cgame_frame(Q3Cgame& cg, const net::Q3ServerStream& stream, int32_t server_time,
                    int32_t real_ms, bool watching, Q3CgameFrame& out) {
  if (!cg.vm) return false;
  cg.vm->cg = &cg;
  cg.vm->real_ms = real_ms;
  cg.vm->colour = hud::Q3Tint{};
  return enter(cg, stream, out, kDraw, server_time, 0, watching ? 1 : 0);
}

bool q3_cgame_console(Q3Cgame& cg, std::span<const std::string_view> words, Q3CgameFrame& out) {
  if (!cg.vm) return false;
  cg.vm->cg = &cg;
  cg.vm->words.assign(words.begin(), words.end());
  static const net::Q3ServerStream kNone;
  int32_t took = 0;
  return enter(cg, kNone, out, kConsoleLine, 0, 0, 0, &took) && took != 0;
}

std::string_view q3_cgame_name(const Q3Cgame& cg, Q3CgameName kind, int32_t handle) {
  if (!cg.vm || handle <= 0) return {};
  const std::vector<std::string>& list = cg.vm->names[static_cast<size_t>(kind)];
  return handle <= static_cast<int32_t>(list.size())
             ? std::string_view(list[static_cast<size_t>(handle) - 1])
             : std::string_view();
}

}  // namespace shooters_edge::client
