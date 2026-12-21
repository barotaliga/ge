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
  const std::pair<size_t, const char*> named[] = {{0, "axrun1"},   {12, "stand1"}, {17, "axstnd1"},
                                                  {41, "axdeth1"}, {102, "deathe9"}, {103, "nailatt1"},
                                                  {107, "rockatt1"}, {113, "shotatt1"}, {142, "axattd6"}};
  for (const auto& [at, name] : named) CHECK_MSG(m.frames[at].name == name, m.frames[at].name);
  for (size_t i = 0; i < m.frames.size(); i++)
    CHECK(m.frames[i].group == int(i) && m.frames[i].interval == 0);
}

TEST(it_stands_in_the_players_box_and_lies_down_dead) {
  const cl::OwnFigure& f = warden();
  if (f.body.frames.size() != 143) return;
  const mo::Frame& stand = f.body.frames[f.parts.stand];
  CHECK(std::fabs(stand.min[2] + 24) < 1.0f);           // the soles on the floor
  CHECK(stand.max[2] > 26 && stand.max[2] < 32);        // the head inside the box
  for (const size_t last : {size_t{49}, size_t{60}, size_t{69}, size_t{84}, size_t{93}, size_t{102}}) {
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
  ge::assets::Image half = f.picture;
  std::vector<uint8_t> marks = f.marks;
  cl::halve_own_picture(half, marks);
  CHECK(half.width * 2 == f.picture.width && marks.size() * 4 == f.marks.size());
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
  CHECK(!cl::own_figure_model(f, "progs/armor.mdl", kNoPack, m, &own));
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
