// Films played for whoever shows them (film_player.hpp).
//
// ge:summary The film player defined: a film staged, its recordings found, its moments drawn
// ge:keywords film-player movie-host stage recordings film-still dissolve film-trace
// ge:skill movie shooter replay
#include "shooters_edge/client/movie/film_player.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string_view>
#include <system_error>
#include <utility>

#include "audio/sound_file.hpp"
#include "movie/words.hpp"
#include "shooters_edge/classic/content/sound_files.hpp"
#include "shooters_edge/client/demos/demo_video.hpp"
#include "shooters_edge/client/demos/video_save.hpp"

namespace shooters_edge::client {

namespace gm = ge::movie;
namespace fs = std::filesystem;

FilmPlayer::FilmPlayer(FilmSeat seat) : seat_(std::move(seat)) {}

FilmPlayer::~FilmPlayer() { close(); }

// The reel over the game open now; another game's, or its files opened again, is a new one.
MovieReel& FilmPlayer::reel() {
  const FilmGame& now = *seat_.game();
  const std::string is = now.reel.id + "\n" + now.reel.basedir + "\n" + now.reel.folder;
  if (reel_ == nullptr || is != opened_) {
    reel_ = std::make_unique<MovieReel>(now.reel);
    opened_ = is;
  } else if (rounds_ != now.rounds) {
    reel_->read_again();
  }
  rounds_ = now.rounds;
  return *reel_;
}

// Where the film's recording `file` is read from: beside the film, out of its pack, or the name
// as the game finds its own.
std::string FilmPlayer::recording(const gm::FilmFiles& files, const std::string& file) {
  if (!files.has(file)) return file;
  if (const fs::path p = files.path(file); !p.empty()) return fs::absolute(p).string();
  std::vector<uint8_t> bytes;
  std::error_code ec;
  const fs::path out = fs::temp_directory_path(ec) /
                       ("se-film-" + std::to_string(this_process()) + "-" +
                        std::to_string(unpacked_.size()) + fs::path(file).extension().string());
  if (!files.read(file, bytes)) return file;
  std::ofstream f(out, std::ios::binary);
  f.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
  if (!f) return file;
  unpacked_.push_back(out);
  return out.string();
}

std::vector<std::string> FilmPlayer::plays_on(const gm::Script& script,
                                              const gm::FilmFiles& files) {
  std::vector<std::string> maps;
  add_map(script.map, maps);
  if (seat_.game() == nullptr) return maps;
  std::string error;  // one that cannot be read is for the film's own check to tell
  for (const gm::DemoLine& d : script.demos)
    read_maps(reel().game(), recording(files, d.file), maps, error);
  return maps;
}

gm::MovieHost::Load FilmPlayer::stage(const gm::Script& script, const gm::FilmFiles& files,
                                      gm::Stage& s, std::string& why) {
  const FilmGame* const game = seat_.game();
  if (game == nullptr) return gm::MovieHost::Load::loading;
  MovieReel* const r = &reel();
  s.axes = gm::Axes::z_up;
  s.unit_m = static_cast<double>(ge::bsp::kUnitM);
  if (game->reel.adapter->game != nullptr) {
    const ge::classic::content::Profile& packs = profiles::content_of(*game->reel.adapter->game);
    s.maps = map_names(*game->reel.files, packs);
    s.models = files_below(*game->reel.files, packs.models.dir, packs.models.ext);
    const auto list = [](std::vector<std::string>& all, const ge::classic::content::SearchPath& in,
                         std::string_view dir, std::string_view ext) {
      for (std::string& f : files_below(in, dir, ext))
        if (std::ranges::find(all, f) == all.end()) all.push_back(std::move(f));
    };
    for (const std::string& ending : ge::audio::sound_names(packs.sounds.ext))
      list(s.sounds, *game->reel.files, packs.sounds.dir, ending);
    for (const KnownGame& g : r->guests()) {  // the other games' models and sounds too
      const ge::classic::content::Profile* const p = ge::classic::content::find_profile(g.id);
      if (p == nullptr) continue;
      list(s.models, r->files(), p->models.dir, p->models.ext);
      for (const std::string& ending : ge::audio::sound_names(p->sounds.ext))
        list(s.sounds, r->files(), p->sounds.dir, ending);
    }
  }
  std::vector<std::pair<std::string, std::string>> read_at;
  read_at.reserve(script.demos.size());
  for (const gm::DemoLine& d : script.demos) read_at.emplace_back(d.file, recording(files, d.file));
  s.footage = [r, at = std::move(read_at)](const std::string& file, gm::Footage& out,
                                           std::string& error) {
    const auto it =
        std::find_if(at.begin(), at.end(), [&](const auto& a) { return a.first == file; });
    return r->footage(file, it != at.end() ? it->second : file, out, error);
  };
  // Scenes of the film's own, on its map; and pages somebody stands on, which need no map.
  const bool own =
      std::any_of(script.scenes.begin(), script.scenes.end(),
                  [](const gm::SceneLines& scene) { return scene.demo.empty() && !scene.page; });
  const bool pages =
      !script.actors.empty() &&
      std::any_of(script.scenes.begin(), script.scenes.end(),
                  [](const gm::SceneLines& scene) { return scene.page.has_value(); });
  s.tall = [r](std::string_view figure, std::string_view model) { return r->tall(figure, model); };
  if (own || pages) {
    if (own && script.map.empty()) {
      why = "The film has scenes of its own but no map. Name one: map <map>.";
      return gm::MovieHost::Load::failed;
    }
    if (why = seat_.busy != nullptr ? seat_.busy() : ""; !why.empty())
      return gm::MovieHost::Load::failed;
    stage_cast(r->cast(), s);
    if (s.figures.empty()) {
      why =
          "This game has no figures for a film's own scenes yet. Scenes from its demos can be "
          "filmed.";
      return gm::MovieHost::Load::failed;
    }
    if (own && !r->set(script.map, why)) return gm::MovieHost::Load::failed;
    if (own) s.stand = [r](const ge::core::Vec3& at) { return r->stand(at); };
  }
  s.clear = [r](const ge::core::Vec3& from, const ge::core::Vec3& to, const gm::Footage* footage) {
    return r->clear(from, to, footage);
  };
  return gm::MovieHost::Load::ready;
}

// The footage's player whose eyes the shot is through; -1: a camera of the film's own.
int FilmPlayer::eyes(const gm::Moment& m) const {
  const gm::Plan* plan = deck_->plan();
  if (plan == nullptr || m.eyes < 0 || m.source.index < 0 ||
      static_cast<size_t>(m.eyes) >= plan->actors.size())
    return -1;
  const std::vector<int>& in = plan->actors[static_cast<size_t>(m.eyes)].in;
  return static_cast<size_t>(m.source.index) < in.size() ? in[static_cast<size_t>(m.source.index)]
                                                         : -1;
}

bool FilmPlayer::draw(const gm::Moment& m, ge::lab::Picture& out, std::string& error) {
  const auto w = static_cast<uint32_t>(out.width), h = static_cast<uint32_t>(out.height);
  if (still_.width != w || still_.height != h)
    still_ = ge::gpu::create_target(*seat_.game()->device, "film.picture", w, h);
  ge::ui::DrawList none;
  none.begin(out.width, out.height);
  if (!reel().draw(*seat_.game()->device, *deck_->plan(), m, eyes(m), none,
                   {.view = still_.view, .width = w, .height = h, .page = behind(m)}, error))
    return false;
  drew_ = true;
  out.rgba = ge::gpu::read_now(*seat_.game()->device, still_).rgba;
  return true;
}

// The picture behind a page's figures; null: its colour alone.
const ge::ui::Image* FilmPlayer::behind(const gm::Moment& m) const {
  if (m.page == nullptr || m.page->over->picture.empty()) return nullptr;
  return deck_->art().picture(m.page->over->picture);
}

bool FilmPlayer::ready(const gm::Moment& m) {
  if (seat_.game() == nullptr || deck_->plan() == nullptr || window.width == 0) return true;
  return reel().ready(*seat_.game()->device, *deck_->plan(), m, window);
}

// The window's last picture, drawn again to be read back: the screen's own cannot be.
bool FilmPlayer::keep(ge::ui::Image& out) {
  const bool readable = window.format == wgpu::TextureFormat::RGBA8Unorm ||
                        window.format == wgpu::TextureFormat::BGRA8Unorm;
  if (!shown_ || !readable || deck_->plan() == nullptr) return false;
  if (kept_.width != window.width || kept_.height != window.height || kept_.format != window.format)
    kept_ = ge::gpu::create_target(*seat_.game()->device, "film.kept", window.width, window.height,
                                   window.format);
  std::string error;
  if (!show(*shown_,
            {.view = kept_.view,
             .width = window.width,
             .height = window.height,
             .format = window.format},
            error))
    return false;
  ge::gpu::Image img = ge::gpu::read_now(*seat_.game()->device, kept_);
  out.width = static_cast<int>(window.width), out.height = static_cast<int>(window.height);
  out.rgba = std::move(img.rgba);
  return true;
}

// The deck's moment with what lies over it, into the window.
bool FilmPlayer::show(const gm::Moment& m, ReelTarget to, std::string& error,
                      const std::function<void(ge::ui::DrawList&)>& on_top) {
  ge::ui::DrawList list;
  list.begin(static_cast<int>(to.width), static_cast<int>(to.height));
  deck_->draw(list);
  if (on_top) on_top(list);
  if (m.page != nullptr && m.actors.empty())
    return reel().fill(*seat_.game()->device, list, to, error);
  to.page = behind(m);
  return reel().draw(*seat_.game()->device, *deck_->plan(), m, eyes(m), list, to, error);
}

// What the moment's picture would hold, for a trace (movie/trace.hpp).
void FilmPlayer::things(const gm::Moment& m, std::vector<gm::Drawn>& out) {
  std::string error;
  if (!reel().things(*deck_->plan(), m, eyes(m), out, error)) out.clear();
}

void FilmPlayer::left() {
  shown_.reset();
  if (reel_ != nullptr) reel_->silence();
  std::error_code ec;
  for (const fs::path& p : unpacked_) fs::remove(p, ec);
  unpacked_.clear();
}

gm::MovieDeck& FilmPlayer::open(ge::console::Console& console, gm::MovieHost host) {
  // The picture's brightness is the games' own setting, by a name the engine does not know.
  host.allows = [](const ge::console::Cvar& v) { return gm::looks_only(v) || v.name == "gamma"; };
  host.stage = [this](const gm::Script& script, const gm::FilmFiles& files, gm::Stage& s,
                      std::string& why) { return stage(script, files, s, why); };
  host.left = [this, told = std::move(host.left)] {
    if (told) told();
    left();
  };
  host.ready = [this](const gm::Moment& m) { return ready(m); };
  host.keep = [this](ge::ui::Image& out) { return keep(out); };
  host.hooks.letters = [this](ge::ui::Image& out) {
    const FilmGame* const game = seat_.game();
    if (game == nullptr) return false;
    std::string from;
    caption_type(*game->reel.files, *game->reel.adapter, out, from);
    return !out.rgba.empty();
  };
  host.drawn = [this](const gm::Moment& m, std::vector<gm::Drawn>& out) { things(m, out); };
  host.above = [this](const gm::MapAsk& ask, ge::overview::Picture& out) {
    return reel().above(ask, out);
  };
  host.plays_on = [this](const gm::Script& script, const gm::FilmFiles& files) {
    return plays_on(script, files);
  };
  host.hooks.draw = [this](const gm::Moment& m, ge::lab::Picture& out, std::string& error) {
    return draw(m, out, error);
  };
  host.hooks.sounds = [this](const gm::Moment& m, double, double, ge::audio::Synth& effects) {
    reel().sound(m, effects, false);
  };
  host.hooks.read = [this](const std::string& file, std::vector<uint8_t>& out) {
    if (seat_.game() == nullptr) return false;
    std::vector<uint8_t> store;  // another game's sounds are the film's too, as `stage` lists them
    const auto bytes = ge::classic::content::find_sound(reel().files(), file, store);
    out.assign(bytes.begin(), bytes.end());
    return !out.empty();
  };
  deck_ = std::make_unique<gm::MovieDeck>(console, std::move(host));
  return *deck_;
}

const gm::Moment* FilmPlayer::frame(double dt) {
  drew_ = false;
  return deck_->frame(dt);
}

bool FilmPlayer::shown(const gm::Moment& m, wgpu::TextureView view, ge::audio::Synth& synth,
                       std::string& error) {
  ReelTarget to = window;
  to.view = std::move(view);
  if (!show(m, to, error, over)) return false;
  shown_ = m;
  reel().sound(m, synth, true);
  return true;
}

void FilmPlayer::close() {
  if (deck_ != nullptr) deck_->close();
  reel_.reset();
  still_ = kept_ = {};
}

}  // namespace shooters_edge::client
