// RECORDINGS AS A FILM CUTS THEM (docs/movies.md § Films cut from demos): each recording a film
// names kept open with its own map, models and effects, stood at whatever time the film asks for,
// and drawn from the film's camera in place of a player's eyes.
//
// - THE TIME is the recording's timeline (demos/timedemo.hpp): forward, the frames up to it are
//   read and the picture drawn between the last two; back, or more than `kReelJumpS` ahead, the
//   recording is sought to just before it, and the effects begin anew within what flies then.
// - SLOW MOTION is the same: the effects run on the recording's clock, so smoke and sparks slow
//   down with the players.
// - WHERE EVERYONE WAS (`read_footage`): the recording read through once and nothing drawn, every
//   player's place and view, for a film's cameras to follow.
//
// - A SCENE FROM NO RECORDING is played on a level the game set up empty (movie_set.hpp), kept open
//   beside the recordings as one more of them, the film's own figures written into it.
//
// ge:summary Recordings played for a film: open side by side, sought, drawn from its cameras
// ge:keywords movie reel footage machinima film-camera slow-motion demo-seek cut-between-demos
// ge:keywords movie_reel read_footage free-camera recording ged
// ge:skill shooter replay render
// ge:test tests/shooters_edge_movie_footage_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "audio/synth.hpp"
#include "gpu/device.hpp"
#include "movie/film_map.hpp"
#include "movie/footage.hpp"
#include "movie/moment.hpp"
#include "movie/plan.hpp"
#include "shooters_edge/classic/app/look.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/demos/demo_sound.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/client/movie/film_cast.hpp"
#include "shooters_edge/client/movie/movie_page.hpp"
#include "shooters_edge/client/movie/movie_set.hpp"
#include "shooters_edge/client/movie/movie_studio.hpp"
#include "shooters_edge/client/movie/movie_trace.hpp"
#include "shooters_edge/client/movie/record_set.hpp"
#include "shooters_edge/client/remix/remix.hpp"
#include "shooters_edge/view/hand.hpp"
#include "ui/draw.hpp"

namespace shooters_edge::client {

inline constexpr double kReelJumpS = 2;        // further ahead than this is a cut, not a wait
inline constexpr double kReelLeadS = 0.12;     // a cut starts reading this long before its picture
inline constexpr double kReelSnapS = 5;        // a seek back begins from a snapshot this often
inline constexpr size_t kReelWorlds = 2;       // recordings drawn lately whose worlds are kept
inline constexpr double kFootageStepS = 0.02;  // the players' places kept no closer than this

// The game a film is made in, as it is open now. All outlive the reel.
struct ReelGame {
  const SearchPath* files = nullptr;
  std::string basedir{}, folder{};  // for the packs of the program that made a recording
  std::string id;                   // the game, as its modules are named
  const ClientModule* module = nullptr;
  const GameAdapter* adapter = nullptr;
  const ge::classic::look::Picture* picture = nullptr;
  const view::ViewSettings* hand = nullptr;  // the player's own held weapon's settings
  // How a level is set up empty (record_set.hpp). Null, as on a page that has no server: the
  // levels came with the film, recorded already (`set_file`).
  decltype(&client::record_set) record_set = nullptr;
  // Every game on this computer, asked once: who can be a film's guests. Null: nobody.
  std::function<std::vector<KnownGame>()> installed = nullptr;
  // Their files with the played game's over them, where they came with the film (guest_files.hpp);
  // null: opened from their folders.
  const SearchPath* mixed = nullptr;
};

// What the film's picture is drawn into.
struct ReelTarget {
  wgpu::TextureView view;
  uint32_t width = 0, height = 0;
  wgpu::TextureFormat format = wgpu::TextureFormat::RGBA8Unorm;
  const ge::ui::Image* page = nullptr;  // the picture behind a page's figures; null: its colour
};

// The recording `file` read through. `slots`: each player's slot in it (its entity less one), in
// the footage's order. False with the reason.
bool read_footage(const ReelGame& game, const std::string& file, ge::movie::Footage& footage,
                  std::vector<int>& slots, std::string& error);

// The files of the maps the recording `file` is played on, in its order, after those in `maps`,
// each once ("maps/dm3.bsp"). False with the reason, when it ends in an error.
bool read_maps(const ReelGame& game, const std::string& file, std::vector<std::string>& maps,
               std::string& error);

// `map`'s file as its game's packs name it, put after `maps` unless it is there.
void add_map(const std::string& map, std::vector<std::string>& maps);

class MovieReel {
 public:
  explicit MovieReel(ReelGame game);
  ~MovieReel();
  MovieReel(const MovieReel&) = delete;
  MovieReel& operator=(const MovieReel&) = delete;
  const ReelGame& game() const { return game_; }

  // As above, and remembered as `name` (a film's own word for it), which the moments carry.
  bool footage(const std::string& name, const std::string& path, ge::movie::Footage& footage,
               std::string& error);
  // The map `map` set up empty for the scenes the film makes itself, and what the game has to put
  // on it. False with the reason.
  bool set(const std::string& map, std::string& error);
  const ReadCast& cast();
  // What its figures are read from: every game's files that lends one, the played game's first.
  const SearchPath& files();
  // The games besides the played one whose people can be in its films.
  const std::vector<KnownGame>& guests();
  // Where a body nearest to `at` stands on the film's own map (the engine's axes).
  ge::core::Vec3 stand(const ge::core::Vec3& at);
  // The moment of `plan` drawn from its camera, `overlay` over it: its recording, or the film's
  // own set. `eyes`: the footage's player whose eyes the camera is (-1: nobody's). False with the
  // reason.
  bool draw(ge::gpu::Device& device, const ge::movie::Plan& plan, const ge::movie::Moment& moment,
            int eyes, const ge::ui::DrawList& overlay, const ReelTarget& to, std::string& error);
  // A page nobody stands on: `overlay` is all of it.
  bool fill(ge::gpu::Device& device, const ge::ui::DrawList& overlay, const ReelTarget& to,
            std::string& error) {
    return sheet_.fill(device, overlay, to.width, to.height, to.format, to.view, error);
  }
  // Whether `moment` can be drawn into `to` at once. What it needs and what the film goes to next
  // is loaded beside the pictures, a step a call; false while the moment's own is not there.
  bool ready(ge::gpu::Device& device, const ge::movie::Plan& plan, const ge::movie::Moment& moment,
             const ReelTarget& to);
  // The files a level is drawn and heard with were made again: each is read anew when next drawn.
  void read_again();
  // How tall a figure or a model stands, units.
  double tall(std::string_view figure, std::string_view model);
  // What `draw` would show of the moment, as numbers; nothing is drawn. Asked in rising time.
  bool things(const ge::movie::Plan& plan, const ge::movie::Moment& moment, int eyes,
              std::vector<ge::movie::Drawn>& out, std::string& error);
  // What was read since the last call, heard on `synth` from the film's camera. `live`: the synth
  // plays on by itself, so its recordings are kept until it has let go of them.
  void sound(const ge::movie::Moment& moment, ge::audio::Synth& synth, bool live);
  // The open share (0..1) of a line in the map of `footage` (null: the film's own), read when it
  // is first asked about, whatever is drawn (units, the engine's axes).
  double clear(const ge::core::Vec3& from, const ge::core::Vec3& to,
               const ge::movie::Footage* footage);
  // The map of `ask.footage` (null: the film's own) from above, the part asked for. False: none.
  bool above(const ge::movie::MapAsk& ask, ge::overview::Picture& out);
  void silence();  // the live synth's

 private:
  struct Open;
  struct Stood;
  struct Known {
    std::string name, path;
    ge::movie::Footage footage;
    std::vector<int> slots;
  };
  const Known* known(const std::string& name) const;
  Open* open(const std::string& name, std::string& error);
  bool record(const std::string& name, const std::string& map, std::string& error);
  bool page(const ge::movie::Plan& plan, std::string& error);
  bool start(Open& o, const std::string& path, std::string& error) const;
  static ge::render::FrameView first_view(const Open& o);
  bool load_ahead(ge::gpu::Device& device, const ge::movie::Plan& plan, const std::string& name,
                  double at_s, const ReelTarget& to);
  void settle(Open& o);
  Open* walls(const ge::movie::Footage* footage);
  bool bring_to(const ge::movie::Plan& plan, const ge::movie::Moment& moment, int eyes, Stood& at,
                std::string& error);
  void let_go(Open& o);
  void move_made(const ge::movie::Moment& moment, const Known& k, DemoState& s) const;
  void turn_faced(const ge::movie::Moment& moment, const Known& k, DemoState& s) const;
  bool read_to(Open& o, double at_s, int track, bool& jumped, std::string& error);

  ReelGame game_;
  ReadCast cast_;
  bool cast_read_ = false, mounted_ = false;
  RemixFiles remix_;  // the guests' files under the played game's; off with none
  std::vector<KnownGame> guests_;
  std::string own_;                // the film's own map, as a set's name
  std::vector<std::string> made_;  // the sets' files, removed with the reel
  std::vector<std::unique_ptr<Known>> known_;
  std::vector<std::unique_ptr<Open>> open_;  // the one drawn last at the end
  RetiredSounds retired_;
  std::unique_ptr<ModelSpans> spans_;
  PageSheet sheet_;
  // A film being saved plays on a synth of its own, gone when the save is: its sounds apart.
  const ge::audio::Synth* saving_ = nullptr;
  std::vector<std::unique_ptr<DemoSounds>> saved_;
};

}  // namespace shooters_edge::client
