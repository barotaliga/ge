// A ROUND STRIKING A SURFACE, WHOLE: the crater it breaks, what flies out of it, the nail left
// standing in it. One hit is ONE RECORD, written once when it lands; everything seen of it after
// that is worked out on the GPU from the record and the clock (render/strikes.hpp draws it), so a
// fight's thousandth hole costs the CPU nothing and a burst of hits never fills a particle pool.
//
// - THE SURFACE says what breaks (`StrikeSurface`): stone and tile spall (a shallow bowl of fresh,
//   paler stone broken out round the hole, cracks, powder), metal dents (a smooth dish with a
//   raised lip, its paint gone to bare steel) and sparks, wood splinters along its grain, dirt,
//   grass and sand slump into a soft pit with a crumbled rim. No surface gets a painted black spot:
//   the crater is a height, seen into at an angle and shaded by it, and the wall's own picture and
//   light show through it.
// - THE ROUND says how hard (`StrikeRound`): how big a crater, how deep, how hot, whether it stays
//   (a nail stands in what it hits, glowing for a moment, then plain steel), and for a bolt of
//   energy the colour it leaves molten.
// - THE WAY IT CAME matters: a round that grazes ploughs a furrow along its way and throws what it
//   breaks on ahead of it; one that hits square makes a round hole and throws it straight back out.
// - A BLAST (`round.blast`, laid by `strike_blast` for one of render/explosion.hpp's) is the
// biggest
//   round of all: fist-sized lumps torn out of a wide broken bowl, cracks running far past it, and
//   the soot blown out round it in rays, thickest at the rim, so the broken inside shows paler than
//   the burnt wall. It takes the place of a painted scorch.
// - A SAW'S BLADE (`round.saw`, `StrikeRound::cut_m`) is held, not thrown: a strike every tenth of
// a
//   second while its teeth touch, `dir` the way they travel along the surface. It throws everything
//   that way, in the blade's own plane, each strike's share let go over the tenth until the next,
//   so strikes in a row are one steady stream. Its mark is a straight cut; a strike close to the
//   last one's cut keeps that cut hot and deepens it (`strike_same_cut`) and leaves no mark of its
//   own.
// - UNDER WATER (`Strike::wet`) nothing sparks and no powder hangs: the chips sink slowly, a little
//   silt drifts, and the hole is clean.
//
// `strike_record` is the whole of the CPU's work: the two looks and the hit folded into the 160
// bytes the GPU reads. `strike_flight` is where a thrown piece is at an age, in closed form (it
// falls, hops on the floor and lies still), the twin of the shader's.
//
// Pure: the same hit gives the same bits.
//
// ge:summary A round striking a surface as one record: crater, chips, sparks, powder, stuck nail
// ge:keywords render strike hit impact bullet-hole crater spall dent splinter furrow graze
// ge:keywords nail pellet shotgun nailgun bullet rail slug plasma blaster bolt wall floor surface
// ge:keywords material
// ge:keywords stuck-nail chips sparks powder underwater strike_record strike_flight strike_surfaces
// ge:keywords blast scorch soot strike_blast rocket grenade
// ge:keywords saw chainsaw blade grinder cut gouge score sparks-fan sawdust strike_same_cut
// ge:skill render
// ge:test tests/render_strike_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

namespace ge::render {

struct LocalLight;      // render/lights.hpp
struct Blast;           // render/explosion.hpp
struct CameraMatrices;  // render/view.hpp

// How a surface breaks: the shader's crater for it.
enum class StrikeBreak : uint8_t { spall, dent, splinter, crumble, shatter };

struct StrikeSurface {
  std::string_view id;  // engine/detail's surface word: "stone", "metal", ...
  StrikeBreak how = StrikeBreak::spall;
  float crater = 1;      // the crater's radius against the round's own
  float depth = 1;       // its depth against the round's own
  float fresh = 1.3f;    // the broken inside against the wall's face: 1 as bright, 1.3 paler
  float chips = 13;      // pieces a round of scale 1 throws
  float chip_m = 0.03f;  // the biggest piece, m
  float sparks = 0;      // sparks a hard round strikes
  float powder = 1;      // how thick the powder jet is, 0 none
  float speed = 1;       // how fast what it throws leaves, against the round's own
  float sticks = 1;      // the chance a nail stays in it, 0..1
};
// One for each of engine/detail's surface words but the sky and liquids (which break nothing).
std::span<const StrikeSurface> strike_surfaces();
// The surface for a word: null for "sky" and "liquid", stone's for one it does not know.
const StrikeSurface* strike_surface(std::string_view word);

struct StrikeRound {
  std::string_view id;
  float crater_m = 0.03f;  // the crater's radius in stone, m
  float depth_m = 0.015f;  // how deep, m
  float throws = 1;        // pieces, sparks and powder against the surface's own
  float speed = 5;         // the fastest piece, m/s
  float hard = 1;          // the share of the surface's sparks it strikes (steel 1, lead little)
  float nail_m = 0;        // > 0: it stays standing, this much of it out of the wall, m
  float heat_k = 0;        // how hot it leaves the hole, K (0 cold)
  float heat_s = 0.4f;     // how long it takes to cool by e, s
  float melt = 0;          // 0 a solid round .. 1 energy: a glassy molten pool, nothing broken out
  float glow[3] = {1, 0.45f, 0.12f};  // the molten pool's own colour while fresh (melt)
  float glow_keys = 0;                // its brightness, whites the eye is adapted to
  float soot = 0;                     // a blast's: how black it burns the wall round it, 0..1
  float cut_m = 0;                    // > 0 a blade held to it: half the length of its cut, m
};
// "round.pellet", "round.bullet", "round.nail", "round.spike" (a heavy nail), "round.slug" (a
// rail's), "round.plasma", "round.bolt" (a blaster's), "round.great" (the great energy ball's),
// "round.blast" (a rocket's or a grenade's: `strike_blast` sizes it), "round.saw" (a power saw's
// blade held to it, a strike every 0.1 s).
std::span<const StrikeRound> strike_rounds();
const StrikeRound* strike_round(std::string_view id);

// One hit, as a game sees it.
struct Strike {
  double at[3] = {0, 0, 0};                // world m: the point hit
  double normal[3] = {0, 1, 0};            // out of the surface, unit
  double dir[3] = {0, 0, 1};               // the round's way, unit
  const StrikeSurface* surface = nullptr;  // null: stone's
  const StrikeRound* round = nullptr;      // null: a nail's
  float wall[3] = {0.4f, 0.38f, 0.35f};    // the face's own colour there (linear albedo)
  float light[3] = {1, 1, 1};              // the light on it, whites (a lightmap's 1: as painted)
  // The way most of that light comes from, as long as the share of it that does (0 to 1); all
  // zero when nobody knows it: from above then. `strike_lamps` works it out.
  float toward[3] = {0, 0, 0};
  double floor_y = -1e9;  // the floor under it, world y: what falls lies there
  double born_s = 0;      // the clock it hit at
  uint32_t seed = 0;
  bool wet = false;  // under water
  float scale = 1;   // the crater's lengths by it, and what it throws by its square root
};

// The mark of a blast that went off against a surface: its place, its way, its size (by the look's
// scorch_m), its seed and its clock into `s`, whose surface, colours, floor and `wet` stay the
// caller's. False for a blast in the open air or a look that leaves no mark.
bool strike_blast(const Blast& blast, Strike& s);

// render/strikes.wgsl's `Strike`, field for field.
struct GpuStrike {
  float at[3];
  float born;  // s, on the pass's own clock (Strikes::epoch)
  float normal[3];
  float radius;  // the crater's, m
  float dir[3];
  uint32_t seed;
  float wall[3];
  uint32_t kind;  // StrikeBreak in bits 0..3; bit 4 wet; bit 5 molten (energy);
                  // bit 6 a blade's cut; bit 7 its mark is an earlier strike's; bits 8..15 a
                  // blast's soot
  float light[3];
  float fresh;
  float floor_y;
  float nail_m;  // 0: none stands here
  float heat_k;
  float heat_s;
  float glow[3];  // times its whites; a blade's: when it last cut here (as `born`), its strikes
  float depth;    // m
  float chips, sparks, powder, speed;
  float chip_m;
  float furrow;  // the crater's length over its width (1 square on, up to 3 at a graze)
  float reach;   // how far anything it throws can fly, m (its bound)
  float over;    // when nothing of it flies any more, s after its birth
  float to[3];   // the way its light comes from, unit
  float share;   // how much of its light comes that way
};
static_assert(sizeof(GpuStrike) == 160);

inline constexpr uint32_t kStrikeSootAt = 8;
inline constexpr uint32_t kStrikeWet = 1u << 4, kStrikeMolten = 1u << 5;
inline constexpr uint32_t kStrikeCut = 1u << 6, kStrikeCutHeld = 1u << 7;

// The hit as the GPU keeps it; `epoch` the pass's clock's zero.
GpuStrike strike_record(const Strike& s, double epoch);

// Whether the blade of `now` still stands in the cut `mark` left: the same way over the same face,
// within a finger of its line and half its length of its middle.
bool strike_same_cut(const GpuStrike& mark, const GpuStrike& now);

// Whether anything of the crater of `g` can be on the screen of the camera `m` at `eye` (world m):
// not behind the eye or off to its side, not seen from behind its wall, not under a pixel (`pixel`:
// a pixel's size 1 m away, m). render/strikes.wgsl's vs_mark asks the last two of itself.
bool strike_in_view(const GpuStrike& g, const CameraMatrices& m, const double eye[3], float pixel);
// The same of the nail standing in it: false where none does.
bool strike_nail_in_view(const GpuStrike& g, const CameraMatrices& m, const double eye[3]);

// THE LAMPS ROUND A HIT, folded into it once as it lands: each one's light on the face added to
// `s.light` and its way to `s.toward`. `white_lux` is the light on a white face the eye is adapted
// to (what a `light` of 1 means), `t_s` the clock a flickering lamp is read at.
void strike_lamps(Strike& s, std::span<const LocalLight> lamps, double white_lux, double t_s);

// How far a crater's surround reaches, in its radii: a round's cracks and powder, a blast's soot
// (render/strikes.wgsl's kStrikeApron and kStrikeBlastApron).
inline constexpr float kStrikeApron = 2.6f, kStrikeBlastApron = 3.6f;

// The most a strike throws of each (the shader draws no more).
inline constexpr uint32_t kStrikeChips = 14, kStrikeSparks = 14;
// A blade on metal throws nothing else, and all it throws are sparks.
inline constexpr uint32_t kStrikeSawSparks = 58;

// Where a piece thrown from `p0` at `v` is `age` s later: it falls at `gravity`, hops off the floor
// `floor_y` at `bounce` of its speed twice at most, then lies there. Into `p`; true while it moves.
bool strike_flight(const float p0[3], const float v[3], float age, float gravity, float floor_y,
                   float bounce, float p[3]);

}  // namespace ge::render
