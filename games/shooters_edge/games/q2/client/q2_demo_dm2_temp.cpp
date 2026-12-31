// Quake II's client recording read frame by frame (demo.hpp § QUAKE II): the temporary entities the
// window draws (hits, blood, explosions, trails), read with their directions.
//
// ge:summary Quake II's .dm2 reader: temp entities (hits, blood, explosions, trails)
// ge:keywords q2 dm2 temp_entity direction trail explosion
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_q2_test.cpp
#include "shooters_edge/games/q2/client/q2_demo_dm2_internal.hpp"

#include "shooters_edge/client/effects/hook_cable.hpp"

namespace shooters_edge::client {

using namespace detail::q2_demo_dm2;

namespace detail::q2_demo_dm2 {

bool direction(DemoMsg& m, std::string& error, sh::Vec3f* way) {
  const int i = m.u8();
  if (i < kDirections) {
    if (way != nullptr) {
      const auto& d = ge::classic::protocol::directions()[size_t(i)];
      *way = {d[0], d[1], d[2]};
    }
    return true;
  }
  error = "a direction " + std::to_string(i) + at_byte(m) + " is past the table's " +
          std::to_string(kDirections - 1) + ": the recording is damaged";
  return false;
}

// Our server's word before another game's shot (q2_wire.hpp's kQ2ToldShot).
constexpr int kToldShot = 138;

// A temporary entity: its payload read by its kind, and the ones the window draws kept.
bool temp_entity(DemoState& s, DemoMsg& m, std::string& error) {
  int kind = m.u8();
  DemoEffect e;
  if (kind == kToldShot) {  // whose the next one is: another game's shot, how it ended, its weapon
    const int end = m.u8();
    if (end <= static_cast<int>(ge::classic::ShotEnd::burst))
      e.told.end = static_cast<ge::classic::ShotEnd>(end);
    e.told.weapon = m.u8();
    e.told.game = "q3";  // the only game that tells its shots so far
    if (m.u8() != kTempEntity) {
      error = "a told shot" + at_byte(m) + " with no effect after it: the recording is damaged";
      return false;
    }
    kind = m.u8();
  }
  e.code = kind;
  bool keep = true;
  int splash = -1;  // a splash's kind byte (its sound)
  const auto point_dir = [&](DemoEffectKind k) {
    e.kind = k;
    e.at = e.end = pos(m);
    return direction(m, error, &e.way);
  };
  const auto point = [&](DemoEffectKind k) {
    e.kind = k;
    e.at = e.end = pos(m);
  };
  const auto line = [&](DemoEffectKind k) {
    e.kind = k;
    e.at = pos(m);
    e.end = pos(m);
  };
  switch (kind) {
    case 0:   // gunshot
    case 4:   // shotgun
    case 14:  // bullet sparks
      if (!point_dir(DemoEffectKind::gunshot)) return false;
      break;
    case 1:   // blood
    case 26:  // green blood
      if (!point_dir(DemoEffectKind::blood)) return false;
      break;
    case 30:  // Ground Zero's point effects, drawn by our rules' names (q2_temp_fx.hpp's
    case 42:  // kQ2PackTes): a green blaster's hit, more blood, the heat beam's sparks and steam,
    case 43:  // electric sparks, a flechette's hit
    case 44:
    case 46:
    case 55:
      if (!point_dir(DemoEffectKind::named)) return false;
      e.name = q2_pack_te(kind);
      break;
    case 2:  // the blaster's bolt landing: its yellow sparks and the mark, as our own game's
      if (!point_dir(DemoEffectKind::named)) return false;
      e.name = "te_blaster";
      break;
    case 9:
    case 12:
    case 13:
      if (!point_dir(DemoEffectKind::spike)) return false;
      break;
    case 5:
    case 6:
    case 7:
    case 8:
    case 17:
    case 18:
    case 20:
    case 28:
    case 35:
    case 47:
    case 51:
    case 53:
    case 54:
      point(DemoEffectKind::explosion);
      break;
    case 21: {  // the BFG's big burst: an explosion, and its green burst and mark beside it
      point(DemoEffectKind::explosion);
      DemoEffect burst = e;
      burst.kind = DemoEffectKind::named;
      burst.name = "te_bfg_bigexplosion";
      if (!m.bad) s.effects.push_back(std::move(burst));
      break;
    }
    case 22:  // a boss teleporting out: its swirl (its sound is q2_temp_sound's)
      point(DemoEffectKind::named);
      e.name = "sq_boss_teleport";
      break;
    case 48:  // Quake II's teleport burst (the base game sends none; a mod may)
      point(DemoEffectKind::named);
      e.name = "sq_teleport";
      break;
    case 45:  // the chain fist's smoke: straight up
      point(DemoEffectKind::named);
      e.name = "sq_smoke";
      break;
    case 49:  // a goal's burst: the teleport's
      point(DemoEffectKind::named);
      e.name = "sq_teleport";
      break;
    case 52:
      point(DemoEffectKind::named);
      e.name = "sq_widow_splash";
      break;
    case 3:  // the rail's line: its core and spiral as cl_railtrail_type asks, as our own game's
      line(DemoEffectKind::named_trail);
      e.name = "te_railtrail";
      break;
    case 23:
    case 34:  // a laser, a trail
      line(DemoEffectKind::beam);
      break;
    case 11:
    case 41:  // bubbles along a line; the second kind with its sound at the start
      line(DemoEffectKind::named_trail);
      e.name = kind == 11 ? "sq_bubbles" : "sq_bubbles2";
      if (kind == 41) {
        DemoSound o;
        o.entity = -1;
        o.name = "weapons/lashit.wav";
        o.origin = e.at;
        s.started.push_back(o);
      }
      break;
    case 27:  // a blue bolt's hit, its way sent as a second point (taken as it is)
      line(DemoEffectKind::named);
      e.name = "sq_blue_hit";
      e.way = e.end;
      e.end = e.at;
      break;
    case 10:    // a splash: count, point, direction, its kind (sparks, water, mud, ...)
    case 15: {  // a laser's sparks: count, point, direction, a palette colour
      const int count = m.u8();
      if (!point_dir(DemoEffectKind::named)) return false;
      const int c = m.u8();
      if (kind == 10) splash = c;
      e.name = kind == 10 ? "sq_splash" : "sq_laser_sparks";
      e.count = count;
      e.colour = kind == 15 ? c : c < int(std::size(kQ2Splashes)) ? kQ2Splashes[c].colour : 0;
      break;
    }
    case 25:
    case 29: {  // welding or tunnel sparks: count, point, direction, colour
      const int count = m.u8();
      if (!point_dir(DemoEffectKind::named)) return false;
      e.colour = m.u8();
      e.count = count;
      e.name = kind == 25 ? "sq_welding" : "sq_tunnel_sparks";
      break;
    }
    case 16:
    case 19:  // a parasite's tongue, a medic's cable: entity, start, end, as our own game's
      e.entity = m.i16();
      line(DemoEffectKind::named_trail);
      e.name = kind == 16 ? "te_parasite_attack" : "te_medic_cable_attack";
      break;
    case 38:
    case 39:  // a heat beam, the player's or a monster's: entity, start, end (q2_world_fx.cpp)
      e.entity = m.i16();
      line(DemoEffectKind::named_trail);
      e.name = kind == 38 ? "te_heatbeam" : "te_monster_heatbeam";
      break;
    case 24: {  // the grapple: entity, start, end, offset; its cable from the start plus the offset
      e.entity = m.i16();
      line(DemoEffectKind::named_trail);
      e.name = kHookCable;
      e.way = pos(m);
      e.at = e.at + e.way;
      break;
    }
    case 33: {  // lightning: the source, what it strikes, start, end; the tesla's crackle heard on
                // the source's weapon channel, each message anew
      e.entity = m.i16();
      e.colour = m.i16();  // what it strikes: one bolt a pair (q2_world_fx.cpp)
      line(DemoEffectKind::named_trail);
      e.name = "te_lightning";
      DemoSound o;
      o.entity = e.entity;
      o.channel = 1;
      o.name = "weapons/tesla.wav";
      o.origin = e.at;
      if (!m.bad) s.started.push_back(o);
      break;
    }
    case 36:  // a flashlight: point, entity
      point(DemoEffectKind::named);
      e.name = "sq_flashlight";
      e.entity = m.i16();
      break;
    case 37:  // a force wall: start, end, colour
      line(DemoEffectKind::named_trail);
      e.name = "sq_force_wall";
      e.colour = m.u8();
      break;
    case 40: {  // steam: id, count, point, direction, colour, magnitude, and a time with an id
      const int id = m.i16();
      const int count = m.u8();
      if (!point_dir(DemoEffectKind::named)) return false;
      e.colour = m.u8();
      const int magnitude = m.i16();
      if (id != -1) m.i32();  // a lasting jet: its first puff drawn, the rest not (yet)
      e.name = "sq_steam";
      e.count = count;
      e.way = e.way * static_cast<float>(magnitude);  // the jet: its way times its speed
      break;
    }
    case 50:  // the widow's beam-out: an id and a point, a sphere growing for 2.1 s
      e.entity = m.i16();
      point(DemoEffectKind::named);
      e.name = "sq_widow_beam";
      break;
    // The kinds a newer game's server sends, in any protocol's recording.
    case 31:  // a lighter rail's line
    case 57:  // a bolt's zap
      line(DemoEffectKind::beam);
      break;
    case 56:  // a blue bolt's hit: point, direction
      if (!point_dir(DemoEffectKind::named)) return false;
      e.name = "sq_blue_hit";
      break;
    case 58:  // a slam on the ground
      if (!point_dir(DemoEffectKind::spike)) return false;
      break;
    case 59:  // a cable or a beam: entity, start, end
    case 61:
      e.entity = m.i16();
      line(DemoEffectKind::beam);
      break;
    case 60: {  // a power splash: entity, a count not drawn; round the entity's box as it stands
      const int n = m.i16();
      m.u8();
      keep = false;
      if (n < 1 || static_cast<size_t>(n) >= s.entities.size() || !s.entities[size_t(n)].present)
        break;
      const DemoEntity& d = s.entities[size_t(n)];
      // The packed box: half width, depth below and height above, in units.
      const float x = 8.0f * float(d.solid & 31), below = 8.0f * float((d.solid >> 5) & 31),
                  above = 8.0f * float((d.solid >> 10) & 63) - 32;
      const bool boxed = d.solid != 0 && d.solid != 31;
      e.kind = DemoEffectKind::named;
      e.name = "sq_power_splash";
      e.at = d.origin + sh::Vec3f{0, 0, boxed ? (above - below) / 2 : 0.0f};
      e.end = e.at;
      const float h = above + below;
      e.way = {boxed ? 0.5f * std::sqrt(8 * x * x + h * h) : 0.0f, 0, 0};  // its reach, units
      keep = true;
      break;
    }
    case 62:
    case 63:  // explosions that give no light
      point(DemoEffectKind::explosion);
      break;
    // Quake's own looks of Quake's weapons fired by Quake II's rules (classic remix; our server's,
    // to our client alone: games/q2/server/q2_wire.hpp's `quake_looks`), kept as a Quake match's
    // are: a spike's and a big spike's hit, a pellet's and blood (a count, then the point), a
    // blast, the shaft (its owner, start and end). No Quake II puff or sound: the server sends
    // Quake's.
    case 129:
    case 130:
      point(DemoEffectKind::spike);
      e.code = kind - 129;  // Quake's own kind byte: 0 a spike, 1 a big one
      e.count = kind == 130 ? 2 : 1;
      break;
    case 131:
    case 132:
      e.count = m.u8();
      point(kind == 131 ? DemoEffectKind::gunshot : DemoEffectKind::blood);
      e.code = kind == 131 ? 2 : 12;
      break;
    case 133:
      point(DemoEffectKind::explosion);
      e.code = 0;  // no Quake II kind byte: Quake's own blast
      break;
    case 134:
      e.entity = m.i16();
      line(DemoEffectKind::beam);
      e.code = 6;  // Quake's shaft, its own bolt
      break;
    case 135:  // Quake III Arena's rail's line, drawn as its own (classic remix, as 129..134)
      line(DemoEffectKind::named_trail);
      e.name = "q3_railtrail";
      break;
    case 136:  // a lent flamethrower's flame and a burning body, drawn as every game's are
      e.entity = m.i16();
      line(DemoEffectKind::named_trail);
      e.name = "ge_flame";
      break;
    case 137:
      point(DemoEffectKind::named);
      e.name = "ge_burning";
      break;
    case 128: {  // damage dealt: the hit marker's (q2_bar.hpp) and its sound, heard everywhere
      if (m.i16() > 0 && !m.bad) {
        s.hits++;
        DemoSound o;
        o.name = "weapons/marker.wav";  // DemoSounds plays it only with cl_hit_markers 2
        o.attenuation = 0;
        o.origin = s.eye;
        s.started.push_back(o);
      }
      keep = false;
      break;
    }
    default:
      error = "a temporary entity of kind " + std::to_string(kind) + at_byte(m) +
              " that this game's recordings do not carry: the recording is damaged";
      return false;
  }
  // Quake II's puff for a hit (its specks' count and colours), and the sound the client itself
  // plays for one (the server sends none: q2_temp_fx.hpp).
  if (const Q2Puff* puff = q2_puff(kind); puff != nullptr) {
    e.q2_specks = puff->count;
    e.colour = puff->colour;
  }
  // Unsigned from the start: a level a few minutes old is past what an int holds here.
  const uint32_t pick = static_cast<uint32_t>(static_cast<int>(s.time * 1000)) * 7919u +
                        static_cast<uint32_t>(static_cast<int>(e.at.x) * 31) +
                        static_cast<uint32_t>(static_cast<int>(e.at.y));
  if (const Q2TempSound ts = q2_temp_sound(kind, pick, splash); ts.name != nullptr && !m.bad) {
    const bool busy =
        ts.alone && std::any_of(s.started.begin(), s.started.end(), [&](const DemoSound& o) {
          return o.name != nullptr && std::string_view(o.name) == ts.name;
        });
    if (!busy) {
      DemoSound o;
      o.entity = -1;
      o.name = ts.name;
      o.attenuation = ts.attenuation;
      o.origin = ts.at_end ? e.end : e.at;
      s.started.push_back(o);
    }
  }
  if (keep && !m.bad) s.effects.push_back(e);
  return true;
}

// One message into the state (its id first); false with the reason. A disconnect sets `ended`.

}  // namespace detail::q2_demo_dm2

}  // namespace shooters_edge::client
