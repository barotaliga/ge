// Another game's drawer handed what is worn of it here (gpu_rtcw_lender.hpp).
//
// ge:summary Worn things sorted into the lending drawer's lists; its read kept apart from this one
// ge:keywords rtcw classic-remix lend_things lent-hand lent-hits guest-pictures entity-materials
// ge:skill render classic
// ge:test tests/rtcw_lender_test.cpp
#include "shooters_edge/games/rtcw/client/gpu_rtcw_lender.hpp"

#include <algorithm>
#include <optional>
#include <utility>

#include "assets/image.hpp"
#include "assets/tga.hpp"
#include "bsp/jpeg.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/games/rtcw/client/gpu_rtcw_worn_things.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_worn_looks.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_arms.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_items.hpp"
#include "vfs/search.hpp"

namespace shooters_edge::client {

namespace {

namespace ba = ge::bsp::app;
namespace gc = ge::classic;
using ge::shooter::Vec3f;

Vec3f vec(const float (&v)[3]) { return {v[0], v[1], v[2]}; }
Vec3f vec(const std::array<float, 3>& v) { return {v[0], v[1], v[2]}; }

// A picture's file under the packs of this game, or none.
std::optional<ge::assets::Image> guest_picture(const SearchPath& files, std::string_view name) {
  std::string stem(name);
  if (const size_t dot = stem.rfind('.'); dot != std::string::npos && dot + 4 == stem.size())
    stem.resize(dot);
  for (const std::string_view kind : {".tga", ".jpg", ".png"}) {
    const std::string path = stem + std::string(kind);
    const auto at = ge::vfs::find_below(files.vfs, path, files.guest_sources);
    std::vector<uint8_t> bytes;
    std::string why;
    if (!at || !ge::vfs::read(files.vfs, *at, &bytes, &why)) continue;
    std::optional<ge::assets::Image> image;
    if (kind == ".tga")
      image = ge::assets::decode_tga(
          bytes, &why,
          files.tga_from_bottom ? ge::assets::TgaRows::from_bottom : ge::assets::TgaRows::as_said);
    else if (kind == ".jpg")
      image = ge::bsp::decode_jpeg(bytes, &why);
    else
      image = ge::assets::decode_png(bytes);
    if (image && image->width > 0 && image->height > 0) return image;
  }
  return std::nullopt;
}

// While it stands, a scene in which no material and no picture is known by name.
class Unnamed {
 public:
  explicit Unnamed(ba::MaterialScene& scene) : scene_(scene) {
    known_.swap(scene.entity_materials);
    names_.reserve(scene.pictures.size());
    for (ba::ScenePicture& p : scene.pictures) names_.push_back(std::exchange(p.name, {}));
  }
  ~Unnamed() {
    for (size_t i = 0; i < names_.size(); ++i) scene_.pictures[i].name = std::move(names_[i]);
    // The first of a name is the one found: this game's own.
    known_.insert(known_.end(), std::make_move_iterator(scene_.entity_materials.begin()),
                  std::make_move_iterator(scene_.entity_materials.end()));
    known_.swap(scene_.entity_materials);
  }
  Unnamed(const Unnamed&) = delete;
  Unnamed& operator=(const Unnamed&) = delete;

 private:
  ba::MaterialScene& scene_;
  std::vector<std::pair<std::string, uint32_t>> known_;
  std::vector<std::string> names_;
};

const FxModule* lender_of(std::span<const std::string> names) {
  for (const ClientModule* m : client_modules()) {
    const FxModule& fx = fx_of(m->id);
    if (fx.lends != nullptr && fx.lend_things != nullptr && fx.lends(names)) return &fx;
  }
  return nullptr;
}

}  // namespace

std::vector<std::string> rtcw_lent_names(std::string_view id) {
  constexpr int32_t kMostRows = 256;
  std::vector<std::string> names{""};
  const auto list = [&names](std::string_view name) {
    if (!name.empty() && std::ranges::find(names, name) == names.end()) names.emplace_back(name);
  };
  for (const RtcwWornLook& look : rtcw_worn_looks(id)) list(look.held), list(look.missile);
  for (const gc::RtcwRelease release : {gc::RtcwRelease::kSingle, gc::RtcwRelease::kMulti})
    for (int32_t row = 1; row < kMostRows; ++row)
      if (const gc::RtcwWornItem* item = gc::rtcw_worn_item(gc::rtcw_worn(id, release), row))
        list(item->model);
  return names;
}

ba::PictureSource rtcw_guest_pictures(const SearchPath& files, const ba::PictureSource& own) {
  return [&files, &own](std::string_view name, ge::assets::Image* out) {
    if (std::optional<ge::assets::Image> theirs = guest_picture(files, name)) {
      *out = std::move(*theirs);
      return true;
    }
    return own(name, out);
  };
}

void RtcwLender::read(const ThingsRead& r) {
  things_.reset();
  numbers_.clear();
  for (const std::string_view id : rtcw_worn_games()) {
    names_ = rtcw_lent_names(id);
    const FxModule* lender = lender_of(names_);
    if (lender == nullptr) continue;
    const std::span<const RtcwWornLook> looks = rtcw_worn_looks(id);
    const bool open = std::ranges::any_of(looks, [&](const RtcwWornLook& look) {
      std::vector<uint8_t> store;
      return !gc::content::find_file(*r.files, look.view, store).empty();
    });
    if (!open) continue;
    const ge::bsp::MaterialBook book = rtcw_worn_materials(*r.files, *r.book);
    const ba::PictureSource pictures = rtcw_guest_pictures(*r.files, *r.pictures);
    const Unnamed apart(*r.scene);
    ThingsRead theirs = r;
    theirs.book = &book;
    theirs.pictures = &pictures;
    theirs.figures = {};
    theirs.models = names_;
    theirs.own_items = nullptr;
    theirs.own_weapons = nullptr;
    theirs.lent = true;
    things_ = lender->lend_things(theirs);
    id_ = id;
    break;
  }
  for (size_t n = 1; n < names_.size(); ++n) numbers_[names_[n]] = static_cast<int32_t>(n);
}

ba::MeshRoom RtcwLender::room() const {
  return things_ != nullptr ? things_->room() : ba::MeshRoom{};
}

int32_t RtcwLender::number(std::string_view model) const {
  const auto at = numbers_.find(model);
  return at == numbers_.end() ? 0 : at->second;
}

void RtcwLender::begin(const RtcwScene& scene) {
  wears_ = scene.worn;
  on_ = things_ != nullptr && wears_ != nullptr && gc::rtcw_worn_id(*wears_) == id_;
  fx_.models.clear();
  fx_.lent_hits.clear();
  fx_.lent_hand = {};
  heard_ = std::exchange(hears_, {});
}

bool RtcwLender::take(const RtcwSceneModel& told) {
  if (!on_) return false;
  Placed p;
  p.entity = told.entity;
  p.origin = vec(told.origin);
  if (told.worn != 0) {
    const RtcwWornLook* look = rtcw_worn_look(wears_, told.worn);
    p.modelindex = look != nullptr ? number(look->missile) : 0;
  } else if (const gc::RtcwWornItem* item = gc::rtcw_worn_item(wears_, told.lies.item);
             told.lies.item != 0 && item != nullptr) {
    const RtcwWornLook* arm =
        item->gift == gc::RtcwWornGift::kWeapon
            ? rtcw_worn_look(wears_, gc::rtcw_worn_item_weapon(wears_, told.lies.item))
            : nullptr;
    p.modelindex = !item->model.empty() ? number(item->model)
                   : arm != nullptr     ? number(arm->held)
                                        : 0;
    p.origin.z += told.lies.lift;
  }
  if (p.modelindex == 0 || !things_->draws_model(p.modelindex)) return false;
  fx_.models.push_back(p);
  return true;
}

bool RtcwLender::hold(const RtcwHeldTold& hand, const RtcwWornLook& look, int32_t now_ms) {
  if (!on_ || !things_->draws_hand(look.held)) return false;
  LentHand& h = fx_.lent_hand;
  h.model = look.held;
  h.drawn = hand.shown;
  h.lowered = rtcw_held_lowered(hand, now_ms);
  h.raising = hand.raising;
  h.shot_ms = hand.shot_at_ms > 0 ? std::max(now_ms - hand.shot_at_ms, 0) : -1;
  h.shot_stamp = hand.shot_at_ms;
  h.velocity = vec(hand.velocity);
  h.on_ground = hand.grounded;
  h.quad = hand.quad, h.suit = hand.suit, h.unseen = hand.unseen;
  return true;
}

bool RtcwLender::line(const RtcwWornLineAsk& ask, bool own, const std::array<float, 3>& end,
                      const std::array<float, 3>& off, int32_t now_ms) {
  constexpr int32_t kNewMs = 200;    // a shot older than this left its streak unseen
  constexpr int32_t kStrikeMs = 50;  // between two marks of one bolt
  if (!on_ || !things_->draws_hits() || ask.look->line == RtcwWornLine::kNone) return false;
  LentHit hit{.weapon = ask.look->hand.id,
              .own = own,
              .entity = ask.entity,
              .at = vec(ask.muzzle),
              .end = vec(end),
              .normal = vec(off)};
  if (ask.look->line == RtcwWornLine::kRail) {
    if (ask.shot_ms < 0 || now_ms < ask.shot_ms || now_ms - ask.shot_ms > kNewMs) return true;
    if (std::exchange(railed_ms_[ask.entity], ask.shot_ms) == ask.shot_ms) return true;
    hit.kind = LentHit::Kind::rail;
    // It leaves from beside the eye, not from the barrel.
    constexpr float kAside = 4, kUnder = 1;
    const ge::shooter::ViewAxes way =
        ge::shooter::angle_vectors({ask.angles[0], ask.angles[1], ask.angles[2]});
    hit.at = vec(ask.eye) + way.right * kAside - way.up * kUnder;
    fx_.lent_hits.push_back(hit);
    return true;
  }
  if (!ask.firing) return true;
  hit.kind = LentHit::Kind::bolt;
  // Its drawer lights the end where the bolt meets a wall, so it is told a little into one.
  constexpr float kInto = 2;
  Vec3f along = hit.end - hit.at;
  ge::shooter::normalize(along);
  if (!(hit.normal == Vec3f{})) hit.end = hit.end + along * kInto;
  fx_.lent_hits.push_back(hit);
  hit.end = vec(end);
  int32_t& last = struck_ms_[ask.entity];
  if (now_ms - last < kStrikeMs && now_ms >= last) return true;
  last = now_ms;
  if (hit.normal == Vec3f{}) return true;
  hit.kind = LentHit::Kind::wall;
  hit.at = hit.end;
  fx_.lent_hits.push_back(hit);
  return true;
}

RtcwLentEnd rtcw_lent_end(const RtcwSceneHit& hit, const RtcwWornLook& look,
                          const RtcwShared& shared) {
  using Kind = LentHit::Kind;
  RtcwLentEnd end;
  end.hit = {.weapon = look.hand.id, .at = vec(hit.at), .normal = vec(hit.way)};
  const auto add = [&end](Kind kind) { end.kinds[end.count++] = kind; };
  const bool bleeds = hit.body >= 0 && !shared.blood;
  if (hit.worn != 0 && look.missile.empty()) {  // a cut
    if (bleeds) add(Kind::blood);
  } else if (hit.worn != 0) {
    end.shared = look.smokes && shared.explosions;
    add(Kind::blast);
    if (bleeds) add(Kind::blood);
  } else if (hit.kind == RtcwHitKind::kInBody) {
    end.shared = shared.blood;
    if (look.line != RtcwWornLine::kRail) add(Kind::blood);
  } else if (look.line == RtcwWornLine::kNone) {
    end.shared = shared.hits;
    add(Kind::wall);
  }
  if (end.count > 0) end.hit.kind = end.kinds[0];
  return end;
}

bool RtcwLender::strike(const RtcwScene& scene, const RtcwSceneHit& hit, const RtcwShared& shared) {
  const RtcwWornLook* look = on_ ? rtcw_struck_by(scene, hit) : nullptr;
  if (look == nullptr) return false;
  const RtcwLentEnd end = rtcw_lent_end(hit, *look, shared);
  if (end.shared) return false;
  LentHit out = end.hit;
  if (out.kind == LentHit::Kind::blast) out.model = number(look->missile);
  for (const RtcwSceneFigure& f : scene.figures)
    out.own = out.own || (f.own && f.entity == hit.shooter);
  hears_[hit.entity] = hit.turn;
  if (const auto was = heard_.find(hit.entity); was != heard_.end() && was->second == hit.turn)
    return true;
  for (const LentHit::Kind kind : std::span(end.kinds).first(end.count)) {
    out.kind = kind;
    fx_.lent_hits.push_back(out);
  }
  return true;
}

const ThingsDrawn& RtcwLender::draw(const ThingsFrame& f, int32_t time_ms) {
  drawn_ = {};
  if (!on_) return drawn_;
  constexpr float kMs = 1000;
  ThingsFrame theirs = f;
  ba::MaterialView eye = *f.eye;
  eye.seconds = static_cast<float>(time_ms) / kMs;
  behind_ = f.eye->seconds - eye.seconds;
  theirs.eye = &eye;
  fx_.held = f.fx->held;
  theirs.fx = &fx_;
  if (f.picture != nullptr) {
    picture_ = *f.picture;
    // The shared effects show none of these for a worn weapon, or this game said they do.
    auto& ce = picture_.ce;
    ce.explosions = ce.hits = ce.decals = ce.blood = false;
    theirs.picture = &picture_;
  }
  drawn_ = things_->frame(theirs);
  return drawn_;
}

}  // namespace shooters_edge::client
