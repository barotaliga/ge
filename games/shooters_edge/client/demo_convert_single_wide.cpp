// A SINGLE-PLAYER DEMO OF THE LARGER LIMITS (protocols 666 and 999) REWRITTEN AS PROTOCOL 15
// (demo_convert.hpp), block by block as it arrives, so the oldest single-player client plays it
// and every converter that reads protocol 15 (to `.mvd`, to the client recording) takes it after
// this stage. The facts are in porting/shooters-edge/demo-formats-single.md § A (the larger
// limits) and porting/shooters-edge/demo-write-single.md (what the oldest client takes).
//
// Each message is walked by its own layout and written in protocol 15's: coordinates as eighths
// of a unit in an i16 (666's go across with their bytes; 999's floats and wide forms are rounded
// to the nearest eighth), angles as a byte of 1/256 turn, an entity update's flags in two bytes,
// the clientdata's in a word, the baselines and statics in their first forms, the sounds by a
// byte's index on a packed entity and channel. A block's view angles stay as they are. A demo in
// protocol 15 already goes through byte for byte.
//
// WHAT IS DROPPED (`ConvertNotes::dropped`): alpha, scale and the next step's time; the skybox,
// the fog and the achievement messages; an entity numbered past 599 (its update, its baseline and
// its sounds); a sound past the 255th; names past the 255th of the model and sound lists; the
// view model's alpha. WHAT IS REWRITTEN: a model or frame past 255 as 0 (none, the first frame),
// a status number past 255 held at 255, a point past a short's reach (4096 units) held at its
// edge, the bonus flash as the stuffed `bf` the oldest client flashes on, and a sound for this
// player alone as a sound on the view's own entity.
//
// ge:summary A single-player demo of protocol 666 or 999 rewritten as protocol 15, by message
// ge:keywords demo-convert dem protocol-666 protocol-999 protocol-15 larger-limits transcode
// ge:keywords wide-coordinates baseline2 bonus-flash local-sound single-to-15
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_convert_test.cpp
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <span>
#include <string>
#include <vector>

#include "shooters_edge/client/demo_convert.hpp"

namespace shooters_edge::client {

namespace {

enum : uint8_t {
  kNop = 1,
  kDisconnect = 2,
  kUpdateStat = 3,
  kVersion = 4,
  kSetView = 5,
  kSound = 6,
  kTime = 7,
  kPrint = 8,
  kStuffText = 9,
  kSetAngle = 10,
  kServerInfo = 11,
  kLightStyle = 12,
  kUpdateName = 13,
  kUpdateFrags = 14,
  kClientData = 15,
  kStopSound = 16,
  kUpdateColors = 17,
  kParticle = 18,
  kDamage = 19,
  kSpawnStatic = 20,
  kSpawnBaseline = 22,
  kTempEntity = 23,
  kSetPause = 24,
  kSignonNum = 25,
  kCenterPrint = 26,
  kKilledMonster = 27,
  kFoundSecret = 28,
  kSpawnStaticSound = 29,
  kIntermission = 30,
  kFinale = 31,
  kCdTrack = 32,
  kSellScreen = 33,
  kCutscene = 34,
  kSkybox = 37,
  kBonusFlash = 40,
  kFog = 41,
  kSpawnBaseline2 = 42,
  kSpawnStatic2 = 43,
  kSpawnStaticSound2 = 44,
  kAchievement = 52,
  kLocalSound = 56,
};

// An entity update's flags (demo_single.cpp names them all).
enum : uint32_t {
  kMoreBits = 1 << 0,
  kOrigin1 = 1 << 1,
  kOrigin2 = 1 << 2,
  kOrigin3 = 1 << 3,
  kAngle2 = 1 << 4,
  kFrame = 1 << 6,
  kAngle1 = 1 << 8,
  kAngle3 = 1 << 9,
  kModel = 1 << 10,
  kColormap = 1 << 11,
  kSkin = 1 << 12,
  kEffects = 1 << 13,
  kLongEntity = 1 << 14,
  kExtend1 = 1 << 15,
  kAlpha = 1 << 16,
  kFrameHigh = 1 << 17,
  kModelHigh = 1 << 18,
  kLerpFinish = 1 << 19,
  kScale = 1 << 20,
  kExtend2 = 1 << 23,
};

// clientdata's flags.
enum : uint32_t {
  kCdWeaponFrame = 1 << 12,
  kCdArmour = 1 << 13,
  kCdWeapon = 1 << 14,
  kCdMore = 1 << 15,
  kCdMore2 = 1 << 23,
};

constexpr int kMostEntities15 = 600;  // numbers 0..599
constexpr int kMostNames15 = 255;     // a list's slots 1..255
constexpr int kMostBlock15 = 8000;

// The bytes written in protocol 15's layout.
struct Out {
  std::vector<uint8_t> b;
  void u8(int v) { b.push_back(static_cast<uint8_t>(v)); }
  void i16(int v) {
    u8(v & 0xFF);
    u8((v >> 8) & 0xFF);
  }
  void i32(int32_t v) {
    const auto u = static_cast<uint32_t>(v);
    for (int i = 0; i < 4; i++) u8(static_cast<int>(u >> (8 * i) & 0xFF));
  }
  void f32(float v) {
    uint32_t u = 0;
    std::memcpy(&u, &v, 4);
    i32(static_cast<int32_t>(u));
  }
  void str(const std::string& s) {
    b.insert(b.end(), s.begin(), s.end());
    u8(0);
  }
};

// The nearest whole number, halves away from zero.
int nearest(float v) { return v >= 0 ? static_cast<int>(v + 0.5f) : -static_cast<int>(-v + 0.5f); }

struct SingleWide final : ConvertStream {
  bool header = false;
  int protocol = 0;        // the current level's
  uint32_t flags = 0;      // 999's encodings
  int view_entity = 0;     // the view's entity, a local sound's
  std::vector<int> model;  // each entity's baseline model and frame, as the source has them
  std::vector<int> frame;
  DemoConvert* conv = nullptr;
  bool held = false;   // a point held at the edge in this message
  bool began = false;  // a level began in this block

  void drop(const char* what) { conv->notes.dropped[what]++; }
  void rewrite(const char* what) { conv->notes.rewritten[what]++; }

  float coord(DemoMsg& m) const {
    if ((flags & 16) != 0) return m.f32();
    if ((flags & 128) != 0) return static_cast<float>(m.i32()) * 0.0625f;
    if ((flags & 8) != 0) {
      const float whole = static_cast<float>(m.i16());
      return whole + static_cast<float>(m.u8()) / 255.0f;
    }
    return static_cast<float>(m.i16()) * 0.125f;
  }
  float angle(DemoMsg& m) const {
    if ((flags & 4) != 0) return m.f32();
    if ((flags & 2) != 0) return static_cast<float>(m.i16()) * (360.0f / 65536.0f);
    return static_cast<float>(m.i8()) * (360.0f / 256.0f);
  }
  void put_coord(Out& o, float v) {
    int e = nearest(v * 8.0f);
    if (e > 32767 || e < -32768) {
      e = std::clamp(e, -32768, 32767);
      held = true;
    }
    o.i16(e);
  }
  static void put_angle(Out& o, float v) { o.u8(nearest(v / (360.0f / 256.0f)) & 0xFF); }
  void copy_coords(DemoMsg& m, Out& o, int n) {
    for (int i = 0; i < n; i++) put_coord(o, coord(m));
  }
  // A model or frame past what a byte holds, written as 0.
  int byte_or_zero(int v, const char* what) {
    if (v <= 255) return v;
    rewrite(what);
    return 0;
  }
  int held_byte(int v) {
    if (v <= 255) return v;
    rewrite("a status number past 255 held at 255");
    return 255;
  }

  // A baseline's or a static's body (flags: the second form's).
  void spawn_body(DemoMsg& m, Out& o, int form, int n) {
    const int md = (form & 1) != 0 ? m.u16() : m.u8();
    const int fr = (form & 2) != 0 ? m.u16() : m.u8();
    if (n >= 0) {
      if (static_cast<size_t>(n) >= model.size()) {
        model.resize(static_cast<size_t>(n) + 1);
        frame.resize(static_cast<size_t>(n) + 1);
      }
      model[static_cast<size_t>(n)] = md;
      frame[static_cast<size_t>(n)] = fr;
    }
    o.u8(byte_or_zero(md, "a model past the 255th as none"));
    o.u8(byte_or_zero(fr, "a frame past 255 as the first"));
    o.u8(m.u8());  // colormap
    o.u8(m.u8());  // skin
    for (int i = 0; i < 3; i++) {
      put_coord(o, coord(m));
      put_angle(o, angle(m));
    }
    if ((form & 4) != 0) {
      m.u8();
      drop("an entity's alpha");
    }
    if ((form & 8) != 0) {
      m.u8();
      drop("an entity's scale");
    }
  }

  bool entity_update(DemoMsg& m, int first, Out& o, std::string& error) {
    const bool wide = protocol != 15;
    uint32_t bits = static_cast<uint32_t>(first & 0x7F);
    if ((bits & kMoreBits) != 0) bits |= static_cast<uint32_t>(m.u8()) << 8;
    if (wide && (bits & kExtend1) != 0) bits |= static_cast<uint32_t>(m.u8()) << 16;
    if (wide && (bits & kExtend2) != 0) bits |= static_cast<uint32_t>(m.u8()) << 24;
    const int n = (bits & kLongEntity) != 0 ? m.i16() : m.u8();
    if (n < 0 || n >= 8192) {
      error = "an entity update names entity " + std::to_string(n);
      return false;
    }
    const size_t k = static_cast<size_t>(n);
    int md = k < model.size() ? model[k] : 0, fr = k < frame.size() ? frame[k] : 0;
    int colormap = 0, skin = 0, effects = 0;
    if ((bits & kModel) != 0) md = (md & ~0xFF) | m.u8();
    if ((bits & kFrame) != 0) fr = (fr & ~0xFF) | m.u8();
    if ((bits & kColormap) != 0) colormap = m.u8();
    if ((bits & kSkin) != 0) skin = m.u8();
    if ((bits & kEffects) != 0) effects = m.u8();
    float origin[3] = {}, angles[3] = {};
    const uint32_t ob[3] = {kOrigin1, kOrigin2, kOrigin3}, ab[3] = {kAngle1, kAngle2, kAngle3};
    for (int i = 0; i < 3; i++) {
      if ((bits & ob[i]) != 0) origin[i] = coord(m);
      if ((bits & ab[i]) != 0) angles[i] = angle(m);
    }
    if (!wide && (bits & kExtend1) != 0) {  // protocol 15's older transparency
      const float mode = m.f32();
      m.f32();
      if (mode == 2.0f) m.f32();
      drop("an entity's alpha");
    }
    if (wide) {
      if ((bits & kAlpha) != 0) {
        m.u8();
        drop("an entity's alpha");
      }
      if ((bits & kScale) != 0) {
        m.u8();
        drop("an entity's scale");
      }
      if ((bits & kFrameHigh) != 0) fr = (fr & 0xFF) | m.u8() << 8;
      if ((bits & kModelHigh) != 0) md = (md & 0xFF) | m.u8() << 8;
      if ((bits & kLerpFinish) != 0) {
        m.u8();
        drop("an entity's next step's time");
      }
    }
    if (n >= kMostEntities15) {
      drop("an update of an entity numbered past 599");
      return true;
    }
    uint32_t out = bits & 0x7FFF & ~kExtend1;
    if ((bits & kModelHigh) != 0) out |= kModel;
    if ((bits & kFrameHigh) != 0) out |= kFrame;
    if (n > 255) out |= kLongEntity;
    if ((out & 0xFF00) != 0)
      out |= kMoreBits;
    else
      out &= ~kMoreBits;
    o.u8(0x80 | static_cast<int>(out & 0x7F));
    if ((out & kMoreBits) != 0) o.u8(static_cast<int>(out >> 8 & 0xFF));
    if ((out & kLongEntity) != 0)
      o.i16(n);
    else
      o.u8(n);
    if ((out & kModel) != 0) o.u8(byte_or_zero(md, "a model past the 255th as none"));
    if ((out & kFrame) != 0) o.u8(byte_or_zero(fr, "a frame past 255 as the first"));
    if ((out & kColormap) != 0) o.u8(colormap);
    if ((out & kSkin) != 0) o.u8(skin);
    if ((out & kEffects) != 0) o.u8(effects);
    for (int i = 0; i < 3; i++) {
      if ((out & ob[i]) != 0) put_coord(o, origin[i]);
      if ((out & ab[i]) != 0) put_angle(o, angles[i]);
    }
    return true;
  }

  void client_data(DemoMsg& m, Out& o) {
    const bool wide = protocol != 15;
    uint32_t bits = static_cast<uint32_t>(m.u16());
    if (wide && (bits & kCdMore) != 0) bits |= static_cast<uint32_t>(m.u8()) << 16;
    if (wide && (bits & kCdMore2) != 0) bits |= static_cast<uint32_t>(m.u8()) << 24;
    int view_height = 0, ideal_pitch = 0, punch[3] = {}, velocity[3] = {};
    if ((bits & 1) != 0) view_height = m.i8();
    if ((bits & 2) != 0) ideal_pitch = m.i8();
    for (int i = 0; i < 3; i++) {
      if ((bits & (4u << i)) != 0) punch[i] = m.i8();
      if ((bits & (32u << i)) != 0) velocity[i] = m.i8();
    }
    const int32_t items = m.i32();
    int weapon_frame = (bits & kCdWeaponFrame) != 0 ? m.u8() : 0;
    int armour = (bits & kCdArmour) != 0 ? m.u8() : 0;
    int weapon = (bits & kCdWeapon) != 0 ? m.u8() : 0;
    const int health = m.i16();
    int nums[6];  // the ammunition shown, shells, nails, rockets, cells; the active weapon
    for (int& v : nums) v = m.u8();
    if (wide) {
      const auto high = [&](uint32_t bit, int& v) {
        if ((bits & bit) != 0) v |= m.u8() << 8;
      };
      high(1u << 16, weapon);
      high(1u << 17, armour);
      for (int i = 0; i < 5; i++) high(1u << (18 + i), nums[i]);
      high(1u << 24, weapon_frame);
      if ((bits & (1u << 25)) != 0) {
        m.u8();
        drop("the view model's alpha");
      }
    }
    uint32_t out = bits & 0x7FFF & ~kCdMore;
    if (weapon_frame != 0) out |= kCdWeaponFrame;
    if (armour != 0) out |= kCdArmour;
    if (weapon != 0) out |= kCdWeapon;
    o.u8(kClientData);
    o.i16(static_cast<int>(out));
    if ((out & 1) != 0) o.u8(view_height);
    if ((out & 2) != 0) o.u8(ideal_pitch);
    for (int i = 0; i < 3; i++) {
      if ((out & (4u << i)) != 0) o.u8(punch[i]);
      if ((out & (32u << i)) != 0) o.u8(velocity[i]);
    }
    o.i32(items);
    if ((out & kCdWeaponFrame) != 0)
      o.u8(byte_or_zero(weapon_frame, "a frame past 255 as the first"));
    if ((out & kCdArmour) != 0) o.u8(held_byte(armour));
    if ((out & kCdWeapon) != 0) o.u8(byte_or_zero(weapon, "a model past the 255th as none"));
    o.i16(health);
    for (int i = 0; i < 5; i++) o.u8(held_byte(nums[i]));
    o.u8(nums[5]);
  }

  // A sound's fields after its mask; `entity` -1 when the message has none (a local sound).
  void sound(DemoMsg& m, Out& o, int mask) {
    const int volume = (mask & 1) != 0 ? m.u8() : -1;
    const int attenuation = (mask & 2) != 0 ? m.u8() : -1;
    int entity = 0, channel = 0;
    if ((mask & 8) != 0) {
      entity = m.u16();
      channel = m.u8();
    } else {
      const int packed = m.u16();
      entity = packed >> 3;
      channel = packed & 7;
    }
    const int index = (mask & 16) != 0 ? m.u16() : m.u8();
    float at[3];
    for (float& v : at) v = coord(m);
    if (entity > kMostEntities15) {
      drop("a sound on an entity numbered past 600");
      return;
    }
    if (index > kMostNames15) {
      drop("a sound past the 255th");
      return;
    }
    o.u8(kSound);
    o.u8(mask & 3);
    if (volume >= 0) o.u8(volume);
    if (attenuation >= 0) o.u8(attenuation);
    o.i16(entity << 3 | (channel & 7));
    o.u8(index);
    for (const float v : at) put_coord(o, v);
  }

  bool server_info(DemoMsg& m, Out& o, std::string& error) {
    protocol = m.i32();
    began = true;
    if (protocol != 15 && protocol != 666 && protocol != 999) {
      error = "the level starts in protocol " + std::to_string(protocol) +
              ", and only protocols 15, 666 and 999 convert";
      return false;
    }
    flags = protocol == 999 ? static_cast<uint32_t>(m.i32()) : 0u;
    m.single_flags = flags;
    model.clear();
    frame.clear();
    o.u8(kServerInfo);
    o.i32(15);
    o.u8(m.u8());  // the most clients
    o.u8(m.u8());  // the game type
    o.str(m.str());
    for (int list = 0; list < 2; list++) {
      int count = 0;
      for (std::string name = m.str(); !name.empty() && !m.bad; name = m.str()) {
        if (++count <= kMostNames15)
          o.str(name);
        else
          drop(list == 0 ? "a model name past the list's 255th"
                         : "a sound name past the list's 255th");
      }
      o.u8(0);
    }
    return true;
  }

  bool temp_entity(DemoMsg& m, Out& o, std::string& error) {
    const int code = m.u8();
    o.u8(kTempEntity);
    o.u8(code);
    switch (code) {
      case 0:
      case 1:
      case 2:
      case 3:
      case 4:
      case 7:
      case 8:
      case 10:
      case 11:
        copy_coords(m, o, 3);
        return true;
      case 5:
      case 6:
      case 9:
      case 13:
        o.i16(m.i16());
        copy_coords(m, o, 6);
        return true;
      case 12:
        copy_coords(m, o, 3);
        o.u8(m.u8());
        o.u8(m.u8());
        return true;
      default:
        error =
            "a temporary entity of kind " + std::to_string(code) + " is not one the protocol has";
        return false;
    }
  }

  // One message, written to `o` (or nothing, when it is dropped).
  bool message(DemoMsg& m, int id, Out& o, std::string& error) {
    if ((id & 0x80) != 0) return entity_update(m, id, o, error);
    switch (id) {
      case kNop:
      case kDisconnect:
      case kKilledMonster:
      case kFoundSecret:
      case kSellScreen:
      case kIntermission:
        o.u8(id);
        return true;
      case kUpdateStat:
        o.u8(id);
        o.u8(m.u8());
        o.i32(m.i32());
        return true;
      case kVersion:
        m.i32();
        o.u8(id);
        o.i32(15);
        return true;
      case kSetView:
        view_entity = m.i16();
        o.u8(id);
        o.i16(view_entity);
        return true;
      case kSound:
        sound(m, o, m.u8());
        return true;
      case kTime:
        o.u8(id);
        o.f32(m.f32());
        return true;
      case kPrint:
      case kStuffText:
      case kCenterPrint:
      case kFinale:
      case kCutscene:
        o.u8(id);
        o.str(m.str());
        return true;
      case kSetAngle:
        o.u8(id);
        for (int i = 0; i < 3; i++) put_angle(o, angle(m));
        return true;
      case kServerInfo:
        return server_info(m, o, error);
      case kLightStyle:
        o.u8(id);
        o.u8(m.u8());
        o.str(m.str());
        return true;
      case kUpdateName:
        o.u8(id);
        o.u8(m.u8());
        o.str(m.str());
        return true;
      case kUpdateFrags:
        o.u8(id);
        o.u8(m.u8());
        o.i16(m.i16());
        return true;
      case kClientData:
        client_data(m, o);
        return true;
      case kStopSound:
        o.u8(id);
        o.i16(m.u16());
        return true;
      case kUpdateColors:
        o.u8(id);
        o.u8(m.u8());
        o.u8(m.u8());
        return true;
      case kParticle:
        o.u8(id);
        copy_coords(m, o, 3);
        for (int i = 0; i < 5; i++) o.u8(m.u8());  // the way, the count, the colour
        return true;
      case kDamage:
        o.u8(id);
        o.u8(m.u8());
        o.u8(m.u8());
        copy_coords(m, o, 3);
        return true;
      case kSpawnStatic:
      case kSpawnStatic2: {
        const int form = id == kSpawnStatic2 ? m.u8() : 0;
        o.u8(kSpawnStatic);
        spawn_body(m, o, form, -1);
        return true;
      }
      case kSpawnBaseline:
      case kSpawnBaseline2: {
        const int n = m.i16();
        const int form = id == kSpawnBaseline2 ? m.u8() : 0;
        if (n < 0 || n >= 8192) {
          error = "a baseline names entity " + std::to_string(n);
          return false;
        }
        Out body;
        body.u8(kSpawnBaseline);
        body.i16(n);
        spawn_body(m, body, form, n);
        if (n >= kMostEntities15)
          drop("a baseline of an entity numbered past 599");
        else
          o.b.insert(o.b.end(), body.b.begin(), body.b.end());
        return true;
      }
      case kTempEntity:
        return temp_entity(m, o, error);
      case kSetPause:
      case kSignonNum:
        o.u8(id);
        o.u8(m.u8());
        return true;
      case kSpawnStaticSound:
      case kSpawnStaticSound2: {
        Out body;
        body.u8(kSpawnStaticSound);
        copy_coords(m, body, 3);
        const int index = id == kSpawnStaticSound2 ? m.u16() : m.u8();
        body.u8(index & 0xFF);
        body.u8(m.u8());
        body.u8(m.u8());
        if (index > kMostNames15)
          drop("a sound past the 255th");
        else
          o.b.insert(o.b.end(), body.b.begin(), body.b.end());
        return true;
      }
      case kCdTrack:
        o.u8(id);
        o.u8(m.u8());
        o.u8(m.u8());
        return true;
      case kSkybox:
        m.str();
        drop("the skybox");
        return true;
      case kAchievement:
        m.str();
        drop("an achievement");
        return true;
      case kFog:
        m.skip(6);
        drop("the fog");
        return true;
      case kBonusFlash:
        o.u8(kStuffText);
        o.str("bf\n");
        rewrite("the bonus flash as a stuffed bf");
        return true;
      case kLocalSound: {
        const int mask = m.u8();
        const int index = (mask & 16) != 0 ? m.u16() : m.u8();
        if (index > kMostNames15) {
          drop("a sound past the 255th");
          return true;
        }
        o.u8(kSound);
        o.u8(0);
        o.i16(view_entity << 3);
        o.u8(index);
        for (int i = 0; i < 3; i++) o.i16(0);
        rewrite("a sound for this player alone as one on the view's entity");
        return true;
      }
      default:
        error = "message id " + std::to_string(id) + " is not one the protocol has";
        return false;
    }
  }

  // One block's messages, written as protocol 15's (or copied, when the level is in 15).
  bool block(std::span<const uint8_t> body, Out& o, std::string& error) {
    DemoMsg m;
    m.b = body;
    m.single_flags = flags;
    while (!m.done() && !m.bad) {
      const size_t at = m.at;
      const int id = m.u8();
      held = false;
      if (!message(m, id, o, error) || m.bad) {
        if (error.empty())
          error = "message id " + std::to_string(id) + " runs past the block's end";
        error += " (message at offset " + std::to_string(at) +
                 "): the demo is damaged or in another protocol";
        return false;
      }
      if (held) rewrite("a point past 4096 units held at the edge");
    }
    return true;
  }

  bool step(DemoConvert& c, std::vector<uint8_t>& out, std::string& error) override {
    conv = &c;
    const std::span<const uint8_t> b(c.in);
    size_t pos = 0;
    if (!header) {
      const auto nl = std::find(b.begin(), b.end(), static_cast<uint8_t>('\n'));
      if (nl == b.end()) {
        if (c.ended) {
          error = "the demo ends before its music line";
          return false;
        }
        return true;
      }
      pos = static_cast<size_t>(nl - b.begin()) + 1;
      out.insert(out.end(), b.begin(), b.begin() + static_cast<std::ptrdiff_t>(pos));
      header = true;
    }
    while (pos + 16 <= b.size()) {
      const uint32_t len = static_cast<uint32_t>(b[pos]) | static_cast<uint32_t>(b[pos + 1]) << 8 |
                           static_cast<uint32_t>(b[pos + 2]) << 16 |
                           static_cast<uint32_t>(b[pos + 3]) << 24;
      if (len > (1u << 20)) {
        error = "a block at byte " + std::to_string(pos) + " says it is " + std::to_string(len) +
                " bytes long: the demo is damaged";
        return false;
      }
      if (pos + 16 + len > b.size()) break;
      const std::span<const uint8_t> body = b.subspan(pos + 16, len);
      const bool was15 = protocol == 15;
      began = false;
      Out o;
      if (!block(body, o, error)) {
        error += " (in the block at byte " + std::to_string(pos) + ")";
        return false;
      }
      // A level in protocol 15 goes through as its bytes are (a level's start decides it).
      const bool copy = protocol == 15 && (was15 || began);
      const std::span<const uint8_t> msgs = copy ? body : std::span<const uint8_t>(o.b);
      if (!copy && o.b.size() > kMostBlock15) drop("a block past the oldest client's 8000 bytes");
      Out head;
      head.i32(static_cast<int32_t>(msgs.size()));
      out.insert(out.end(), head.b.begin(), head.b.end());
      out.insert(out.end(), b.begin() + static_cast<std::ptrdiff_t>(pos + 4),
                 b.begin() + static_cast<std::ptrdiff_t>(pos + 16));  // the view's angles
      out.insert(out.end(), msgs.begin(), msgs.end());
      c.notes.frames++;
      pos += 16 + len;
    }
    c.in.erase(c.in.begin(), c.in.begin() + static_cast<std::ptrdiff_t>(pos));
    if (c.ended && !c.in.empty()) {
      drop("a block cut short at the end");
      c.in.clear();
    }
    return true;
  }
};

}  // namespace

std::unique_ptr<ConvertStream> single_to_15_stream() { return std::make_unique<SingleWide>(); }

}  // namespace shooters_edge::client
