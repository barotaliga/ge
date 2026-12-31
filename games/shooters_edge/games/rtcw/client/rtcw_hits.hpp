// WHAT A HIT LEAVES in a Return to Castle Wolfenstein level: a blast's fire, smoke and burn, a
// round's sparks, chips and hole, earth and water thrown up, and the streak of a round in flight.
//
//   rtcw_scene(book, in, &scene);                       // scene.hits: what the entities tell
//   step_rtcw_trails(trails, ...);
//   step_rtcw_hits(hits, trails, scene.hits, world, now_ms, dice);
//   ... hits.streaks (rtcw_streak_corners), hits.rings, hits.marks; the rest joins the trails
//
// - **Heard once.** An entity tells of a hit for as long as it is sent; `RtcwHits` remembers who
//   told what, so each is shown once.
// - **Blasts** are a table by what burst and by release: runs of fire and
//   smoke pictures thrown about it, chips that fly and bounce trailing smoke, and in multiplayer
//   earth where the ground is loose, or a ring and spray on the water over one that is under it.
// - **Rounds** throw a puff and chips off a wall and now and then sparks, seldom in the campaign;
//   loose earth splashes instead, and snow does both. Holes are marked only near the eye, unless a
//   scope made them.
// - **Streaks** fly from the shooter's muzzle to the wall at 4500 units a second; a round that
//   met a body shows one for an instant, four times in ten.
// - **Marks** are only asked for here (`marks`, this frame's): the drawer cuts them to the map.
//
// ge:summary Blasts, bullet hits, sparks, chips, splashes, tracers and the marks they ask for
// ge:keywords rtcw return-to-castle-wolfenstein rtcw_hits explosion blast impact bullet-hole spark
// ge:keywords debris tracer splash ripple burn-mark smoke-puff client
// ge:skill render
// ge:test tests/rtcw_hits_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <span>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "core/prng.hpp"
#include "detail/thinning.hpp"
#include "gen3/figure.hpp"
#include "gen3/path.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_effect_told.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_effects.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_trails.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_release.hpp"

namespace shooters_edge::client {

enum class RtcwHitKind : uint8_t {
  kGrenade,
  kRocket,
  kDynamite,
  kMortar,
  kGreat,  // a barrel or the like, larger than a rocket's
  kSmall,
  kRound,      // on a wall
  kInBody,     // a round, in a body
  kBlade,      // a blade on a wall, or in a body
  kInPieces,   // a body blown apart
  kHatOff,     // a hat or a helmet knocked off a head
  kAlarmGone,  // an alarm box shot to bits
  kLampGone,   // a searchlight's glass
  kApart,      // a breakable of the map, to bits of its stuff
  kShards,     // furniture, to shards of its stuff
  kEffect,     // what a map asks for at a spot, `shows` says which
  kSmoke,      // a puff of an emitter: `stuff` says what of, `blown` how
  kDust,       // a line of dust, `way` as long as it is
  kLeak,       // a pipe that was shot: `stuff` runs out of it by the force of `mass`
  kSlick,      // oil on the floor, `mass` whose
  kSlickGone,  // that of `mass` dried up
  kLobbed,     // a level's mortar goes off; `shows`: 1 smoke, 2 a flash
};

// How an emitter's puff goes: its half height at first and in the end, how fast it rises, how long
// it shows and how long before it fades.
struct RtcwBlown {
  float size = 0, grown = 0, rise = 0;
  int32_t for_ms = 0, holds_ms = 0;
  bool falls = false;
};

struct RtcwSceneHit {
  int32_t entity = 0, turn = 0;  // who tells it, and which of its tellings this is
  RtcwHitKind kind = RtcwHitKind::kRound;
  float at[3] = {}, way[3] = {};  // `way`: off what was hit
  int32_t shooter = -1;           // the entity whose muzzle the round left
  int32_t off = -1;               // the body whose shield threw it back
  int32_t body = -1;              // the body it struck
  int32_t worn = 0;               // a missile another game's weapon worn over this one sent
  bool scoped = false;            // aimed through a scope, its hole seen at any reach
  // Of what breaks. A breakable's stuff: wood, glass, metal, flesh, brick, rock, fabric; shards':
  // glass, wood, metal, ceramic.
  int32_t stuff = 0, mass = 0, count = 0;
  int32_t hard = 0;      // how hard a guest monster was blown apart (rtcw_guest_gibs.hpp)
  int32_t wears = -1;    // the brush model whose picture its bits wear, -1: their own
  int32_t shows = 0;     // an effect's words: 1 fire, 2 a blast, 4 smoke, 8 rubble, 64 chips
  bool light = false;    // all of it falls slowly
  bool crushes = false;  // a ceiling that comes down on who is under it
  RtcwBlown blown = {};
};

// The level as a hit asks of it, by the caller.
struct RtcwHitTrace {
  float fraction = 1, end[3] = {}, normal[3] = {};
  int32_t surface = 0;  // its flags (rtcw_surfaces.hpp)
  bool inside = false;  // it began in a solid
};
// A body as it last stood, for what comes out of it.
struct RtcwHitBody {
  struct Part {  // a joint one of its pieces comes off
    float at[3] = {};
    ge::gen3::FigureAxes axes{};
  };
  int32_t look = 0;  // the figure's row
  int32_t character = 0;
  int32_t guest = 0;  // the older game's monster it stands as (rtcw_worn_casts.hpp)
  bool own = false, large = false;
  bool hat = false, bare = false;  // it came with one, and has lost it
  bool torn = false;               // it lies about in its own limbs: no pieces are thrown for it
  // Alight: since when and until when it will be; `for_good`: it burns as long as it is there.
  int32_t fire_from_ms = 0, fire_until_ms = 0;
  bool alight = false, for_good = false;
  float mouth[3] = {};  // where a hat hangs
  float origin[3] = {}, torso[3] = {}, head[3] = {};
  std::vector<Part> parts;  // the first joints of kRtcwPieceJoints it has, unbroken
};
// Where a body comes apart; the n-th of its figure's pieces leaves the n-th.
inline constexpr std::array<std::string_view, 9> kRtcwPieceJoints = {
    "tag_footright", "tag_footleft", "tag_legright", "tag_legleft", "tag_torso",
    "tag_chest",     "tag_armright", "tag_armleft",  "tag_head"};
inline constexpr int32_t kRtcwHatPiece = -1;
// The player's own head, which falling stones hit; no `entity`: there is none to hit.
struct RtcwHead {
  int32_t entity = -1;
  float least[3] = {}, most[3] = {};
};

struct RtcwHitWorld {
  std::function<RtcwHitTrace(const float (&from)[3], const float (&to)[3], bool water)> trace;
  std::function<bool(const float (&at)[3])> wet;
  // Where `entity`'s gun ends; false: it is not seen.
  std::function<bool(int32_t entity, float (*at)[3])> muzzle;
  // The body of `entity`, or as it stood just before it came apart; false: it is not seen.
  std::function<bool(int32_t entity, RtcwHitBody* out)> body;
  float eye[3] = {};
  RtcwHead head;
};

// `kShock` glows where lightning meets a wall. `kBlood` and the four after it are pictures of a
// stain.
enum class RtcwMarkKind : uint8_t {
  kRound,
  kMetal,
  kWood,
  kCeramic,
  kGlass,
  kBurn,
  kShock,
  kBlood
};
inline constexpr size_t kRtcwMarkKinds = 12, kRtcwStains = 5;

// Something broken that sputters for as long as it stands.
struct RtcwSceneWreck {
  float at[3] = {}, way[3] = {};
  bool smokes = false;
};

struct RtcwMarkAsked {
  RtcwMarkKind kind = RtcwMarkKind::kRound;
  float at[3] = {}, way[3] = {};
  float half = 0, turn = 0;  // units, degrees
};

struct RtcwStreak {
  float from[3] = {}, way[3] = {};
  float speed = 0, length = 0, half_wide = 0.8f;
  int32_t since_ms = 0, for_ms = 0;
};

// A ring on water, flat on it; its picture's clock starts with it.
struct RtcwRing {
  float at[3] = {};
  float half = 0;
  int32_t since_ms = 0, for_ms = 1;
};

// Oil on a floor, spreading.
struct RtcwSlick {
  float at[3] = {};
  int32_t of = 0;  // the barrel it ran from
  float size = 0, grown = 0, turn = 0;
  int32_t since_ms = 0, for_ms = 1;
};

// A hole in a pipe, and what runs out: 1 oil, 2 water, 3 steam, 4 wine, 5 smoke.
struct RtcwLeaking {
  float at[3] = {}, way[3] = {};
  int32_t stuff = 0;
  float force = 0;
  int32_t next_ms = 0, until_ms = 0;
};

// What a piece is heard to be as it first lands.
enum class RtcwLanding : uint8_t { kSilent, kFlesh, kRock, kBone };

struct RtcwHits {
  // A chip of a blast, trailing smoke, a spark or a drop of blood: only their ribbons are seen.
  struct Thrown {
    ge::gen3::Path path;
    float at[3] = {};
    int32_t from_ms = 0, until_ms = 0, laid_ms = 0;
    int32_t ribbon = -1;
    RtcwRibbonLook look = RtcwRibbonLook::kSmoke;
  };
  // The most pieces that fly or lie at once: the oldest go first.
  static constexpr size_t kMostPieces = 384;

  // A piece of a body: a model that flies, turning, and lies where it falls.
  struct Piece {
    int32_t look = 0, piece = 0;     // which figure's, and which of its pieces or kRtcwHatPiece
    int32_t guest = 0;               // not 0: `piece` is one of this guest's
    int32_t model = -1, wears = -1;  // debris: a row of kRtcwDebrisModels, and whose picture
    ge::gen3::Path path;
    float at[3] = {}, turned[3] = {}, turning[3] = {};  // degrees, degrees a second
    float size = 1, keeps = 0.3f;                       // of its speed, as it strikes
    int32_t from_ms = 0, until_ms = 0, laid_ms = 0;
    ge::detail::ThinLaw thins;  // over the last second before `until_ms`; `over_s` 0: not at all
    int32_t breaks = 0;         // how many times over it may yet break as it strikes
    int32_t ribbon = -1;
    int32_t number = 0;                           // no other piece's
    int32_t fire_from_ms = 0, fire_until_ms = 0;  // it burns down between them; alike: not alight
    std::array<float, 3> rise{0, 0, 1};           // the way its flames go: up, or behind it
    RtcwLanding lands = RtcwLanding::kSilent;     // how its first landing sounds; then silent
    bool wet = false;                             // it trails blood, until it first lands
    bool hurts = false;                           // who it falls upon, once
    bool smokes = false;                          // a spent tube (rtcw_spent.hpp)
  };
  ge::classic::RtcwRelease release = ge::classic::RtcwRelease::kSingle;
  RtcwEffects effects{};                       // the player's, as of this frame
  std::unordered_map<int32_t, int32_t> heard;  // by entity: the turn last told
  std::vector<Thrown> thrown;
  std::vector<Piece> pieces;
  int32_t numbered = 0;          // pieces so far
  int32_t stained_ms = -100000;  // when a hit last left a stain
  std::vector<RtcwStreak> streaks;
  std::vector<RtcwRing> rings;
  std::vector<RtcwSlick> slicks;
  std::vector<RtcwLeaking> leaks;
  std::vector<RtcwMarkAsked> marks;
  std::vector<RtcwEffectSound> sounds;  // the frame's
  int32_t struck = 0;                   // the frame's stones upon the player's head
  int32_t now_ms = -1;
  int32_t wrecks_ms = -1;  // when the wrecks were last stepped
  int32_t smoked_ms = -1;  // and what is spent
};

// All that flies or lies about let go, as the clock jumped; the settings stay.
void forget_rtcw_hits(RtcwHits& hits);

// After the trails' own step: what is thrown this frame joins what they keep.
void step_rtcw_hits(RtcwHits& hits, RtcwTrails& trails, std::span<const RtcwSceneHit> told,
                    const RtcwHitWorld& world, int32_t now_ms, ge::core::Rng& dice);

// How much of a piece is still to be seen: all of it, till it thins out before it goes.
double rtcw_piece_left(const RtcwHits::Piece& piece, int32_t now_ms);

// How strong its flames are: they only burn down.
float rtcw_piece_fire(const RtcwHits::Piece& piece, int32_t now_ms);

// The sparks and the smoke of what is broken.
void step_rtcw_wrecks(RtcwHits& hits, RtcwTrails& trails, std::span<const RtcwSceneWreck> wrecks,
                      int32_t now_ms, ge::core::Rng& dice);

// A slick's corners, flat on the floor.
void rtcw_slick_corners(const RtcwSlick& slick, int32_t now_ms, float (&out)[4][3]);

// A streak as the eye sees it: its corners at the far end left and right, then the near end
// right and left.
void rtcw_streak_corners(const RtcwStreak& streak, const RtcwGlowEye& eye, int32_t now_ms,
                         float (&out)[4][3]);

}  // namespace shooters_edge::client
