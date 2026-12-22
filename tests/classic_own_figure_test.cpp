// A player figure of our own (games/shooters_edge/classic/own_figure.hpp): the built warden read
// from the content folder and held to the shape the game's animation numbers need, its parts, its
// hands, its dyes, and the models it stands in for; and what a wrong file is refused for.
//
// ge:summary Tests our own player figure: frames, box, parts, hands, dyes, stand-ins, refusals
// ge:keywords test own-figure warden r_player_model frames hull hands dye stand-in h_player
// ge:skill classic testing
#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "check.hpp"
#include "shooters_edge/classic/own_figure.hpp"

namespace cl = ge::classic;
namespace mo = ge::morph;

namespace {

const cl::OwnFigure& warden() {
  std::string error;
  const cl::OwnFigure* f = cl::own_figure("warden", &error);
  CHECK_MSG(f != nullptr, error);
  static const cl::OwnFigure none;
  return f != nullptr ? *f : none;
}

double middle(const mo::Model& m, const std::vector<uint32_t>& of, size_t frame, size_t axis) {
  double sum = 0;
  for (const uint32_t v : of) sum += m.frames[frame].positions[size_t(v) * 3 + axis];
  return sum / double(std::max<size_t>(1, of.size()));
}

const cl::OpenModel kNoPack = [](std::string_view, mo::Model&) { return false; };

}  // namespace

TEST(its_frames_are_the_games_in_the_games_order) {
  CHECK(cl::own_frame_count() == 143);
  const mo::Model& m = warden().body;
  CHECK(m.frames.size() == 143);
  if (m.frames.size() != 143) return;
  const std::pair<size_t, const char*> named[] = {
      {0, "axrun1"},     {12, "stand1"},    {17, "axstnd1"},   {41, "axdeth1"}, {102, "deathe9"},
      {103, "nailatt1"}, {107, "rockatt1"}, {113, "shotatt1"}, {142, "axattd6"}};
  for (const auto& [at, name] : named) CHECK_MSG(m.frames[at].name == name, m.frames[at].name);
  for (size_t i = 0; i < m.frames.size(); i++)
    CHECK(m.frames[i].group == int(i) && m.frames[i].interval == 0);
}

TEST(it_stands_in_the_players_box_and_lies_down_dead) {
  const cl::OwnFigure& f = warden();
  if (f.body.frames.size() != 143) return;
  const mo::Frame& stand = f.body.frames[f.parts.stand];
  CHECK(std::fabs(stand.min[2] + 24) < 1.0f);     // the soles on the floor
  CHECK(stand.max[2] > 26 && stand.max[2] < 32);  // the head inside the box
  for (const size_t last :
       {size_t{49}, size_t{60}, size_t{69}, size_t{84}, size_t{93}, size_t{102}}) {
    const mo::Frame& dead = f.body.frames[last];
    CHECK_MSG(dead.max[2] < 8 && dead.min[2] > -27, dead.name);  // down, and not under the floor
  }
}

TEST(its_hands_hold_the_gun_in_front_of_it) {
  const cl::OwnFigure& f = warden();
  if (f.body.frames.size() != 143) return;
  CHECK(!f.parts.rear_hand.empty() && !f.parts.front_hand.empty());
  const size_t s = f.parts.stand;
  CHECK(middle(f.body, f.parts.front_hand, s, 0) > middle(f.body, f.parts.rear_hand, s, 0));
  // The parts share the model: every vertex in one, all three there.
  CHECK(f.parts.piece_of.size() == f.body.vertex_count());
  for (const int part : {0, 1, 2})
    CHECK(std::count(f.parts.piece_of.begin(), f.parts.piece_of.end(), part) > 0);
}

TEST(its_picture_carries_the_two_dyes) {
  const cl::OwnFigure& f = warden();
  size_t shirt = 0, pants = 0;
  for (const uint8_t m : f.marks) {
    shirt += (m & 0xc0) == cl::kOwnShirt;
    pants += (m & 0xc0) == cl::kOwnPants;
  }
  CHECK(shirt * 20 > f.marks.size() && pants * 20 > f.marks.size());
  // A palette of rows by their number: a dyed texel takes its row, and a row from 8 up reads
  // backwards.
  std::vector<uint8_t> palette(768);
  for (size_t i = 0; i < 256; i++) palette[i * 3] = uint8_t(i);
  const std::vector<uint8_t> rgba = cl::dyed_picture(f, palette, 4, 13);
  CHECK(rgba.size() == f.picture.rgba.size());
  for (size_t i = 0; i < f.marks.size(); i++) {
    const int step = f.marks[i] & 15, region = f.marks[i] & 0xc0;
    if (region == cl::kOwnShirt) CHECK(rgba[i * 4] == 4 * 16 + step);
    if (region == cl::kOwnPants) CHECK(rgba[i * 4] == 13 * 16 + 15 - step);
  }
}

// Open sky lights a figure to twice his picture: painted brighter than the game's walls he
// bleaches.
TEST(its_picture_is_as_dark_as_the_games_walls) {
  const cl::OwnFigure& f = warden();
  double sum = 0;
  size_t own = 0;
  for (size_t i = 0; i < f.marks.size(); i++) {
    const uint8_t* c = &f.picture.rgba[i * 4];
    const bool unread = c[0] == 28 && c[1] == 24 && c[2] == 22;
    if ((f.marks[i] & 0xc0) == cl::kOwnShirt || (f.marks[i] & 0xc0) == cl::kOwnPants || unread)
      continue;
    sum += 0.3 * c[0] + 0.59 * c[1] + 0.11 * c[2];
    own++;
  }
  CHECK(own > 0 && sum / double(own) > 30 && sum / double(own) < 55);
}

TEST(a_figure_far_off_is_drawn_from_a_smaller_picture) {
  const cl::OwnFigure& f = warden();
  if (f.marks.empty()) return;
  // Each half the one before, the dyes kept: the shirt's and the pants' shares and mean tones.
  const auto dye = [](const std::vector<uint8_t>& marks, uint8_t region) {
    double n = 0, tone = 0;
    for (const uint8_t m : marks)
      if ((m & 0xf0) == region) n++, tone += m & 15;
    return std::pair{n / double(marks.size()), n > 0 ? tone / n : 0};
  };
  int width = f.picture.width;
  for (const cl::OwnPicture& p : f.smaller) {
    width /= 2;
    CHECK(p.image.width == width && p.marks.size() == size_t(width) * size_t(p.image.height));
    CHECK(p.image.rgba.size() == p.marks.size() * 4);
    for (const uint8_t region : {cl::kOwnShirt, cl::kOwnPants}) {
      const auto [share, tone] = dye(p.marks, region);
      const auto [was, tone_was] = dye(f.marks, region);
      CHECK(std::fabs(share - was) < 0.05 && std::fabs(tone - tone_was) < 0.5);
    }
  }
  // Close by the whole picture, across a hall the smallest, a step for each doubling between.
  CHECK(f.texels_a_metre > 200 && f.texels_a_metre < 900);
  CHECK(cl::own_picture_step(400, 400) == 0 && cl::own_picture_step(400, 200) == 1);
  CHECK(cl::own_picture_step(400, 100) == 2 && cl::own_picture_step(400, 5) == 3);
}

TEST(it_stands_in_for_what_is_made_from_the_figure) {
  const cl::OwnFigure& f = warden();
  if (f.body.frames.size() != 143) return;
  mo::Model m;
  bool own = false;
  CHECK(cl::own_figure_model(f, "progs/player.mdl", kNoPack, m, &own) && own);
  CHECK(m.vertex_count() == f.body.vertex_count());
  CHECK(cl::own_figure_model(f, "progs/vwplayer.mdl", kNoPack, m, &own) && own);
  CHECK(m.vertex_count() < f.body.vertex_count() && m.frames.size() == 143);
  CHECK(cl::own_figure_model(f, "progs/w_axe.mdl", kNoPack, m, &own) && own);
  CHECK(cl::own_figure_model(f, "progs/h_player.mdl", kNoPack, m, &own) && own);
  CHECK(m.frames.size() == 1 && std::fabs(m.frames[0].min[2]) < 1e-3f);
  CHECK(!cl::own_figure_model(f, "progs/w_rock.mdl", kNoPack, m, &own));  // no pickup in the pack
  // The game's other models keep their own pictures.
  own = true;
  CHECK(!cl::own_figure_model(f, "progs/armor.mdl", kNoPack, m, &own) && !own);
  CHECK(f.unarmed.vertex_count() < f.body.vertex_count() && f.unarmed.frames.size() == 143);
}

TEST(a_wrong_name_or_file_is_refused_with_a_reason) {
  std::string error;
  CHECK(cl::own_figure("classic", &error) == nullptr && error.empty());
  CHECK(cl::own_figure("", &error) == nullptr && error.empty());
  CHECK(cl::own_figure("../warden", &error) == nullptr && !error.empty());
  error.clear();
  CHECK(cl::own_figure("nobody", &error) == nullptr && error.find("nobody") != std::string::npos);
  cl::OwnFigure out;
  CHECK(!cl::make_own_figure({}, "bare", &out, &error) && error.find("next:") != std::string::npos);
}
