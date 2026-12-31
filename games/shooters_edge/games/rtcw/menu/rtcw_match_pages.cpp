// A multiplayer match's own pages run: rtcw_match_pages.hpp.
//
// ge:summary Return to Castle Wolfenstein's side, class and weapon page: its words, picks and lists
// ge:keywords rtcw multiplayer rtcw_match_pages match-pages limbo pick-side class-setup limbo-chat
// ge:skill ui gen3
// ge:test tests/rtcw_match_pages_test.cpp
#include "shooters_edge/games/rtcw/menu/rtcw_match_pages.hpp"

#include <algorithm>
#include <utility>

#include "gen3/keys.hpp"
#include "gen3/text.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_language.hpp"

namespace shooters_edge::menu {

namespace gn = ge::gen3;

namespace {

constexpr std::string_view kArt = "ui_mp/assets/";
constexpr const char* kNoPicture = "menu/art/unknownmap";
constexpr std::string_view kGoalPicture = "window_objectivePic";

// The files' settings that the pages keep themselves.
constexpr std::string_view kPart = "ui_limboOptions", kPartBefore = "ui_limboPrevOptions",
                           kGoalsUp = "ui_limboObjective", kGoalText = "ui_objective",
                           kGunName = "ui_weapon", kName = "ui_name", kTyped = "ui_cmd",
                           kWatches = "ui_isSpectator";
enum Part : uint8_t { kSides, kClasses, kArms, kSpawns };  // what the page's corner shows

constexpr float kSpawnFeeder = 0x11, kSoldierFeeder = 0x12, kLieutenantFeeder = 0x13;
constexpr int32_t kChatOwner = 259;
constexpr float kChatWide = 410, kChatLine = 9;

struct Gun {
  int32_t number;
  std::string_view name, picture;
};
constexpr Gun kGuns[] = {{3, "MP 40", "weapon_mp40"},
                         {4, "Thompson", "weapon_thompson"},
                         {5, "Sten", "weapon_sten"},
                         {6, "Mauser", "weapon_mauser"},
                         {8, "Panzerfaust", "weapon_panzerfaust"},
                         {9, "Venom", "weapon_venom"},
                         {10, "Flamethrower", "weapon_flamethrower"}};
constexpr int32_t kLieutenantGuns = 3;

struct Side {
  int32_t side;
  std::string_view word, name, button, flag, figure, pistol, grenade;
  size_t gun;  // its own, a row of kGuns
};
constexpr Side kTheSides[] = {
    {hud::kRtcwAxis, "red", "Axis", "window_axisTeamButton", "multi_axisflag", "axis_",
     "weapon_luger", "weapon_grenade_ger", 0},
    {hud::kRtcwAllies, "blue", "Allied", "window_alliedTeamButton", "multi_alliedflag", "allied_",
     "weapon_colt1911", "weapon_grenade", 1},
    {hud::kRtcwWatchers, "s", "Spectator", "window_specTeamButton", "multi_spectator", "",
     "weapon_colt1911", "weapon_grenade", 1}};

struct Class {
  RtcwPlayAs play_as;
  int32_t file_number;  // the files' own number for it
  std::string_view word, button, figure, call, items[2];
};
constexpr Class kTheClasses[] = {{RtcwPlayAs::soldier,
                                  1,
                                  "soldier",
                                  "window_classSoldierButton",
                                  "soldier",
                                  "IamSoldier",
                                  {"item_none", "item_none"}},
                                 {RtcwPlayAs::medic,
                                  2,
                                  "medic",
                                  "window_classMedicButton",
                                  "medic",
                                  "IamMedic",
                                  {"weapon_syringe", "weapon_medheal"}},
                                 {RtcwPlayAs::engineer,
                                  4,
                                  "engineer",
                                  "window_classEngrButton",
                                  "eng",
                                  "IamEngineer",
                                  {"weapon_pliers", "weapon_dynamite"}},
                                 {RtcwPlayAs::lieutenant,
                                  3,
                                  "lieutenant",
                                  "window_classLieutButton",
                                  "lt",
                                  "IamLieutenant",
                                  {"weapon_smokegrenade", "weapon_ammo"}}};

const Side& side_of(int32_t side) {
  for (const Side& s : kTheSides)
    if (s.side == side) return s;
  return kTheSides[0];
}

const Class& class_of(RtcwPlayAs play_as) {
  for (const Class& c : kTheClasses)
    if (c.play_as == play_as) return c;
  return kTheClasses[0];
}

const Gun& gun_of(const RtcwMatchPick& pick) {
  for (const Gun& g : kGuns)
    if (g.number == pick.gun) return g;
  return kGuns[side_of(pick.side).gun];
}

std::string art(std::string_view name) { return std::string(kArt).append(name).append(".tga"); }

// A list's rows: how many guns a class picks among; 0 for one that takes its side's.
int32_t guns_for(float feeder) {
  if (feeder == kSoldierFeeder) return int32_t(std::size(kGuns));
  return feeder == kLieutenantFeeder ? kLieutenantGuns : 0;
}

bool is_film(std::string_view name) {
  constexpr std::string_view kEnd = ".roq";
  return name.size() > kEnd.size() && gn::same_text(name.substr(name.size() - kEnd.size()), kEnd);
}

// Its lines at most `kChatWide` wide, ended at blanks.
std::vector<std::string> folded(const std::string& text, const gn::MenuFonts& fonts, float scale,
                                int32_t font) {
  std::vector<std::string> lines(1);
  size_t at = 0;
  while (at < text.size()) {
    const size_t end = std::min(text.find(' ', at), text.size());
    const std::string word = text.substr(at, end - at);
    std::string longer = lines.back();
    if (!longer.empty()) longer += ' ';
    longer += word;
    if (!lines.back().empty() && float(fonts.width(longer, scale, font)) > kChatWide)
      lines.push_back(word);
    else
      lines.back() = std::move(longer);
    at = end + 1;
  }
  return lines;
}

}  // namespace

int8_t RtcwMatchPick::setup() const {
  constexpr int32_t kClassAt = 4, kSideAt = 6;  // the gun's bits under them; one side bit always
  const int32_t team = side - hud::kRtcwAxis;
  return int8_t(uint8_t(gun | int32_t(play_as) << kClassAt | team << kSideAt | 1 << kSideAt));
}

RtcwMatchPick RtcwMatchPick::kept(const std::string& team, const std::string& type,
                                  const std::string& weapon) {
  RtcwMatchPick p;
  p.side = side_of(gn::read_int(team) + hud::kRtcwAxis).side;
  p.play_as = class_of(RtcwPlayAs(std::clamp(gn::read_int(type), 0, 3))).play_as;
  p.gun = gn::read_int(weapon);
  if (std::ranges::find(kGuns, p.gun, &Gun::number) == std::end(kGuns)) p.gun = 0;
  return p;
}

std::string RtcwMatchPick::asks() const {
  std::string ask = "team ";
  ask.append(side_of(side).word).append(" ").append(std::to_string(int32_t(play_as)));
  ask.append(" ").append(std::to_string(gun));
  return ask.append(" 0 0 1");  // the pistol and the item are the class's
}

RtcwMatchPages::RtcwMatchPages(RtcwMatchPagesHost host)
    : film_(std::move(host.film)),
      picked_(std::move(host.picked)),
      set_out_(std::move(host.menus.set)),
      command_(host.menus.command),
      setting_out_(std::move(host.frame.setting)),
      frame_(frame_of(std::move(host.frame))),
      stage_(
          set_, frame_, host_of(std::move(host.menus)),
          {.star_names = true, .side_steps = true, .middle_enters = true, .outside_keeps = true}) {}

gn::MenuFrame RtcwMatchPages::frame_of(gn::MenuFrame frame) {
  frame.fonts = &fonts_;
  frame.globals = &set_.globals;
  frame.setting = [this](std::string_view name) { return setting(name); };
  frame.rows = [this](float feeder) {
    if (feeder == kSpawnFeeder) return texts_ ? int32_t(texts_->spawns.size()) + 1 : 1;
    return guns_for(feeder);
  };
  frame.cell = [this](float feeder, int32_t row, int32_t /*column*/) -> gn::MenuCell {
    if (row >= 0 && row < guns_for(feeder)) {
      const Gun& gun = kGuns[size_t(row)];
      return {.text = hud::rtcw_say(gun.name), .picture = art(gun.picture)};
    }
    if (feeder != kSpawnFeeder || row < 0) return {};
    if (row == 0) return {.text = hud::rtcw_say("Auto Pick"), .picture = {}};
    const bool known = texts_ && size_t(row) <= texts_->spawns.size();
    return {.text = known ? hud::rtcw_say(texts_->spawns[size_t(row) - 1]) : std::string(),
            .picture = {}};
  };
  return frame;
}

gn::MenuHost RtcwMatchPages::host_of(gn::MenuHost menus) {
  menus.set = [this](std::string_view name, const std::string& value) { keep(name, value); };
  menus.chosen = [this](float feeder, int32_t row) { chosen(feeder, row); };
  menus.word = [this](const std::string& word, gn::MenuArgs& args, gn::MenuSpot /*from*/) {
    std::string ask;
    if (!gn::same_text(word, "uiscript") || !args.text(ask)) return false;
    for (const Word& w : words()) {
      if (!gn::same_text(w.name, ask)) continue;
      (this->*w.run)(args);
      return true;
    }
    return false;
  };
  return menus;
}

std::string RtcwMatchPages::setting(std::string_view name) const {
  std::string low(name);
  for (char& c : low) c = char(gn::lower_letter(c));
  if (const auto kept = own_.find(low); kept != own_.end()) return kept->second;
  return setting_out_ ? setting_out_(name) : std::string();
}

void RtcwMatchPages::keep(std::string_view name, std::string value) {
  std::string low(name);
  for (char& c : low) c = char(gn::lower_letter(c));
  own_[std::move(low)] = std::move(value);
}

bool RtcwMatchPages::read(const gn::ScriptOpen& open, std::string* why) {
  set_ = {};
  fonts_ = {};
  own_.clear();
  gn::read_menu_list(kRtcwMatchPages, open, gn::later_menu_words(open), set_);
  gn::open_menu_fonts(set_.globals, open, fonts_);
  if (why != nullptr && !set_.faults.empty()) *why = set_.faults.front();
  for (gn::Menu& menu : set_.menus) menu.visible = false;
  stage_.reset();
  sides_ = false;
  return gn::find_menu(set_, kRtcwSidePage) != nullptr;
}

void RtcwMatchPages::tell(std::shared_ptr<const hud::RtcwMatchTexts> texts,
                          std::span<const hud::RtcwSaidLine> chat) {
  texts_ = std::move(texts);
  if (sides_up()) chat_.assign(chat.begin(), chat.end());
}

bool RtcwMatchPages::open_sides(int32_t side) {
  if (gn::find_menu(set_, kRtcwSidePage) == nullptr) return false;
  stage_.close_all();
  side_now_ = side;
  if (side != 0) pick.side = side;
  if (setting(kPart).empty()) keep(kPart, "0");
  if (setting(kGoalsUp).empty()) keep(kGoalsUp, "0");
  keep(kWatches, side == hud::kRtcwWatchers ? "1" : "0");
  keep(kGunName, hud::rtcw_say(gun_of(pick).name));
  sides_ = true;
  return stage_.open(kRtcwSidePage);
}

bool RtcwMatchPages::open_messages(std::string_view list) {
  if (gn::find_menu(set_, list) == nullptr) return false;
  stage_.close_all();
  sides_ = false;
  return stage_.open(list);
}

void RtcwMatchPages::close() {
  stage_.close_all();
  sides_ = false;
}

void RtcwMatchPages::key(int32_t key, bool down) {
  if (key == gn::kKeyyEscape) {
    if (down) close();
    return;
  }
  stage_.key(key, down);
}

void RtcwMatchPages::advance(int32_t now_ms) {
  frame_.time_ms = now_ms;
  stage_.advance();
}

std::span<const RtcwMatchPages::Word> RtcwMatchPages::words() {
  using P = RtcwMatchPages;
  static constexpr Word kWords[] = {
      {"startMultiplayer", &P::word_done},   {"limboChat", &P::word_say},
      {"setObjective", &P::word_goal},       {"showObjectiveView", &P::word_first_view},
      {"wm_pickitem2", &P::word_pick},       {"setLimboOptionMenu", &P::word_part},
      {"showSpawnWindow", &P::word_spawns},  {"setWeaponPics", &P::word_arms},
      {"wm_sayPlayerClass", &P::word_class}, {"update", &P::word_name}};
  return kWords;
}

void RtcwMatchPages::word_name(Args& args) {
  std::string which;
  if (!args.text(which)) return;
  if (gn::same_text(which, "ui_GetName")) {
    keep(kName, setting_out_ ? setting_out_("name") : std::string());
  } else if (gn::same_text(which, "ui_SetName")) {
    const std::string name = setting(kName);
    if (set_out_ && !name.empty() && name != setting_out_("name")) set_out_("name", name);
  }
}

void RtcwMatchPages::word_pick(Args& args) {
  int32_t kind = 0, number = 0;
  if (args.whole(kind) && args.whole(number)) take(kind, number);
}

void RtcwMatchPages::take(int32_t kind, int32_t number) {
  constexpr int32_t kSidePicked = 1, kClassPicked = 2;
  const RtcwPlayAs before = pick.play_as;
  if (kind == kSidePicked) {
    pick.side = side_of(number).side;
  } else if (kind == kClassPicked) {
    for (const Class& c : kTheClasses)
      if (c.file_number == number) pick.play_as = c.play_as;
    if (pick.play_as == before) return show_pick();
  } else {
    return;
  }
  const size_t own = side_of(pick.side).gun;
  for (const float feeder : {kSoldierFeeder, kLieutenantFeeder})
    stage_.choose(feeder, int32_t(own), kRtcwSidePage);
  pick.gun = kGuns[own].number;
  show_pick();
}

void RtcwMatchPages::chosen(float feeder, int32_t row) {
  if (row >= 0 && row < guns_for(feeder)) {
    pick.gun = kGuns[size_t(row)].number;
    show_pick();
  } else if (feeder == kSpawnFeeder && row != spawn_) {
    spawn_ = row;
    if (command_) command_("cmd setspawnpt " + std::to_string(row));
  }
}

void RtcwMatchPages::word_part(Args& args) {
  if (int32_t part = 0; args.whole(part)) keep(kPart, std::to_string(part));
}

void RtcwMatchPages::word_spawns(Args& args) {
  int32_t on = 0;
  if (!args.whole(on)) return;
  const bool shown = gn::read_int(setting(kPart)) == kSpawns;
  if (shown == (on != 0)) return;
  if (!shown) keep(kPartBefore, setting(kPart));
  keep(kPart, shown ? setting(kPartBefore) : std::to_string(kSpawns));
}

void RtcwMatchPages::word_goal(Args& args) {
  if (int32_t goal = 0; args.whole(goal)) show_goal(goal);
}

void RtcwMatchPages::word_first_view(Args& /*args*/) {
  const bool goals = pick.side == hud::kRtcwWatchers;
  show("window_tab1", goals);
  show("window_tab2", !goals);
  keep(kGoalsUp, goals ? "1" : "0");
}

void RtcwMatchPages::word_arms(Args& /*args*/) { show_pick(); }

void RtcwMatchPages::word_class(Args& /*args*/) {
  if (command_) command_("VoiceTeamChat " + std::string(class_of(pick.play_as).call));
}

void RtcwMatchPages::word_say(Args& /*args*/) {
  std::string text = setting(kTyped);
  std::erase(text, '"');
  keep(kTyped, "");
  if (command_ && !text.empty()) command_("cmd say \"" + text + "\"");
}

void RtcwMatchPages::word_done(Args& /*args*/) {
  const Side& side = side_of(pick.side);
  const Class& play_as = class_of(pick.play_as);
  if (command_ && pick.side != hud::kRtcwWatchers) {
    std::string told = "limbomessage \"";
    told.append(side.name).append("\" \"").append(play_as.word).append("\" \"");
    command_(told.append(gun_of(pick).name).append("\""));
  }
  if (command_ && pick.side != side_now_) command_("cmd " + pick.asks());
  if (picked_) picked_();
  close();
}

void RtcwMatchPages::put_picture(std::string_view item, const std::string& picture) {
  gn::Menu* page = gn::find_menu(set_, kRtcwSidePage);
  if (page == nullptr) return;
  for (gn::MenuItem& i : page->items)
    if (gn::same_text(i.name, item)) i.background = picture;
}

void RtcwMatchPages::show(std::string_view item, bool on) {
  for (size_t m = 0; m < set_.menus.size(); ++m)
    if (gn::same_text(set_.menus[m].name, kRtcwSidePage)) stage_.show_items(m, item, on);
}

void RtcwMatchPages::show_goal(int32_t goal) {
  constexpr int32_t kButtons = 7;  // the overview's and six goals'
  const int32_t goals = texts_ ? int32_t(texts_->goals.size()) : 0;
  std::string text = texts_ ? texts_->about : std::string();
  std::string picture = texts_ ? texts_->picture : std::string();
  if (goal > 0 && goal <= goals) {
    const hud::RtcwGoal& g = texts_->goals[size_t(goal) - 1];
    text = g.full[pick.side == hud::kRtcwAllies ? 1 : 0];
    if (!g.picture.empty()) picture = g.picture;
  }
  text = hud::rtcw_say(text);
  std::ranges::replace(text, '*', '\n');
  keep(kGoalText, std::move(text));
  for (int32_t b = 0; b < kButtons; ++b) {
    const std::string name = "window_objectiveButton" + std::to_string(b);
    show(name, b <= goals);
    put_picture(name, art(b == goal ? "button_click" : "button"));
  }
  gn::Menu* page = gn::find_menu(set_, kRtcwSidePage);
  if (page == nullptr) return;
  const bool film = is_film(picture) && (!film_ || film_(picture));
  for (gn::MenuItem& i : page->items) {
    if (!gn::same_text(i.name, kGoalPicture)) continue;
    i.visible = true;
    i.fill = film ? gn::kMenuFillFilm : gn::kMenuFillPicture;
    i.film = film ? picture : std::string();
    i.background = picture.empty() || is_film(picture) ? kNoPicture : picture;
  }
}

void RtcwMatchPages::show_pick() {
  const Side& side = side_of(pick.side);
  const Class& play_as = class_of(pick.play_as);
  const bool watches = pick.side == hud::kRtcwWatchers;
  for (const Side& s : kTheSides)
    put_picture(s.button, art(s.side == side.side ? "button_click" : "button"));
  for (const Class& c : kTheClasses)
    put_picture(c.button, art(c.play_as == play_as.play_as ? "button_click" : "button"));
  put_picture("modelselection_flag", std::string(side.flag));
  put_picture("modelselection_model",
              watches ? std::string(side.flag) : std::string(side.figure).append(play_as.figure));
  const std::pair<std::string_view, std::string_view> kCarried[] = {
      {"window_knife_pic", "weapon_knife"},        {"window_pistol_pic", side.pistol},
      {"window_weapon_pic", gun_of(pick).picture}, {"window_grenade_pic", side.grenade},
      {"window_item1_pic", play_as.items[0]},      {"window_item2_pic", play_as.items[1]}};
  for (const auto& [item, picture] : kCarried) put_picture(item, art(picture));
  keep(kGunName, hud::rtcw_say(gun_of(pick).name));
  show("window_feeder_soldierweap", pick.play_as == RtcwPlayAs::soldier);
  show("window_feeder_lieutweap", pick.play_as == RtcwPlayAs::lieutenant);
  // Someone who only watches has no class to go on to.
  show("window_pickTeamNext", !watches);
  show("window_pickTeamNextCmd", !watches);
  show("window_pickTeamNextDisabled", watches);
  const int32_t part = gn::read_int(setting(kPart));
  if (watches && (part == kClasses || part == kArms)) keep(kPart, std::to_string(kSides));
}

void RtcwMatchPages::draw(std::vector<gn::MenuPiece>& out) const {
  std::vector<gn::MenuPiece> laid;
  stage_.draw(laid);
  for (gn::MenuPiece& piece : laid) {
    const bool chat = piece.kind == gn::MenuPieceKind::owner && piece.item != nullptr &&
                      piece.item->owner == kChatOwner;
    if (chat)
      chat_lines(out, piece);
    else
      out.push_back(std::move(piece));
  }
}

// What was said, the newest on the area's last row however little there is; what is said in more
// rows than are left above it is not shown.
void RtcwMatchPages::chat_lines(std::vector<gn::MenuPiece>& out, const gn::MenuPiece& at) const {
  size_t left = hud::kRtcwPageChatKept;
  for (auto said = chat_.rbegin(); said != chat_.rend(); ++said) {
    std::vector<std::string> rows = folded(said->text, fonts_, at.item->text_scale, at.item->font);
    if (rows.size() > left) return;
    left -= rows.size();
    float y = at.rect.y + at.text_y + kChatLine * float(left + 1);
    for (std::string& line : rows) {
      gn::MenuPiece& piece = out.emplace_back();
      piece.kind = gn::MenuPieceKind::text;
      piece.text.text = std::move(line);
      piece.text.x = at.rect.x + at.text_x;
      piece.text.y = y;
      piece.text.scale = at.item->text_scale;
      piece.text.font = at.item->font;
      piece.text.colour = at.colour;
      y += kChatLine;
    }
  }
}

}  // namespace shooters_edge::menu
