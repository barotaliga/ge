// UNDER THE WALL AND UP (`harmout`): a pool of slime or lava with no bank he can get onto from its
// surface may still have a way out along its bed (e3m1's under the bridge: a passage at the foot of
// its north wall to a ledge behind it). The pool is searched outward from him, a stride at a time,
// for the nearest place at a surface from which dry floor can be climbed onto, and the swim there
// is kept. Before it he trod slime under the bridge for a minute until it had him.
//
// ge:summary The swim along a burning pool's bed to where a bank can be climbed onto
// ge:keywords harm-dive harmout slime lava dive underwater-passage swim-path way-out bank
// ge:skill shooterbots bots
// ge:test tests/shooterbots_harm_out_test.cpp
#pragma once

#include <functional>
#include <optional>
#include <vector>

#include "bot/brain/harm_out.hpp"
#include "shooter/usercmd.hpp"

namespace ge::shooterbots {

// The places from `at` to where he gets out, the bank last; empty: none within its reach. `wet`
// says whether a place is in a liquid, `clear` whether his box passes from one to the other.
std::vector<ge::shooter::Vec3f> dive_out(
    const NavGraph& g, const std::function<bool(ge::shooter::Vec3f, ge::shooter::Vec3f)>& clear,
    const std::function<bool(ge::shooter::Vec3f)>& wet, ge::shooter::Vec3f at);

// The same along the floor of it, by the nav's own links: the quickest way from the burning node by
// him to one that is dry, that one last; empty: none (e2m5's slime: under a bridge too high to
// climb onto, and out by a tunnel at its far end to a lift, 500 units off).
std::vector<ge::shooter::Vec3f> floor_out(
    const NavGraph& g, const std::function<bool(ge::shooter::Vec3f, ge::shooter::Vec3f)>& clear,
    ge::shooter::Vec3f at);

// Where he waits for the lift his way out ends on (at `end`) while it is raised, its top at `top`
// of it now: the floor nearest `self` that is not under it. None: it is down, or no lift. A plat
// stays up as long as he is in its shaft: he hung under e2m5's in the slime to the end of the map.
std::optional<ge::shooter::Vec3f> off_the_lift(const NavGraph& g,
                                               const std::function<float(const NavMover&)>& top,
                                               ge::shooter::Vec3f end, ge::shooter::Vec3f self);

// The keys and the view (`yaw`, `pitch`: turned a command's worth) of a swimmer at `self` along
// `way`, which gives up the places he has reached. False: nothing left of it.
bool dive_keys(std::vector<ge::shooter::Vec3f>& way, ge::shooter::Vec3f self, float& yaw,
               float& pitch, ge::shooter::MoveCmd& cmd);

}  // namespace ge::shooterbots
