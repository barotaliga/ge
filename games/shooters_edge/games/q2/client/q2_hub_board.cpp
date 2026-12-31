// Quake II's scoreboard for the hub: q2_hub_board.hpp.
//
// ge:summary Quake II's scoreboard for the hub: a record's rows as a layout program, run to items
// ge:keywords q2 hub scoreboard score-blocks ctf-board layout-program hub_board
// ge:skill net ui
// ge:test tests/shooters_edge_q2_hub_board_test.cpp
#include "shooters_edge/games/q2/client/q2_hub_board.hpp"

#include <algorithm>
#include <vector>

#include "shooters_edge/games/q2/hud/q2_layout.hpp"
#include "shooters_edge/games/q2/hud/q2_score_blocks.hpp"

namespace shooters_edge::client {

namespace gn = ge::net;

namespace {

constexpr HubBoardPicture kPictures[] = {
    {"grunt", "players/male/grunt_i.pcx"}, {"ctfsb1", "pics/ctfsb1.pcx"},
    {"ctfsb2", "pics/ctfsb2.pcx"},         {"num_0", "pics/num_0.pcx"},
    {"num_1", "pics/num_1.pcx"},           {"num_2", "pics/num_2.pcx"},
    {"num_3", "pics/num_3.pcx"},           {"num_4", "pics/num_4.pcx"},
    {"num_5", "pics/num_5.pcx"},           {"num_6", "pics/num_6.pcx"},
    {"num_7", "pics/num_7.pcx"},           {"num_8", "pics/num_8.pcx"},
    {"num_9", "pics/num_9.pcx"},           {"num_minus", "pics/num_minus.pcx"},
};

constexpr int kNamed = 256;       // the players a layout's block can name
constexpr int kScreenColumn = 6;  // the blocks in a screen's column
constexpr size_t kWhole = 65536;  // letters: a page has no packet to fit
constexpr int kBanner[2] = {24, 25}, kCaptures[2] = {18, 20};  // stats of ours, any free ones
constexpr const char* kBanners[2] = {"ctfsb1", "ctfsb2"};

int side_of(const gn::StatusPlayer& p) { return p.team == "red" ? 0 : p.team == "blue" ? 1 : -1; }

std::string_view string_at(const void* ctx, int index) {
  const auto& names = *static_cast<const std::vector<std::string>*>(ctx);
  if (index == hud::kLayoutImages + 1 || index == hud::kLayoutImages + 2)
    return kBanners[index - hud::kLayoutImages - 1];
  const int n = index - hud::kLayoutSkins;
  return n >= 0 && n < static_cast<int>(names.size()) ? names[static_cast<size_t>(n)]
                                                      : std::string_view{};
}

bool layout(const gn::Status& s, const HubBoardArt& art, ge::hub::BoardSheet& out) {
  std::vector<const gn::StatusPlayer*> order;
  for (const gn::StatusPlayer& p : s.players)
    if ((p.flags & gn::kPlayerViewer) == 0 && order.size() < kNamed) order.push_back(&p);
  std::stable_sort(order.begin(), order.end(),
                   [](const auto* a, const auto* b) { return a->score > b->score; });
  const auto watches = [](const gn::StatusPlayer* p) {
    return (p->flags & gn::kPlayerSpectator) != 0;
  };
  if (std::all_of(order.begin(), order.end(), watches)) return false;
  const bool sides = !s.teams.empty() && std::all_of(order.begin(), order.end(), [&](auto* p) {
    return watches(p) || side_of(*p) >= 0;
  });

  std::vector<std::string> names;  // by the number a program calls him by: his place in the order
  hud::Q2CtfBoard ctf;
  std::vector<hud::Q2ScoreBlock> blocks;
  int16_t stats[hud::kLayoutStats] = {};
  for (const gn::StatusPlayer* p : order) {
    const int n = static_cast<int>(names.size());
    names.push_back(p->name + "\\male/grunt");
    if (!sides) {
      if (!watches(p))
        blocks.push_back(
            {.client = n, .score = p->score, .ping = p->ping_ms, .minutes = p->minutes});
      continue;
    }
    const hud::Q2CtfRow row{.client = n, .score = p->score, .ping = p->ping_ms};
    if (watches(p)) {
      ctf.watching.push_back(row);
      continue;
    }
    const auto side = static_cast<size_t>(side_of(*p));
    ctf.sides[side].push_back(row);
    ctf.frags[side] += p->score;
  }
  std::string program;
  if (sides) {
    for (size_t k = 0; k < 2; k++) {
      ctf.banner[k] = kBanner[k];
      ctf.captures[k] = kCaptures[k];
      stats[kBanner[k]] = static_cast<int16_t>(k + 1);
    }
    for (const gn::StatusTeam& t : s.teams)
      if (t.name == "red" || t.name == "blue")
        stats[kCaptures[t.name == "red" ? 0 : 1]] =
            static_cast<int16_t>(std::clamp(t.score, -999, 999));
    program = hud::q2_ctf_board(ctf, kNamed, kWhole, kWhole);
  } else {
    const int half = (static_cast<int>(blocks.size()) + 1) / 2;
    program = hud::q2_score_blocks(blocks, std::max(kScreenColumn, half), kWhole);
  }

  hud::LayoutInput in;
  in.program = program;
  in.stats = stats;
  in.string = string_at;
  in.ctx = &names;
  std::vector<hud::LayoutOp> ops;
  hud::run_layout(in, ops);
  const bool minutes = says_minutes(s);
  for (hud::LayoutOp& op : ops) {
    ge::hub::BoardItem i;
    i.x = static_cast<float>(op.x), i.y = static_cast<float>(op.y);
    if (op.kind == hud::LayoutOp::Kind::text) {
      if (!minutes && !sides && !op.alt && op.text.starts_with("Time:")) continue;
      i.text = std::move(op.text);
      i.alt = op.alt;
    } else if (op.kind == hud::LayoutOp::Kind::picture) {
      const std::string file = hud::layout_picture_path(op.name);
      const auto* known = std::find_if(std::begin(kPictures), std::end(kPictures),
                                       [&](const HubBoardPicture& p) { return p.file == file; });
      if (known == std::end(kPictures)) continue;
      const auto size = art.pictures.find(known->name);
      if (size == art.pictures.end()) continue;
      i.kind = ge::hub::BoardItem::Kind::picture;
      i.text = known->name;
      i.w = size->second.w, i.h = size->second.h;
    } else {
      continue;
    }
    out.items.push_back(std::move(i));
  }
  cut_sheet(out, 8, 320);
  return true;
}

}  // namespace

const HubBoard kQ2HubBoard{.layout = layout, .pictures = kPictures};

}  // namespace shooters_edge::client
