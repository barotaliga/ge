// The camera's cvars: registered with a game's defaults, applied over its ladder's rows.
//
// ge:summary The camera's cvars registered with a game's defaults and applied over its ladder
// ge:keywords camera cvars add_camera_cvars apply_camera_cvars world-unit degrees
// ge:skill camera console
// ge:test tests/camera_cvars_test.cpp
#include "camera/cvars.hpp"

#include <algorithm>
#include <string>
#include <string_view>
#include <utility>

#include "core/math.hpp"
#include "core/num_text.hpp"

namespace ge::camera {

namespace con = ge::console;

namespace {

constexpr double kDeg = core::kPi / 180;

std::string text(double v) { return core::num::to_string(v); }

}  // namespace

void add_camera_cvars(con::Cvars& c, CameraCvars& out, const CameraDefaults& d) {
  out.unit_m = d.unit_m;
  constexpr uint32_t kPlayer = con::kArchive;
  struct Row {
    std::string_view name;
    double fallback, min, max;
    std::string_view help;
    std::string_view values;  // console/words.hpp
    double* field;
  };
  const Row rows[] = {
      {"fov", d.fov, 0, 170,
       "How wide you see, in degrees across a 4:3 screen; a wider screen sees more at the sides. "
       "A wider view shows more of the room but draws everything in it smaller.",
       "0: the game's own; 1..170: that many degrees across", &out.fov},
      {"v_eyeheight", d.viewheight, 0, 1e4,
       "How high the first-person eyes sit over the body, in world units.",
       "0: the rig's own; 0..10000: that many units", &out.viewheight},
      {"v_bob", d.bob, 0, 0.2,
       "How much the view bobs with the stride, for each unit of ground speed.",
       "0: no bob; 0..0.2: that much", &out.bob},
      {"v_bob_cycle", d.bobcycle, 0.05, 5, "How long a stride's bob takes, in seconds.",
       "0.05..5: that many seconds", &out.bobcycle},
      {"v_bob_up", d.bobup, 0.01, 0.99, "The share of a stride the view spends rising.",
       "0.01..0.99: that share", &out.bobup},
      {"v_rollangle", d.rollangle, 0, 30, "How far the view rolls at full side speed, in degrees.",
       "0: no roll; 0..30: that many degrees", &out.rollangle},
      {"v_rollspeed", d.rollspeed, 0.01, 1e5,
       "The side speed that rolls the view all of v_rollangle, in world units a second.",
       "0.01..100000: that speed", &out.rollspeed},
      {"v_kicktime", d.kicktime, 0, 5, "How long a hit's view kick lasts, in seconds.",
       "0: no kick; 0..5: that many seconds", &out.kicktime},
      {"v_kickpitch", d.kickpitch, 0, 30,
       "How far a hit kicks the view in pitch, in degrees for each unit of its size.",
       "0: none; 0..30: that many degrees", &out.kickpitch},
      {"v_kickroll", d.kickroll, 0, 30,
       "How far a hit kicks the view in roll, in degrees for each unit of its size.",
       "0: none; 0..30: that many degrees", &out.kickroll},
      {"v_idlescale", d.idlescale, 0, 10, "How far the view sways at most when idle, in degrees.",
       "0: no sway; 0..10: that many degrees", &out.idlescale},
      {"v_landdip", d.landdip, 0, 4,
       "How far the view dips on landing, as a share of the rig's own.",
       "0: no dip; 1: the rig's own; 0..4: that share", &out.landdip},
      {"cam_chase_dist", d.chasedist, 0, 1e5,
       "How far behind the chase camera's arm reaches, in world units.",
       "0: the rig's own; 0..100000: that many units", &out.chasedist},
      {"cam_chase_up", d.chaseheight, 0, 1e5,
       "How far up the chase camera's arm reaches, in world units.",
       "0: the rig's own; 0..100000: that many units", &out.chaseheight},
      {"fov_speed", d.fovspeed, 0, 1, "How much a following lens widens with speed.",
       "0: not at all; 0..1: that much", &out.fovspeed},
      {"cam_blend", d.camblend, 0, 4,
       "How long every camera change takes, as a share of its own length.",
       "0: a cut; 0..4: that share", &out.camblend},
      {"v_motion", d.motion, 0, 1,
       "How much of the camera's motion you did not command remains: bob, roll, sway, tremor and "
       "shakes.",
       "0: none, for comfort; 1: all of it; 0..1: that share", &out.motion},
      {"v_shake", d.shake, 0, 1, "How much of the camera's shakes remain.",
       "0: none; 1: all of them; 0..1: that share", &out.shake},
  };
  for (const Row& r : rows) {
    const bool follow = r.field == &out.chasedist || r.field == &out.chaseheight ||
                        r.field == &out.fovspeed || r.field == &out.camblend ||
                        r.field == &out.shake;
    if (follow && !d.follow_rows) continue;
    // The registry copies the fallback and the help (console/cvar.hpp's Cvar).
    const std::string fallback = text(r.fallback);
    c.bind({.name = r.name,
            .fallback = fallback,
            .flags = kPlayer,
            .help = r.help,
            .kind = con::CvarKind::number,
            .min = r.min,
            .max = r.max,
            .values = r.values},
           r.field);
  }
  if (d.body_rows) {
    out.body_base = d.body;
    c.bind({.name = "v_body",
            .fallback = d.body_on ? "1" : "0",
            .flags = kPlayer,
            .help = "Whether you see your own body when you look down in first person. The eyes "
                    "then sit on a neck, coming forward and down as you look down like a real "
                    "head.",
            .kind = con::CvarKind::boolean,
            .values = "0: no body, the eye where the game puts it; 1: your body under you"},
           &out.body);
    const Row body[] = {
        {"v_body_ahead", 0, 0, 1e3,
         "With v_body on, how far the eyes sit ahead of the middle of the body, in world units.",
         "0: the player model's own; 0..1000: that many units", &out.body_ahead},
        {"v_body_neck", 0, 0, 1e3,
         "With v_body on, how far under the eyes the neck bends, in world units. A longer neck "
         "carries the eyes further forward when you look down.",
         "0: the player model's own; 0..1000: that many units", &out.body_neck},
        {"v_body_hide", 0, 0, 1e3,
         "With v_body on, how far under the eyes the body is cut away so the head and neck never "
         "cover the view, in world units.",
         "0: the player model's own; 0..1000: that many units", &out.body_hide},
    };
    for (const Row& r : body) {
      const std::string fallback = text(r.fallback);
      c.bind({.name = r.name,
              .fallback = fallback,
              .flags = kPlayer,
              .help = r.help,
              .kind = con::CvarKind::number,
              .min = r.min,
              .max = r.max,
              .values = r.values},
             r.field);
    }
  }
  if (d.breath_rows) {
    const std::string fallback = text(d.breath);
    c.bind({.name = "v_breath",
            .fallback = fallback,
            .flags = kPlayer,
            .help = "How much your view breathes: the head lifts and tips back a little on each "
                    "breath, and after running it breathes faster and deeper, calming down over "
                    "the next minute.",
            .kind = con::CvarKind::number,
            .min = 0,
            .max = 4,
            .values = "0: a still view; 1: as a body breathes; 0..4: that much"},
           &out.breath);
  }
  if (d.jolt_rows) {
    const std::string fallback = text(d.jolt);
    c.bind({.name = "v_jolt",
            .fallback = fallback,
            .flags = kPlayer,
            .help = "How hard a fight moves your view: an explosion shakes it, less the further "
                    "away it is, a hit tips your head away from where it came from, and a hard "
                    "landing dips it. Your aim itself is never moved.",
            .kind = con::CvarKind::number,
            .min = 0,
            .max = 2,
            .values = "0: none of it; 1: as made; 0..2: that much"},
           &out.jolt);
  }
  if (!d.camera.empty()) {
    // One entry a rung, each its own name (console/words.hpp).
    std::string values;
    for (size_t at = 0; at < d.ladder_names.size();) {
      const size_t end = std::min(d.ladder_names.find(' ', at), d.ladder_names.size());
      if (end > at) {
        if (!values.empty()) values += "; ";
        values.append(d.ladder_names.substr(at, end - at)).append(": that rung");
      }
      at = end + 1;
    }
    out.camera_cvar = &c.bind({.name = "cl_camera",
                               .fallback = d.camera,
                               .flags = kPlayer,
                               .help = "The camera's rung on the game's ladder.",
                               .kind = con::CvarKind::text,
                               .values = values},
                              &out.camera);
    out.camera_seen = out.camera_cvar->revision;
  }
  // What a player reads next after each of these (the Related line in their help).
  constexpr std::pair<const char*, const char*> kRelated[] = {
      {"cam_blend", "v_motion"},
      {"v_idlescale", "v_motion"},
      {"v_kickroll", "v_kickpitch v_kicktime"},
      {"v_kicktime", "v_kickpitch v_kickroll"},
      {"v_landdip", "v_motion"},
      {"v_motion", "v_shake v_idlescale"},
      {"v_shake", "v_motion"},
      {"v_eyeheight", "v_viewheight"},
      {"v_kickpitch", "v_kickroll v_kicktime"},
      {"v_rollangle", "v_motion"},
      {"v_body", "v_body_ahead v_body_neck v_body_hide"},
      {"v_body_ahead", "v_body v_body_neck"},
      {"v_body_neck", "v_body v_body_ahead"},
      {"v_body_hide", "v_body"},
      {"v_breath", "v_motion v_body"},
      {"v_jolt", "v_motion v_kicktime"}};
  // Only the names this game registered: a first-person game has no follow rows (v_shake), so its
  // help never points at a setting it lacks.
  for (const auto& [word, related] : kRelated) {
    auto* cvar = c.find(word);
    if (cvar == nullptr) continue;
    std::string kept;
    for (std::string_view rest = related; !rest.empty();) {
      const size_t sp = rest.find(' ');
      const std::string_view name = rest.substr(0, sp);
      if (c.find(name) != nullptr) kept.append(kept.empty() ? "" : " ").append(name);
      rest = sp == std::string_view::npos ? std::string_view{} : rest.substr(sp + 1);
    }
    cvar->related = kept;
  }
}

CameraSettings camera_settings(const CameraCvars& v) {
  CameraSettings s;
  s.motion = v.motion;
  s.shake = v.shake;
  s.blend = v.camblend;
  s.fov_speed = v.fovspeed;
  s.fov_h = v.fov * kDeg;
  return s;
}

OwnBody own_body_of(const CameraCvars& v) { return own_body_of(v, v.body_base); }

OwnBody own_body_of(const CameraCvars& v, const OwnBody& base) {
  const double u = v.unit_m;
  OwnBody b = base;
  if (v.body_ahead > 0) b.eyes_ahead_m = v.body_ahead * u;
  if (v.body_neck > 0) {
    const double scale = b.neck_below_m > 0 ? v.body_neck * u / b.neck_below_m : 1;
    b.neck_below_m *= scale;
    b.neck_behind_m *= scale;
  }
  if (v.body_hide > 0) b.hide_below_m = v.body_hide * u;
  return b;
}

void apply_first_person_cvars(const CameraCvars& v, const FirstPersonRow& b, FirstPersonRow& r) {
  const double u = v.unit_m;
  if (v.viewheight > 0) {
    r.eye_stand_m = v.viewheight * u;
    r.eye_crouch_m = b.eye_crouch_m * r.eye_stand_m / b.eye_stand_m;
  } else {
    r.eye_stand_m = b.eye_stand_m;
    r.eye_crouch_m = b.eye_crouch_m;
  }
  r.bob = v.bob;  // a length over a speed: the same in any unit
  r.bob_cycle_s = v.bobcycle;
  r.bob_up = v.bobup;
  r.roll_angle = v.rollangle * kDeg;
  r.roll_speed_mps = v.rollspeed * u;
  r.kick_time_s = v.kicktime;
  r.kick_pitch = v.kickpitch * kDeg;
  r.kick_roll = v.kickroll * kDeg;
  r.idle = v.idlescale * kDeg;
  r.dip_per_mps = b.dip_per_mps * v.landdip;
  r.dip_max_m = b.dip_max_m * v.landdip;
}

bool apply_camera_cvars(CameraCvars& v, std::span<const Rig> ladder, Camera& cam, Edit edit,
                        double seconds) {
  cam.settings = camera_settings(v);
  const double u = v.unit_m;
  const int n =
      cam.count < static_cast<int>(ladder.size()) ? cam.count : static_cast<int>(ladder.size());
  for (int i = 0; i < n; ++i) {
    const Rig& base = ladder[static_cast<size_t>(i)];
    Rig& rig = cam.rigs[i];
    if (rig.kind == RigKind::first_person) {
      apply_first_person_cvars(v, base.first_person, rig.first_person);
    } else if (rig.kind == RigKind::boom && rig.name == "chase") {
      rig.boom.dist_m = v.chasedist > 0 ? v.chasedist * u : base.boom.dist_m;
      rig.boom.height_m = v.chaseheight > 0 ? v.chaseheight * u : base.boom.height_m;
    }
  }
  if (!v.camera_cvar || v.camera_cvar->revision == v.camera_seen) return true;
  v.camera_seen = v.camera_cvar->revision;
  const int rung = find_rung(cam, v.camera);
  if (rung < 0) return false;
  if (rung != cam.rung) set_rung(cam, rung, edit, seconds);
  return true;
}

}  // namespace ge::camera
