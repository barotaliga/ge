// A page's game drawn with the hub's upscaled graphics (finer_look.hpp).
//
// ge:summary The finer pack laid out in the page's memory, and the cache's root pointed at it
// ge:keywords web viewer finer place_sent cache-root memory-files lay_out
// ge:skill net enhance
#include "shooters_edge/web/finer_look.hpp"

#include <cstdio>
#include <cstdlib>
#include <span>
#include <vector>

#include "shooters_edge/classic/enhance/room.hpp"
#include "shooters_edge/classic/enhance/sent.hpp"
#include "vfs/pak.hpp"
#include "web/browser.hpp"

namespace shooters_edge::web {

namespace {
constexpr const char* kFine = "/finer";       // the cache's root with what came
constexpr const char* kPlain = "/finer-off";  // one that is never there
}  // namespace

look::Picture page_look() {
  look::Picture p;
  p.wall_texels = kPageWallTexels;
  p.picture_side = kPagePictureSide;
  return p;
}

FinerLook::FinerLook(const ge::web::ViewerArgs& args, ge::web::FileStore& kept)
    : kept_(kept), fetch_(ge::web::page_finer_io()), pack_(kept.pack) {
  if (pack_.empty() && !args.packs.empty()) pack_ = ge::web::pack_sha_of(args.packs.front());
  point(args.finer);
  ge::classic::set_picture_room({kPageWorldBytes, kPageFlatBytes, kPagePictureSide});
}

void FinerLook::point(bool on) {
  on_ = on;
  setenv("GE_CLASSIC_CACHE", on ? kFine : kPlain, 1);
}

bool FinerLook::lay_out(const std::vector<uint8_t>& bytes) {
  ge::vfs::Pak pak;
  std::string why;
  if (!ge::vfs::read_pak(bytes, &pak, &why)) {
    std::fprintf(stderr, "shooters_edge_viewer: the finer files: %s\n", why.c_str());
    return false;
  }
  size_t n = 0;
  for (const ge::vfs::PakEntry& e : pak.entries)
    n += ge::classic::place_sent(kFine, ge::vfs::pak_file(bytes, e)) ? 1 : 0;
  std::printf("shooters_edge_viewer: %zu upscaled pictures, %zu bytes\n", n, bytes.size());
  have_ = have_ || n > 0;
  return n > 0;
}

void FinerLook::first() {
  if (plain_) point(false);
  if (!on_ || pack_.empty()) return;
  std::vector<uint8_t> pak;
  if (fetch_.kept(pack_, kept_, pak)) lay_out(pak);
  fetch_.start(pack_);
}

void FinerLook::map(std::string_view pack_sha) {
  if (pack_sha.empty() || pack_sha == pack_) return;
  pack_ = pack_sha;
  if (on_) fetch_.start(pack_);
}

void FinerLook::say_left() {
  const ge::classic::RoomUse use = ge::classic::picture_room_use();
  if (use.left == left_) return;
  left_ = use.left;
  const auto mb = [](uint64_t bytes) { return static_cast<unsigned long long>(bytes >> 20); };
  std::printf(
      "shooters_edge_viewer: walls %llu MB, figures and things %llu MB, flat pictures %llu MB; "
      "%llu stay as they were, for want of room\n",
      mb(use.walls), mb(use.things), mb(use.flat), static_cast<unsigned long long>(use.left));
}

bool FinerLook::step(double now_s) {
  bool again = false;
  say_left();
  if (const bool wanted = ge::web::page_finer() && !plain_; wanted != on_) {
    point(wanted);
    again = have_;
    owed_ = false;
    if (wanted)
      fetch_.start(pack_);
    else
      fetch_.stop();
  }
  if (!on_) return again;
  if (fetch_.poll(kept_).state == ge::web::FinerState::whole) {
    std::vector<uint8_t> pak;
    if (fetch_.take(pak) && lay_out(pak)) owed_ = true;
  }
  if (owed_ && now_s - last_s_ >= kAgainS) {
    owed_ = false;
    again = true;
  }
  if (again) last_s_ = now_s;
  return again;
}

}  // namespace shooters_edge::web
