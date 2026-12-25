// HOW BIG A LAMP REALLY IS. A map says a lamp as a point, set a little way before the panel, the
// tube or the flame that shines. Taken at its word it is a bulb nobody sees: its mirror image lies
// on the floor and the ceiling as a round hot spot, and an item under it throws a hard shadow. A
// point stood off a face by half a metre stands for a panel about that big, so that is the size it
// is given: its shadows and its highlights spread as the panel's would. How far its light carries
// does not change: only a lamp whose near limit (`bake::Light::core`) is wider than itself is
// widened, and never past that. A spot is an aimed beam and no panel: it keeps its own size.
//
// AND WHAT COLOUR. Maps set a plain lamp into a torch to make it brighter. Two lamps in one place
// are one flame, so the plain one takes the hue of the one that has most, as bright as it was.
//
// ge:summary Sizes a lamp stated as a point by the face it hangs before; one hue a flame
// ge:keywords relight lamp size radius fixture panel spotlight highlight hot-spot soft-shadow
// ge:keywords torch flame hue warm cold-light
// ge:skill render
// ge:test tests/relight_field_test.cpp
#pragma once

#include <vector>

#include "bake/scene.hpp"

namespace ge::relight {

struct Fixture {
  float radius = 0, colour[3] = {0, 0, 0};  // as bake::Light has them
};

// One a lamp; its own numbers where nothing changes them.
std::vector<Fixture> find_fixtures(const bake::Scene& scene);
void fit_lamp(const Fixture& f, bake::Light& l);

}  // namespace ge::relight
