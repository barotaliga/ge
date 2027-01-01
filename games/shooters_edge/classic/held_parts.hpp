// A HELD WEAPON OF THE THIRD MODEL FAMILY, JOINED FROM ITS PARTS into the one model a classic
// window draws in the hand. The third family keeps a weapon in several files beside each other:
// the weapon itself (`<w>.md3`), the hands that hold it (`<w>_hand.md3`), whose `tag_weapon`
// places the weapon in the view, and for some a barrel of its own (`<w>_barrel.md3`) hung on the
// weapon's `tag_barrel`. A classic window holds a weapon authored at the EYE, all of a piece
// (classic/enhance/weapons.hpp's `held_from_morph`), so a classic game whose rules fire a weapon
// of that family (classic remix's `cr_items q3`) draws it joined here:
//
//   content::OpenedModel joined;
//   if (ge::classic::held_parts(files, "models/weapons2/rocketl/rocketl.md3", joined, error)) ...
//
// - **The place**: the hands stand at the eye on their first frame (their rest), the weapon hung
//   on their `tag_weapon`, the barrel on the weapon's `tag_barrel`; every vertex is moved to where
//   it then stands, in the family's own axes (x forward, y left, z up), which are the eye's.
// - **One frame**: the weapon's first. The window's own hand kicks and bobs it; the barrel does
//   not turn.
// - **The compressed kind** (`v_<w>.mdc`, Return to Castle Wolfenstein's): up to nine pieces
//   (`_barrel`, `_barrel2`, ...), each hung on the hands' own tag of that name, which moves with
//   them, and the shot's frames after the rest by the weapon's `weapon.cfg` (its first run the
//   rest, its third the shot), so a bolt slides and the hands jolt as the weapon fires.
// - **One picture**: each surface's own picture laid in a band of its own, one under another, the
//   surface's texture coordinates moved into its band. A surface whose coordinates run past the
//   picture's edge (a pattern repeated along it) has the picture repeated in its band as often as
//   they run (8 times each way at most; past that a coordinate reads the band's edge). A
//   surface's picture is the first it names: a script's material by that name drawn by its first
//   stage's picture (`book`: the game's materials, content/materials.hpp), else the picture of
//   that name (`content::open_picture`). A material that only adds light over what is behind it
//   (its first stage blended one to one) hides nothing, so its surface is left out. A surface
//   whose picture the files lack is a grey band.
//
// ge:summary A third-family weapon joined from its weapon, hands and barrel files, at the eye
// ge:keywords held_parts held-weapon view-model md3 mdc third-family tag_weapon tag_barrel hands
// ge:keywords cr_items remix q3-weapon joined-model atlas at-eye
// ge:skill classic morph
// ge:test tests/classic_held_parts_test.cpp
#pragma once

#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "bsp/material.hpp"
#include "morph/skin_file.hpp"
#include "morph/tags.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/open.hpp"

namespace ge::classic {

// One part of a joined model: its model, the pictures its surfaces wear (null: each surface's own
// first material), and at each joined frame its own frame and where it stands (the last of each
// holds for the frames past it).
struct JoinedPart {
  const morph::Model* model = nullptr;
  const morph::SkinFile* skin = nullptr;
  std::vector<int> frames;
  std::vector<morph::TagPose> places;
  // A body: drawn from its own pictures, whole where its materials show nothing through them. When
  // every surface of it only adds light (a skeleton drawn as an X-ray), it is drawn from that
  // light's picture with the picture's dark cut away, not left out.
  bool body = false;
};

// `parts` joined into one model of `names.size()` frames named so (form morph, `skins[0]` the
// one picture, each surface's picture in a band of its own as above). False when no surface is
// drawn.
bool join_parts(const content::SearchPath& files, std::span<const JoinedPart> parts,
                std::span<const std::string> names, content::OpenedModel& out, std::string& error,
                const bsp::MaterialBook* book = nullptr);

// Whether `name` is a weapon this joins (a third-family model, `.md3` or `.mdc`).
bool joins_parts(std::string_view name);

// The rules the scripts of a weapon's game are read by, from its file's kind: the compressed kind's
// use words the other kind's reader refuses, and a refused material leaves its surface grey.
bsp::MaterialOptions joined_material_options(std::string_view name);

// The picture a surface naming `material` is drawn with: its script's first stage's (`book`, when
// given, defines it), else the name as it stands.
std::string surface_picture(const bsp::MaterialBook* book, const std::string& material);

// The weapon `name` ("models/weapons2/railgun/railgun.md3") and its hands, and its barrel when the
// files hold one, joined at the eye into `out` (form morph, the rest and then the shot's frames
// where the weapon has them, played at `*fire_fps` a second (0: none), `skins[0]` the one picture;
// `book` the game's materials, or null). False with `error` empty when the files do not
// hold the weapon, else with why it was not joined (its hands missing, a part that does not read).
bool held_parts(const content::SearchPath& files, std::string_view name, content::OpenedModel& out,
                std::string& error, const bsp::MaterialBook* book = nullptr,
                double* fire_fps = nullptr);

}  // namespace ge::classic
