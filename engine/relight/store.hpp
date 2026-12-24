// A LIGHT FIELD AS BYTES: what a game keeps beside a map so its lamps are asked once, not at every
// start. The rest and the links are kept as the GPU reads them (nine bits a colour at one exponent,
// ten bits a weight), so a field read back draws the same picture as the one written, and written
// again gives the same bytes. The numbers are small and alike: a zstd pass over them (vfs/zstd.hpp)
// is worth its time.
//
// A reader refuses bytes that are cut short, changed, of another version, or not of the scene it is
// asked about, and says which. What a file is FOR (the map, the Spec) is the caller's to name: put
// both in its key.
//
// ge:summary The light field written to bytes and read back, refusing damage and other versions
// ge:keywords relight write_field read_field cache store file field-bytes checksum version
// ge:keywords pack_light rgb9e5 shared-exponent pack_link_weight
// ge:skill render
// ge:test tests/relight_store_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "relight/field.hpp"

namespace ge::relight {

// One more whenever a field's meaning or the solver's answer changes: a kept field is then refused
// and worked out again.
inline constexpr uint32_t kFieldVersion = 10;

std::vector<uint8_t> write_field(const Field& field);
// False with `why` (what is wrong and what to do) and `field` empty.
bool read_field(std::span<const uint8_t> bytes, const bake::Scene& scene, Field& field,
                std::string& why);

// Three floats at one exponent, as the GPU's rgb9e5ufloat, and back.
uint32_t pack_light(const float c[3]);
void unpack_light(uint32_t packed, float c[3]);
// A link's weight in ten bits, to a half: a tile that fills more of a corner's view is held to it.
uint32_t pack_link_weight(float weight);
float unpack_link_weight(uint32_t packed);

}  // namespace ge::relight
